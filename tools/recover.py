"""Review and optionally quarantine spent tokens in an interrupted batch."""
import argparse
import json
import re
import time

import serial

if __package__:
    from . import flash
else:
    import flash


def review(port, display, apply):
    balance = flash.query(port, b"balances", display)
    amounts = re.fullmatch(rb"ACTIVE (\d+) RESERVE (\d+) COUNT ([1-8])", balance)
    if not amounts:
        raise SystemExit("No standalone reserve batch found.")
    print(balance.decode())
    port.write(b'{"cmd":"recover_check"}\n')
    line = flash.read_reply(port, time.monotonic() + 75)
    result = re.fullmatch(rb"RECOVERY keep (\d+) quarantine (\d+) mask (\d+) ([0-9a-f]{64})", line)
    if not result:
        raise SystemExit("No safe recovery confirmed. Keep the original purchase and check Wi-Fi, firmware and mint status.")
    keep, spent, mask = map(int, result.groups()[:3])
    count = int(amounts[3])
    if not (keep and spent and 0 < mask < (1 << (count + 1)) - 1 and
            keep + spent == int(amounts[1]) + int(amounts[2])):
        raise SystemExit("Unexpected recovery totals. No changes requested.")
    labels = ["active"] + [f"reserve {n}" for n in range(1, count + 1)]
    which = ", ".join(label for i, label in enumerate(labels) if mask & (1 << i))
    print(f"Keep {keep} credits. Quarantine {spent} spent credits ({which}).")
    if not apply:
        print("Review only. The saved purchase has not changed.")
        return
    flash.confirm("Archive this rejected purchase and restore the unspent credits?")
    port.write(json.dumps({"cmd": "recover_apply", "nonce": result[4].decode()}).encode() + b"\n")
    if flash.read_reply(port, time.monotonic() + 75) != b"RECOVERY saved":
        raise SystemExit("Save unconfirmed. Verify the balance before any retry or top-up.")
    return keep


def verify_total(port, display, expected):
    line = flash.query(port, b"balances", display)
    amounts = re.fullmatch(rb"ACTIVE (\d+) RESERVE (\d+) COUNT ([0-8])", line)
    if not amounts or int(amounts[1]) + int(amounts[2]) != expected:
        raise SystemExit("Unexpected balance after restart. Stop and review before spending.")
    print(line.decode())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", required=True, choices=flash.BOARDS)
    parser.add_argument("--port")
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    board = flash.select_port(args.port)
    display = flash.identify(board.device, args.target, boot=True)
    flash.check_port(board)
    with serial.Serial(None, 115200, timeout=0.5, write_timeout=2) as port:
        port.port = board.device
        port.rts = False
        port.dtr = True
        port.open()
        time.sleep(1)
        port.reset_input_buffer()
        if flash.query(port, b"status", display) != b"FUNDED":
            raise SystemExit("Restart into Recover first. Do not resume the purchase.")
        keep = review(port, display, args.apply)
    if keep:
        time.sleep(2)
        flash.verify_boot(board, args.target, display)
        flash.check_port(board)
        with serial.Serial(None, 115200, timeout=0.5, write_timeout=2) as port:
            port.port = board.device
            port.rts = False
            port.dtr = True
            port.open()
            time.sleep(1)
            port.reset_input_buffer()
            verify_total(port, display, keep)
        print(f"Recovery verified. {keep} credits available.")


if __name__ == "__main__":
    main()
