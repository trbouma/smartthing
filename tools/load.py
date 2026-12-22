"""Provision SmartThing over USB. No network, wallet, or local secret files."""
import argparse
import base64
import getpass
import io
import json
import re
import time
import warnings

import cbor2
import serial
from serial.tools.list_ports import comports

MINT = "https://brazil-mint.safebox.dev"
UNIT = "cmu-008057f10479383f"
KEYSET = bytes.fromhex("01cce3f368fe30d2557424c024ad6f6d5320f7934129c7d6b914fd9e2e5e3354e7")
DEFAULT = "In two short sentences, why is the sky blue?"


def valid_token(token):
    """Check asset and amount. Only the gateway and mint can settle a proof."""
    if not re.fullmatch(r"cashuB[A-Za-z0-9_-]{1,2040}={0,2}", token):
        return False
    try:
        stream = io.BytesIO(base64.urlsafe_b64decode(token[6:] + "==="))
        value = cbor2.load(stream)
        if stream.read() or value["m"] != MINT or value["u"] != UNIT:
            return False
        group, = value["t"]
        proof, = group["p"]
        return (
            group["i"] == KEYSET and type(proof["a"]) is int and proof["a"] == 1
            and isinstance(proof["c"], bytes) and len(proof["c"]) == 33
            and proof["c"][0] in (2, 3) and isinstance(proof["s"], str)
            and 0 < len(proof["s"]) <= 512 and "w" not in proof
            and not proof["s"].lstrip().startswith(("[", "{"))
        )
    except (ValueError, TypeError, KeyError, cbor2.CBORDecodeError, RecursionError, OverflowError):
        return False


def exchange(port, message, expected):
    port.write(json.dumps(message, separators=(",", ":")).encode() + b"\n")
    deadline = time.monotonic() + 6
    while time.monotonic() < deadline:
        line = port.readline(200).strip()
        if line == expected:
            return
        if line == b"REJECT":
            raise SystemExit("Device refused configuration. Finish any pending purchase first.")
    raise SystemExit("No acknowledgement. Check the display and USB connection.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="USB serial port (auto-selects one Espressif USB JTAG device)")
    parser.add_argument("--fund", action="store_true", help="Load one Inference Credit. Requires device confirmation.")
    args = parser.parse_args()
    ports = [p.device for p in comports() if (p.vid,p.pid) == (0x303A,0x1001)]
    if not args.port and len(ports) != 1:
        raise SystemExit("Connect one SmartThing or specify --port.")
    warnings.simplefilter("error", getpass.GetPassWarning)
    with serial.Serial(args.port or ports[0], 115200, timeout=.3, write_timeout=4) as port:
        time.sleep(1)
        exchange(port, {"cmd":"hello"}, b"SMARTTHING/1")
        ssid = input("2.4 GHz Wi-Fi name: ")
        password = getpass.getpass("Wi-Fi password (hidden): ")
        if not 1 <= len(ssid.encode()) <= 32 or len(password.encode()) > 63:
            raise SystemExit("Invalid Wi-Fi name or password length.")
        question = input(f"Question [{DEFAULT}]: ").strip() or DEFAULT
        if len(question)>160 or not question.isascii() or not question.isprintable() or "cashu" in question.lower():
            raise SystemExit("Use up to 160 printable ASCII characters without payment secrets.")
        token = ""
        if args.fund:
            token = getpass.getpass("Paste ONE Clear Brazil Inference Credit (hidden): ").strip()
            if not valid_token(token):
                raise SystemExit("Expected a single one-credit Inference token from Clear Brazil.")
        exchange(port, dict(cmd="load",ssid=ssid,password=password,question=question,token=token), b"LOADED")
        print("Loaded in RAM. Follow the touchscreen. Keep the original token and question for recovery." if token else "Loaded in RAM. Tap Check offer for an unpaid test.")


if __name__ == "__main__":
    try:
        main()
    except (serial.SerialException, getpass.GetPassWarning, EOFError, KeyboardInterrupt):
        raise SystemExit("Stopped. Use a private interactive terminal and check your USB connection.") from None
