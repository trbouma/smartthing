"""Set Wi-Fi and time on the dedicated Waveshare POS, or check its saved count."""
import argparse
import getpass
import re
import time
import warnings

import serial

if __package__:
    from . import flash
    from .load import send
else:
    import flash
    from load import send


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--probe", action="store_true", help="Check the mint over Wi-Fi without requesting payment.")
    group.add_argument("--reuse-wifi", action="store_true", help="Copy Wi-Fi locally from the standard app and set time.")
    group.add_argument("--setup", action="store_true", help="Set Wi-Fi and time, retaining payments.")
    args = parser.parse_args()
    target = flash.select_port(args.port)
    with serial.Serial(port=None, baudrate=115200, timeout=0.5, write_timeout=2) as port:
        port.port = target.device
        port.rts = False
        port.dtr = True
        port.open()
        time.sleep(1)
        port.reset_input_buffer()
        send(port, {"cmd": "hello"})
        if flash.read_reply(port, time.monotonic()+8) != b"SMARTTHING/3":
            raise SystemExit("SmartThing did not respond.")
        display = flash.read_reply(port, time.monotonic()+4)
        flash.verify_display(display, "waveshare")
        def status():
            reply = flash.query(port, b"pos_status", display)
            match = re.fullmatch(rb"POS (\d+) BUSY ([01]) WIFI ([01])", reply)
            if not match:
                raise SystemExit("Expected a Waveshare running the POS firmware.")
            return tuple(map(int, match.groups()))
        count, busy, wifi = status()
        print(f"{flash.DISPLAYS[display]} POS on {target.device}")
        print(f"Stored credits: {count}. Pending request: {bool(busy)}. Wi-Fi: {bool(wifi)}.")
        if args.probe:
            if busy:
                raise SystemExit("Finish the current payment first.")
            send(port, {"cmd": "pos_probe"})
            if flash.read_reply(port, time.monotonic()+22) != b"POS MINT READY":
                raise SystemExit("Clear Brazil unavailable. Check Wi-Fi and clock.")
            print("Clear Brazil HTTPS and payment routes verified.")
        if not (args.setup or args.reuse_wifi):
            return
        flash.confirm("Set Wi-Fi and time on this POS and restart it, keeping saved payments?")
        message = {"cmd": "pos_network"}
        if args.setup:
            warnings.simplefilter("error", getpass.GetPassWarning)
            ssid = input("2.4 GHz Wi-Fi network: ")
            password = getpass.getpass("Wi-Fi password: ")
            if not 1 <= len(ssid.encode()) <= 32 or len(password.encode()) > 63:
                raise SystemExit("Invalid Wi-Fi details.")
            message = {"cmd": "pos_setup", "ssid": ssid, "pass": password}
        flash.check_port(target)
        status()
        message["epoch"] = int(time.time())
        send(port, message)
        if flash.read_reply(port,time.monotonic()+6) != b"POS SAVED":
            raise SystemExit("Setup not confirmed. Check the display.")
        print("Saved. Wait for the POS to restart.")


if __name__ == "__main__":
    main()
