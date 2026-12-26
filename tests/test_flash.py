"""Exercise the upload boundaries with no USB or bearer data."""
import hashlib
import unittest
from types import SimpleNamespace
from unittest.mock import MagicMock, patch

from tools import flash


def usb(name="usb1", serial="A"):
    return SimpleNamespace(device=name, serial_number=serial, location="1",
                           vid=0x303A, pid=0x1001, description="ESP32")


class FlashTests(unittest.TestCase):
    def setUp(self):
        self.port = usb()
        self.files = {0: b"boot", flash.TABLE: b"smart\0table", 0xe000: b"ota", flash.APP: b"app"}
        self.tool = MagicMock()
        self.rom = self.tool.detect_chip.return_value.__enter__.return_value
        self.rom.CHIP_NAME = "ESP32-S3"
        self.rom.secure_download_mode = False
        self.rom.get_secure_boot_enabled.return_value = False
        self.rom.get_flash_encryption_enabled.return_value = False
        self.esp = self.rom.run_stub.return_value
        self.esp.read_flash.return_value = self.files[flash.TABLE]
        self.esp.flash_md5sum.return_value = "a" * 32
        self.tool.cmds.detect_flash_size.return_value = "16MB"
        ports = patch.object(flash, "comports", return_value=[self.port])
        self.ports = ports.start()
        self.addCleanup(ports.stop)

    def install(self, target="waveshare", first=False, answer="y"):
        with patch("builtins.input", return_value=answer):
            flash.install(self.tool, self.port, target, self.files, first)

    def test_port_selection(self):
        self.assertIs(flash.select_port(None), self.port)
        self.ports.return_value.append(usb("usb2", "B"))
        with self.assertRaisesRegex(SystemExit, "--port"):
            flash.select_port(None)
        self.assertEqual(flash.select_port("usb2").serial_number, "B")
        self.ports.return_value = [usb(serial="B")]
        with self.assertRaisesRegex(SystemExit, "changed"):
            self.install()
        self.tool.detect_chip.assert_not_called()

    def test_build_only_and_first_cancel(self):
        with (patch.object(flash, "build_images", return_value=(self.files, self.tool)),
              patch("sys.argv", ["flash.py", "--target", "waveshare", "--build-only"]) as argv):
            flash.main()
            self.ports.assert_not_called()
            argv.pop()
            with (patch.object(flash, "identify", return_value=b"DISPLAY V1"),
                  patch("builtins.input", return_value=""), self.assertRaises(SystemExit)):
                flash.main()
            self.tool.detect_chip.assert_not_called()

    def identify(self, *responses, first=False, recovery=False):
        with patch.object(flash.serial, "Serial") as serial:
            port = serial.return_value.__enter__.return_value
            port.readline.side_effect = [b"SMARTTHING/3", *responses]
            with patch.object(flash.time, "sleep"):
                return flash.identify("usb1", "waveshare", first, recovery=recovery)

    def test_recovery_upgrade_requires_suspended_reserves(self):
        replies = (b"DISPLAY V1", b"FUNDED", b"REFILL unavailable")
        valid = b"ACTIVE 86 RESERVE 48 COUNT 2"
        self.assertEqual(self.identify(*replies, valid, recovery=True), replies[0])
        for args in [(*replies, b"ACTIVE 86 RESERVE 0 COUNT 0"),
                     (*replies[:2], b"REFILL ready"), (replies[0], b"USB")]:
            with self.assertRaises(SystemExit):
                self.identify(*args, recovery=True)

    def test_identity_and_idle_required(self):
        for responses in [(b"DISPLAY CROWPANEL",), (b"DISPLAY V1", b"USB"),
                          (b"DISPLAY V2", b"BLOCKED"),
                          (b"DISPLAY V1", b"FUNDED", b"REFILL unavailable")]:
            with self.assertRaises(SystemExit):
                self.identify(*responses)
        with self.assertRaisesRegex(SystemExit, "already installed"):
            self.identify(b"DISPLAY V1", first=True)
        self.assertEqual(self.identify(b"DISPLAY V2", b"SMARTTHING/3", b"DISPLAY V2",
                                      b"FUNDED", b"REFILL ready"), b"DISPLAY V2")

    def test_pos_target_and_pending_request(self):
        with patch("sys.argv", ["flash.py", "--target", "crowpanel", "--pos"]), self.assertRaises(SystemExit):
            flash.main()
        self.assertEqual(self.identify(b"DISPLAY V1", b"POS", b"REFILL ready"), b"DISPLAY V1")
        with self.assertRaisesRegex(SystemExit, "not idle"):
            self.identify(b"DISPLAY V2", b"POS", b"REFILL unavailable")

    def test_slow_boot_and_duplicate_hello(self):
        for target, display in (("waveshare", b"DISPLAY V1"), ("crowpanel", b"DISPLAY CROWPANEL")):
            with (self.subTest(target=target), patch.object(flash.serial, "Serial") as serial,
                  patch.object(flash.time, "sleep"), patch.object(flash.time, "monotonic", return_value=1)):
                port = serial.return_value.__enter__.return_value
                def on_open():
                    self.assertIs(port.dtr, True)
                    self.assertIs(port.rts, False)
                port.open.side_effect = on_open
                port.readline.side_effect = [
                    b"ESP-ROM", b"boot log", b"", b"SMARTTHING/3", b"", display,
                    b"SMARTTHING/3", b"", display, b"", b"UNFUNDED",
                ]
                flash.verify_boot(self.port, target, display)
                port.reset_input_buffer.assert_called_once()
                self.assertEqual([c.args[0] for c in port.write.call_args_list],
                                 [b'{"cmd":"hello"}\n', b'{"cmd":"status"}\n'])

    def test_hello_retry_is_paced(self):
        with (patch.object(flash.serial, "Serial") as serial, patch.object(flash.time, "sleep"),
              patch.object(flash.time, "monotonic", side_effect=[1, 1, 1, 3, 3, 3, 3, 3, 3])):
            port = serial.return_value.__enter__.return_value
            port.readline.side_effect = [b"", b"SMARTTHING/3", b"DISPLAY V2", b"EMPTY"]
            flash.verify_boot(self.port, "waveshare", None)
            self.assertEqual(port.write.call_count, 3)

    def test_mismatched_duplicate_and_incomplete_replies_fail(self):
        with patch.object(flash.time, "sleep"), self.assertRaisesRegex(SystemExit, "Display changed"):
            self.identify(b"DISPLAY V1", b"SMARTTHING/3", b"DISPLAY V2", b"EMPTY")
        with (patch.object(flash.time, "monotonic", side_effect=[1, 6]),
              self.assertRaisesRegex(SystemExit, "Timed out")):
            flash.query(MagicMock(), b"status", b"DISPLAY V1")

    def test_verify_only_does_not_build_or_flash(self):
        with (patch("sys.argv", ["flash.py", "--target", "waveshare", "--verify-only"]),
              patch.object(flash, "build_images") as build, patch.object(flash, "install") as install,
              patch.object(flash, "verify_boot") as verify):
            flash.main()
            verify.assert_called_once_with(self.port, "waveshare", None)
            build.assert_not_called()
            install.assert_not_called()

    def test_hardware_and_layout_rejections(self):
        with self.assertRaisesRegex(SystemExit, "8 MB"):
            self.install("crowpanel")
        self.esp.read_flash.return_value = b"smart\0other"
        for first in (False, True):
            with self.assertRaisesRegex(SystemExit, "layout"):
                self.install(first=first)
        self.rom.secure_download_mode = True
        with self.assertRaisesRegex(SystemExit, "Protected"):
            self.install()
        self.rom.CHIP_NAME = "ESP32"
        with self.assertRaisesRegex(SystemExit, "ESP32-S3"):
            self.install()
        self.tool.write_flash.assert_not_called()

    def test_cancel_resets_without_writing(self):
        with self.assertRaisesRegex(SystemExit, "Cancelled"):
            self.install(answer="n")
        self.tool.write_flash.assert_not_called()
        self.esp.hard_reset.assert_called_once()

    def test_first_install_requires_blank_journal(self):
        self.tool.cmds.detect_flash_size.return_value = "8MB"
        self.esp.read_flash.return_value = bytes(len(self.files[flash.TABLE]))
        with self.assertRaisesRegex(SystemExit, "not blank"):
            self.install("crowpanel", True)
        self.tool.write_flash.assert_not_called()
        self.esp.flash_md5sum.return_value = hashlib.md5(b"\xff" * flash.SESSION_SIZE).hexdigest()
        self.install("crowpanel", True)
        self.assert_offsets(list(self.files))

    def assert_offsets(self, expected):
        args = self.tool.write_flash.call_args.args[1]
        self.assertFalse(args.erase_all)
        self.assertFalse(args.force)
        self.assertEqual([offset for offset, stream in args.addr_filename], expected)

    def test_upgrade_checks_journal(self):
        self.install()
        self.assert_offsets([0xe000, flash.APP])
        self.assertEqual(self.esp.flash_md5sum.call_count, 2)
        self.esp.flash_md5sum.side_effect = ["a" * 32, "b" * 32]
        with self.assertRaisesRegex(SystemExit, "Recovery partition"):
            self.install()

    def test_boot_requires_same_revision(self):
        with patch.object(flash, "identify", return_value=b"DISPLAY V2"):
            with self.assertRaisesRegex(SystemExit, "revision"):
                flash.verify_boot(self.port, "waveshare", b"DISPLAY V1")
