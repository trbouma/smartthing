"""Build and install SmartThing on one explicitly selected ESP32-S3 board."""

import argparse
import hashlib
import io
import re
import subprocess
import sys
import time
from dataclasses import dataclass
from pathlib import Path
from types import SimpleNamespace

import serial
from platformio.project.config import ProjectConfig
from serial.tools.list_ports import comports

if __package__:
    from .targets import DISPLAYS, TARGETS, verify_display
else:
    from targets import DISPLAYS, TARGETS, verify_display

ROOT = Path(__file__).resolve().parents[1]
TABLE = 0x8000
APP = 0x10000
SESSION_SIZE = 0x40000


@dataclass(frozen=True)
class Board:
    env: str
    mb: int
    app_size: int
    session: int
    table_sha256: str


# Pin the compiled tables independently of platformio.ini. A partition migration
# needs a separate review and must not be treated as an ordinary app upgrade.
BOARDS = {
    "waveshare": Board("smartthing", 16, 0x640000, 0xC90000,
                       "98f69477930774f4e20c5c6b920e7cd45e84f1b980c8382029a7ca352495d597"),
    "crowpanel": Board("crowpanel", 8, 0x3D0000, 0x7B0000,
                       "0013c208e24080a4e4d41c2f156cd7690ad8a364e94698fba297cb8cb43896e4"),
}


def images(target, build, packages, *, pos=False):
    board = BOARDS[target]
    if pos and target != "waveshare":
        raise SystemExit("The POS requires a Waveshare.")
    folder = build / ("waveshare-pos" if pos else board.env)
    table = (folder / "partitions.bin").read_bytes()
    if hashlib.sha256(table).hexdigest() != board.table_sha256:
        raise SystemExit("Unexpected partition layout. Refusing to flash.")
    boot = (folder / "bootloader.bin").read_bytes()
    ota = (packages / "framework-arduinoespressif32/tools/partitions/boot_app0.bin").read_bytes()
    app = (folder / "firmware.bin").read_bytes()
    if len(boot) > TABLE or len(ota) != 0x2000 or len(app) > board.app_size:
        raise SystemExit("Image exceeds its reserved flash region.")
    for image in (boot, app):
        if (len(image) < 24 or image[0] != 0xE9 or image[12:14] != b"\x09\x00"
                or image[3] >> 4 != {8: 3, 16: 4}[board.mb]):
            raise SystemExit("Wrong ESP32-S3 image or flash capacity.")
    if pos != (b"POS SAVED" in app):
        raise SystemExit("Incorrect POS firmware selection.")
    if b"SMARTTHING/3" not in app or any(
        (marker in app) != (marker in TARGETS[target]) for marker in DISPLAYS
    ):
        raise SystemExit("Application does not match the selected display.")
    return {0: boot, TABLE: table, 0xE000: ota, APP: app}


def build_images(target, *, pos=False):
    board = BOARDS[target]
    env = "waveshare-pos" if pos else board.env
    subprocess.run(
        [sys.executable, "-m", "platformio", "run", "-e", env],
        cwd=ROOT, check=True,
    )
    config = ProjectConfig.get_instance(str(ROOT / "platformio.ini"))
    packages = Path(config.get("platformio", "packages_dir"))
    build = Path(config.get("platformio", "build_dir"))
    result = images(target, build, packages, pos=pos)
    # Use the same esptool and dependencies installed by this PlatformIO platform.
    folder = packages / "tool-esptoolpy"
    sys.path[:0] = [str(folder), str(folder / "_contrib")]
    import esptool

    if esptool.__version__ != "4.9.0":
        raise SystemExit("Expected PlatformIO esptool 4.9.0. Check the pinned platform.")
    print(f"Validated {env} images for {board.mb} MB. Journal at {board.session:#x}.")
    return result, esptool


def select_port(name):
    ports = [p for p in comports() if p.vid is not None]
    if name:
        found = [p for p in ports if p.device == name]
    else:
        found = [p for p in ports if (p.vid, p.pid) == (0x303A, 0x1001)]
    if len(found) != 1:
        for p in ports:
            print(f"  {p.device}  {p.description}")
        raise SystemExit("Select one connected USB device with --port.")
    return found[0]


def check_port(original):
    current = select_port(original.device)
    if (current.vid, current.pid, current.serial_number, current.location) != (
        original.vid, original.pid, original.serial_number, original.location
    ):
        raise SystemExit("USB device changed. Recheck the port.")


def read_reply(port, deadline):
    # A serial timeout is not an empty protocol response. Display startup can
    # delay the second line of a hello, particularly on e-paper.
    while time.monotonic() < deadline:
        line = port.readline(200).strip()
        if line:
            return line
    raise SystemExit("Timed out waiting for SmartThing over USB.")


def query(port, command, display):
    port.write(b'{"cmd":"' + command + b'"}\n')
    deadline = time.monotonic() + 4
    while True:
        line = read_reply(port, deadline)
        if line != b"SMARTTHING/3":
            return line
        # Only discard a complete duplicate handshake from this same display.
        if read_reply(port, deadline) != display:
            raise SystemExit("Display changed during the USB handshake.")


def identify(device, target, first=False, boot=False, recovery=False):
    with serial.Serial(port=None, baudrate=115200, timeout=0.5, write_timeout=2) as port:
        port.port = device
        # The ESP32-S3 USB console needs DTR to deliver replies. Leave RTS
        # inactive so opening the application port does not request reset.
        port.rts = False
        port.dtr = True
        port.open()
        time.sleep(1)
        port.reset_input_buffer()
        deadline = time.monotonic() + (18 if boot else 5)
        next_hello = 0
        while time.monotonic() < deadline:
            now = time.monotonic()
            if now >= next_hello:
                port.write(b'{"cmd":"hello"}\n')
                next_hello = now + 2
            # Drain boot messages without sending another hello for every line.
            reply = port.readline(200).strip()
            if reply == b"SMARTTHING/3":
                break
            if reply.startswith(b"SMARTTHING/"):
                raise SystemExit("Unsupported SmartThing protocol. Check firmware.")
        else:
            if first:
                return None
            raise SystemExit("SmartThing did not respond. Check the board and USB port.")
        display = read_reply(port, time.monotonic() + 4)
        verify_display(display, target)
        if first:
            raise SystemExit("SmartThing is already installed. Omit --first-install.")
        state = query(port, b"status", display)
        if state == b"POS" and target != "waveshare":
            raise SystemExit("Unexpected POS display.")
        if state not in (b"EMPTY", b"UNFUNDED", b"FUNDED", b"POS"):
            raise SystemExit("Device busy, blocked or in USB mode. Resolve the session first.")
        if recovery:
            # Older firmware cannot distinguish a retry from a receipt over USB.
            # Only install firmware. The new app independently verifies the journal.
            if (state != b"FUNDED" or query(port,b"refill_status",display) != b"REFILL unavailable"
                    or not re.fullmatch(rb"ACTIVE [1-9]\d* RESERVE [1-9]\d* COUNT [1-8]",
                                        query(port,b"balances",display))):
                raise SystemExit("Expected a suspended standalone batch with reserves.")
        elif not boot and state != b"EMPTY":
            if query(port, b"refill_status", display) not in (b"REFILL ready", b"REFILL full"):
                raise SystemExit("Device is not idle. Finish payment recovery first.")
        print(f"Detected {DISPLAYS[display]} ({state.decode()}).")
        return display


def confirm(prompt):
    if input(prompt + " [y/N] ").strip().lower() not in ("y", "yes"):
        raise SystemExit("Cancelled. No firmware written.")


def inspect_flash(esp, tool, board, files, first):
    if tool.cmds.detect_flash_size(esp) != f"{board.mb}MB":
        raise SystemExit(f"Target mismatch. Expected exactly {board.mb} MB of flash.")
    esp.flash_set_parameters(board.mb * 1024 * 1024)
    current = esp.read_flash(TABLE, len(files[TABLE]))
    if len(current) != len(files[TABLE]):
        raise SystemExit("Cannot verify the installed partition table.")
    if current != files[TABLE] and (not first or b"smart\x00" in current):
        raise SystemExit("Incompatible partition layout. No automatic migration.")
    # Compare on the controller. Never copy bearer data or keys to the Mac.
    fingerprint = esp.flash_md5sum(board.session, SESSION_SIZE)
    if not isinstance(fingerprint, str) or not re.fullmatch("[a-f0-9]{32}", fingerprint):
        raise SystemExit("Unable to verify the recovery area.")
    if first and fingerprint != hashlib.md5(b"\xff" * SESSION_SIZE).hexdigest():
        raise SystemExit("The recovery area is not blank. Preserve the original flash.")
    return fingerprint


def write_images(tool, esp, files, first):
    # Upgrades keep the bootloader and partition table. Select app0 the same
    # way as PlatformIO. No writes to NVS, app1 or the smart partition.
    parts = []
    for offset, data in files.items():
        if not first and offset < 0xE000:
            continue
        stream = io.BytesIO(data)
        stream.name = f"SmartThing-{offset:#x}.bin"
        parts.append((offset, stream))
    # Do not let esptool reconnect to a different device after a disconnect.
    esp.WRITE_FLASH_ATTEMPTS = 1
    tool.write_flash(esp, SimpleNamespace(
        addr_filename=parts, chip="esp32s3", flash_size="keep", flash_mode="keep",
        flash_freq="keep", compress=True, no_compress=False, no_stub=False,
        encrypt=False, encrypt_files=None, ignore_flash_encryption_efuse_setting=False,
        force=False, erase_all=False,
    ))


def install(tool, port, target, files, first):
    board = BOARDS[target]
    check_port(port)
    with tool.detect_chip(port.device, connect_attempts=3) as rom:
        esp = rom
        try:
            if rom.CHIP_NAME != "ESP32-S3":
                raise SystemExit("Target mismatch. Expected ESP32-S3.")
            if (rom.secure_download_mode or rom.get_secure_boot_enabled()
                    or rom.get_flash_encryption_enabled()):
                raise SystemExit("Protected board. Standard SmartThing images cannot be used.")
            esp = rom.run_stub()
            before = inspect_flash(esp, tool, board, files, first)
            print(f"Verified ESP32-S3, {board.mb} MB on {port.device}.")
            label = "waveshare-pos" if b"POS SAVED" in files[APP] else target
            confirm(f"Write {label} firmware now?")
            write_images(tool, esp, files, first)
            if esp.flash_md5sum(board.session, SESSION_SIZE) != before:
                raise SystemExit("Recovery partition verification failed. Do not reload funds.")
            print("Firmware written. Recovery partition unchanged before restart.")
        finally:
            esp.hard_reset()


def verify_boot(port, target, previous):
    for _ in range(40):
        if any(p.device == port.device for p in comports()):
            check_port(port)
            break
        time.sleep(0.25)
    else:
        raise SystemExit("USB port did not return after flashing.")
    display = identify(port.device, target, boot=True)
    if previous and previous != display:
        raise SystemExit("The display revision changed after flashing.")
    print("SmartThing startup verified.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", required=True, choices=BOARDS)
    parser.add_argument("--port", help="USB device path. Required with multiple boards.")
    parser.add_argument("--pos", action="store_true",
                        help="Build the dedicated receive-only Waveshare POS firmware.")
    action = parser.add_mutually_exclusive_group()
    action.add_argument("--build-only", action="store_true", help="Build without opening USB.")
    action.add_argument("--verify-only", action="store_true",
                        help="Check the running display and status without building or flashing.")
    action.add_argument("--first-install", action="store_true",
                        help="Replace factory or diagnostic firmware on an unfunded board.")
    action.add_argument("--recovery-upgrade", action="store_true",
                        help="Install recovery firmware on a suspended standalone batch. Preserve the journal.")
    args = parser.parse_args()
    if args.pos and (args.target != "waveshare" or args.recovery_upgrade or args.verify_only):
        parser.error("--pos requires a Waveshare build or installation, outside recovery.")
    if args.verify_only:
        verify_boot(select_port(args.port), args.target, None)
        return
    files, tool = build_images(args.target, pos=args.pos)
    if args.build_only:
        return
    port = select_port(args.port)
    env = "waveshare-pos" if args.pos else BOARDS[args.target].env
    print(f"Target {args.target} / {env} on {port.device}")
    if args.first_install:
        print("First install replaces factory firmware. Verify the board label and back up flash first.")
    if args.recovery_upgrade:
        print("Use only on the Recover screen after restarting. Do not resume the purchase.")
    previous = identify(port.device, args.target, args.first_install, recovery=args.recovery_upgrade)
    confirm(f"Install {env}? Entering the bootloader restarts the board and clears RAM")
    check_port(port)
    if previous and identify(port.device, args.target, recovery=args.recovery_upgrade) != previous:
        raise SystemExit("Board changed during confirmation.")
    try:
        install(tool, port, args.target, files, args.first_install)
    except tool.FatalError as error:
        raise SystemExit(f"Flash operation stopped. Check the board before retrying. {error}") from None
    time.sleep(1)
    try:
        verify_boot(port, args.target, previous)
    except (SystemExit, OSError) as error:
        raise SystemExit(
            f"Firmware written but startup unverified. Do not reload credits. {error} "
            f"Retry the check with --target {args.target} --port {port.device} --verify-only."
        ) from None


if __name__ == "__main__":
    try:
        main()
    except (KeyboardInterrupt, EOFError):
        raise SystemExit("Stopped. Check the board before retrying.") from None
    except (OSError, subprocess.CalledProcessError) as error:
        raise SystemExit(f"Stopped. Check the board and USB connection. {error}") from None
