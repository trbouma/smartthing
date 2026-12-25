"""Provision SmartThing over USB. Add --standalone to store the session on the board."""

import argparse
import base64
import getpass
import io
import json
import re
import secrets
import time
import warnings
from contextlib import ExitStack

import cbor2
import serial
from serial.tools.list_ports import comports

if __package__:
    from .targets import DISPLAYS, TARGETS, verify_display
    from .journal import DEFAULT_PATH, Journal, random_topic
else:
    from targets import DISPLAYS, TARGETS, verify_display
    from journal import DEFAULT_PATH, Journal, random_topic

MINT = "https://brazil-mint.safebox.dev"
UNIT = "cmu-008057f10479383f"
KEYSET = bytes.fromhex(
    "01cce3f368fe30d2557424c024ad6f6d5320f7934129c7d6b914fd9e2e5e3354e7"
)
DEFAULT = "In two short sentences, why is the sky blue?"


def token_amount(token):
    """Check asset and amount. Only the gateway and mint can settle a proof."""
    if not re.fullmatch(r"cashuB[A-Za-z0-9_-]{1,8184}={0,2}", token):
        return 0
    try:
        stream = io.BytesIO(base64.urlsafe_b64decode(token[6:] + "==="))
        value = cbor2.load(stream)
        if stream.read() or value["m"] != MINT or value["u"] != UNIT:
            return 0
        (group,) = value["t"]
        if group["i"] != KEYSET or not isinstance(group["p"], list):
            return 0
        total = 0
        seen = set()
        for proof in group["p"]:
            amount, secret, sig = proof["a"], proof["s"], proof["c"]
            if not (
                type(amount) is int
                and 1 <= amount <= 100
                and not amount & (amount - 1)
                and isinstance(sig, bytes)
                and len(sig) == 33
                and sig[0] in (2, 3)
                and isinstance(secret, str)
                and 0 < len(secret) <= 512
                and not secret.lstrip().startswith(("[", "{"))
                and "w" not in proof
                and secret not in seen
            ):
                return 0
            seen.add(secret)
            total += amount
        return total if total <= 100 else 0
    except (
        ValueError,
        TypeError,
        KeyError,
        cbor2.CBORDecodeError,
        RecursionError,
        OverflowError,
    ):
        return 0


def valid_token(token):
    return token_amount(token) == 1


def exchange(port, message, expected):
    send(port, message)
    deadline = time.monotonic() + 6
    while time.monotonic() < deadline:
        line = port.readline(200).strip()
        if line == expected:
            return
        if message.get("cmd") == "chatterbox" and line.startswith(b"CHATTERBOX "):
            raise SystemExit("Unexpected Chatterbox interval.")
        if line == b"REJECT":
            raise SystemExit(
                "Device refused configuration. Finish any pending purchase, split or delivery first."
            )
    raise SystemExit("No acknowledgement. Check the display and USB connection.")


def send(port, message):
    packet = json.dumps(message, separators=(",", ":")).encode() + b"\n"
    if len(packet) > 12288:
        raise ValueError
    for offset in range(0, len(packet), 128):
        part = packet[offset : offset + 128]
        if port.write(part) != len(part):
            raise OSError
        time.sleep(0.005)


def supervise(port, journal):
    print(
        "Leave this terminal open. Each purchase costs one credit. Ctrl-C pauses the session."
    )
    buf = bytearray()
    while journal.state["amount"]:
        buf.extend(port.readline(16384))
        if len(buf) > 16384:
            raise ValueError
        if not buf.endswith(b"\n"):
            continue
        event = json.loads(buf)
        buf.clear()
        s = journal.state
        if event["event"] == "prepare":
            journal.prepare(s["key"], event["quote"])
            send(port, {"cmd": "proceed", "key": s["key"]})
        elif event["event"] == "save" and s["quote"] is not None:
            send(port, {"cmd": "accept", "key": s["key"]})
        elif event["event"] == "result":
            journal.settle(event, token_amount)
            new = journal.state
            send(port, {"cmd": "saved", "key": new["key"], "question": new["question"]})
            label = {"trivia": "Fact", "haiku": "Haiku", "why": "Answer"}[new["mode"]]
            unit = "credit" if new["amount"] == 1 else "credits"
            print(f"{label} {new['turn']} settled. {new['amount']} {unit} left.")
        else:
            raise ValueError
    print("Budget exhausted. No further payment will be sent.")


def opening(mode):
    if mode == "blockmonitor":
        return "Latest Bitcoin block from mempool.space"
    if mode == "brief":
        return "World Brief at 06:00, noon and 18:00. One Inference Credit per edition."
    if mode == "trivia":
        return random_topic()
    if mode == "chatterbox":
        label = "Conversation prompt"
        default = "What would two friends discover in a city where nobody sleeps?"
    elif mode == "haiku":
        label, default = "Opening image", "The first snow of winter"
    else:
        label, default = "Question", DEFAULT
    question = input(f"{label} [{default}]: ").strip() or default
    if (
        len(question) > 160
        or not question.isascii()
        or not question.isprintable()
        or "cashu" in question.lower()
    ):
        raise SystemExit(
            "Use up to 160 printable ASCII characters without payment secrets."
        )
    return question


MODES = {
    "why": "Infinite Why",
    "haiku": "Infinite Haiku",
    "trivia": "Random Trivia",
    "chatterbox": "Chatterbox",
    "brief": "World Brief",
    "blockmonitor": "Block Monitor",
}


def device_balance(port):
    # Older firmware may not report balances. Never print raw serial replies.
    send(port, {"cmd": "status"})
    status = port.readline(200).strip()
    if status in (b"EMPTY", b"UNFUNDED"):
        return "0 credits"
    if status == b"FUNDED":
        send(port, {"cmd": "balances"})
        reply = port.readline(200).strip()
        match = re.fullmatch(rb"ACTIVE (\d+) RESERVE (\d+) COUNT \d+", reply)
        if match:
            active, reserve = map(int, match.groups())
            return f"{active + reserve} credits ({active} active, {reserve} reserve)"
        return "Funded, amount unavailable"
    if status == b"USB":
        return "Active USB session"
    return "Unavailable"


def confirm_target(args, device, display, balance):
    if args.forget:
        action = "Erase saved Wi-Fi and unfunded session"
    elif args.wifi:
        action = "Update saved Wi-Fi only"
    elif args.switch:
        action = "Switch mode and replace the last response"
    else:
        action = "Standalone setup" if args.standalone else "USB session"
        if args.resume:
            action += " / move Mac journal to device" if args.standalone else " / resume Mac journal"
        elif args.fund:
            action += " / load credits"
        else:
            action += " / no credits"

    print("\nSmartThing target")
    print(f"Device     {DISPLAYS[display]}")
    print(f"Port       {device}")
    print("Protocol   SMARTTHING/3")
    print(f"Balance    {balance}")
    print(f"Action     {action}")
    if not (args.wifi or args.forget):
        mode = "From saved journal" if args.resume else MODES[args.mode or "why"]
        print(f"Mode       {mode}")
    try:
        answer = input("Proceed with this device? [y/N] ")
    except (EOFError, KeyboardInterrupt):
        answer = ""
    if answer.strip().lower() not in ("y", "yes"):
        raise SystemExit("Cancelled. No configuration or journal changes made.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--port",
        help="USB serial port (defaults to the sole Espressif USB JTAG device)",
    )
    parser.add_argument(
        "--target", choices=TARGETS,
        help="Require matching SmartThing firmware on the selected USB port.",
    )
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument(
        "--fund", action="store_true", help="Load 1 to 100 Inference Credits."
    )
    mode.add_argument(
        "--resume",
        action="store_true",
        help="Recover the saved budget after restarting the board.",
    )
    parser.add_argument(
        "--journal", default=DEFAULT_PATH, help="Path to the encrypted budget file."
    )
    parser.add_argument(
        "--standalone",
        action="store_true",
        help="Save Wi-Fi and session on the device for automatic battery startup.",
    )
    mode.add_argument(
        "--wifi",
        action="store_true",
        help="Change saved Wi-Fi on an already provisioned device.",
    )
    mode.add_argument(
        "--forget",
        action="store_true",
        help="Forget Wi-Fi and an unfunded standalone session.",
    )
    parser.add_argument(
        "--mode",
        choices=tuple(MODES),
        help="Start Infinite Why (default), Infinite Haiku, Random Trivia, Chatterbox, Block Monitor or scheduled World Brief (CrowPanel only). Resume uses the saved mode.",
    )
    mode.add_argument(
        "--switch",
        action="store_true",
        help="Replace the standalone conversation, retaining credits and Wi-Fi.",
    )
    parser.add_argument(
        "--hourly",
        action="store_true",
        help="Standalone trivia only. Spend one credit per hour until empty.",
    )
    parser.add_argument(
        "--timezone", choices=("America/Toronto", "UTC"),
        help="World Brief schedule zone (default America/Toronto).",
    )
    parser.add_argument("--float-budget", type=int, help="New total giveaway allowance, 1–1000 credits")
    parser.add_argument("--float-floor", type=int, help="Minimum active credits after a split (default 1)")
    parser.add_argument("--brief-10m", action="store_true",
                        help="Daily Mix every 10 minutes, one credit per live news edition every sixth turn.")
    parser.add_argument("--daily-collection", action="store_true",
                        help="Buy a Daily Mix collection at 06:05 local time for one additional credit.")
    args = parser.parse_args()
    if args.daily_collection and not args.brief_10m:
        parser.error("--daily-collection requires --brief-10m")
    if args.brief_10m and args.mode != "brief":
        parser.error("--brief-10m requires --mode brief")
    policy = {}
    if args.float_budget is not None or args.float_floor is not None:
        floor = args.float_floor if args.float_floor is not None else 1
        if (args.target != "crowpanel" or args.mode != "chatterbox" or
                not 1 <= (args.float_budget or 0) <= 1000 or not 1 <= floor <= 1000):
            parser.error("Float requires --target crowpanel --mode chatterbox and a budget and floor of 1–1000")
        policy = {"float": {"left": args.float_budget, "floor": floor}}
    if args.mode == "chatterbox" and (args.resume or not (args.switch or args.standalone)):
        parser.error("Chatterbox requires --standalone or --switch, outside journal recovery")
    if args.mode == "blockmonitor" and (args.fund or args.resume or not (args.standalone or args.switch)):
        parser.error("Block Monitor requires --standalone or --switch, without --fund or --resume")
    if args.timezone and args.mode != "brief":
        parser.error("--timezone requires --mode brief")
    if args.mode == "brief" and (args.resume or not (args.switch or args.standalone)):
        parser.error("World Brief requires --standalone or --switch, outside journal recovery")
    if args.hourly and (
        args.mode != "trivia"
        or not (args.switch or (args.standalone and (args.fund or args.resume)))
    ):
        parser.error(
            "--hourly requires --mode trivia and --switch or standalone funding/resume"
        )
    if args.hourly:
        print(
            "Automatic trivia costs 1 credit per hour until the balance reaches zero."
        )
    if args.switch and not args.mode:
        parser.error("--switch requires --mode")
    if args.mode and (args.wifi or args.forget):
        parser.error("--mode cannot be used with --wifi or --forget")
    selected = args.mode or "why"
    ports = [p.device for p in comports() if (p.vid, p.pid) == (0x303A, 0x1001)]
    if not args.port and len(ports) != 1:
        raise SystemExit("Connect one SmartThing or specify --port.")
    device = args.port or ports[0]
    warnings.simplefilter("error", getpass.GetPassWarning)
    with (
        ExitStack() as stack,
        serial.Serial(
            device, 115200, timeout=0.3, write_timeout=5
        ) as port,
    ):
        time.sleep(1)
        exchange(port, {"cmd": "hello"}, b"SMARTTHING/3")
        display = port.readline().strip()
        verify_display(display, args.target)
        if policy:
            exchange(port, {"cmd": "float_probe"}, b"FLOAT 1")
            print(f"New giveaway budget {args.float_budget}. Offer one credit per paid reply. "
                  f"Keep at least {floor} active at split time. Clear Brazil creates both tokens.")
        if selected == "chatterbox":
            try:
                exchange(port, {"cmd": "chatterbox"}, b"CHATTERBOX 600")
            except SystemExit as error:
                raise SystemExit("Ten-minute Chatterbox unavailable. Check the port and update the board firmware.") from error
            print("Chatterbox waits 10 minutes after displaying each reply and spends 1 Inference Credit per turn "
                  "until empty, including after restart or top-up. Use Pause to stop (OK on CrowPanel).")
        if selected == "blockmonitor":
            try:
                exchange(port, {"cmd": "blockmonitor"}, b"BLOCKMONITOR 600")
            except SystemExit as error:
                raise SystemExit("Block Monitor unavailable. Check the firmware and USB port.") from error
            print("Free public Bitcoin data from mempool.space every 10 minutes.")
        if selected == "brief":
            if display != b"DISPLAY CROWPANEL":
                raise SystemExit("World Brief requires CrowPanel firmware.")
            exchange(port, {"cmd": "brief"}, b"BRIEF 1")
            zone = args.timezone or "America/Toronto"
            if args.brief_10m:
                exchange(port, {"cmd": "brief_interval"}, b"BRIEF MIX 600")
                if args.daily_collection:
                    exchange(port, {"cmd": "daily_probe"}, b"DAILY MIX 1")
                    print(f"Extra purchase at 06:05 ({zone}). One credit per daily collection.")
                    policy["dailyMix"] = True
                print("Daily Mix every 10 minutes. Live news every sixth turn (up to 24 credits per day on current firmware). Older five-page firmware can spend up to 29.")
            else:
                print(f"World Brief buys at 06:00, 12:00 and 18:00 ({zone}).")
            print("Each scheduled or confirmed manual briefing costs one credit.")
        slot = None
        if args.standalone and not (args.switch or args.forget or args.wifi):
            send(port, {"cmd": "slot"})
            status = port.readline().strip()
            if status.startswith(b"BUSY "):
                raise SystemExit(
                    "Board already has a funded session. It was left unchanged."
                )
            if not re.fullmatch(rb"SLOT [a-f0-9]{64}", status):
                raise SystemExit("No empty device slot. Check SmartThing and retry.")
            slot = status[5:].decode()
            print(
                "Anyone with the board can spend stored credits. Use a small test budget."
            )
        balance = "0 credits" if slot else device_balance(port)
        confirm_target(args, device, display, balance)
        if args.switch:
            if selected == "trivia":
                exchange(port, {"cmd": "trivia"}, b"TRIVIA hourly")
            elif selected not in ("brief", "blockmonitor", "chatterbox"):
                exchange(port, {"cmd": "modes"}, b"MODES why haiku")
            print(
                "Starting a new chain replaces the last response. Your balance stays on the device."
            )
            switch = {"cmd": "switch", "mode": selected, "question": opening(selected)}
            if selected == "brief":
                switch["timezone"] = zone
                if args.brief_10m:
                    switch.update(briefTen=True, question="Daily Mix with live news.")
            if args.hourly:
                switch["hourly"] = True
            switch.update(policy)
            exchange(port, switch, b"LOADED")
            if selected == "chatterbox":
                print("Chatterbox saved. First turn in 10 minutes when funded.")
                return
            if selected == "blockmonitor":
                print("Block Monitor saved. Updates start automatically.")
                return
            if selected == "brief":
                print("Daily Mix saved. Every 10 minutes." if args.brief_10m else "World Brief saved. Press OK for Brief Now.")
                return
            title = (
                "Random Trivia"
                if selected == "trivia"
                else f"Infinite {selected.title()}"
            )
            print(f"{title} saved. Select Check offer on SmartThing.")
            return
        if args.forget:
            exchange(port, {"cmd": "forget"}, b"LOADED")
            print("Unfunded session cleared.")
            return
        journal = None
        if (args.fund and not args.standalone) or args.resume:
            password = getpass.getpass(
                "Journal passphrase (hidden, at least 12 characters): "
            )
            if len(password) < 12:
                raise SystemExit("Choose a longer passphrase.")
            if not args.resume and getpass.getpass("Confirm passphrase: ") != password:
                raise SystemExit("Passphrases differ.")
            journal = Journal(args.journal, password, args.resume, device_slot=slot)
            stack.callback(journal.lock.close)
        if args.resume:
            selected = journal.state.get("mode", "why")
            if selected not in ("why", "haiku", "trivia") or (
                args.mode and selected != args.mode
            ):
                raise SystemExit("Resume requires the saved mode. Omit --mode.")
        if selected == "trivia":
            exchange(port, {"cmd": "trivia"}, b"TRIVIA hourly")
        elif selected == "haiku":
            exchange(port, {"cmd": "modes"}, b"MODES why haiku")
        ssid = input("2.4 GHz Wi-Fi name: ")
        password = getpass.getpass("Wi-Fi password (hidden): ")
        if not 1 <= len(ssid.encode()) <= 32 or len(password.encode()) > 63:
            raise SystemExit("Invalid Wi-Fi name or password length.")
        if args.wifi:
            exchange(
                port, {"cmd": "wifi", "ssid": ssid, "password": password}, b"LOADED"
            )
            print("Wi-Fi updated. The payment session is unchanged.")
            return
        if not args.resume:
            question = opening(selected)
        if args.fund:
            token = getpass.getpass(
                "Paste a Clear Brazil Inference token (1-100 credits, hidden): "
            ).strip()
            amount = token_amount(token)
            if not amount:
                raise SystemExit(
                    "Expected a 1-100 credit Inference token from Clear Brazil."
                )
            if journal:
                journal.start(token, amount, question, selected)
        if journal:
            s = journal.state
            print(f"Budget: {s['amount']} credits. Saved to {journal.path}.")
            packet = {
                "question": s["question"],
                "token": s["token"],
                "key": s["key"],
                "amount": s["amount"],
                "pending": s["quote"] is not None,
                "quote": s["quote"] or "",
            }
            if args.standalone and s.get("answer") and not packet["pending"]:
                packet["answer"] = s["answer"][:320]
        elif args.fund:
            packet = {
                "question": question,
                "token": token,
                "amount": amount,
                "key": secrets.token_hex(32),
            }
        else:
            packet = {"question": question, "token": "", "amount": 0}
        packet["mode"] = selected
        if selected == "brief":
            packet["timezone"] = zone
            if args.brief_10m:
                packet.update(briefTen=True, question="Daily Mix with live news.")
        if args.hourly:
            packet["hourly"] = True
        if args.standalone:
            packet.update(standalone=True, slot=slot, **policy)
            if journal:
                if token_amount(s["token"]) != s["amount"]:
                    raise SystemExit(
                        "The journal asset or amount could not be verified."
                    )
                print(
                    "Moving this budget to the ESP32. The Mac journal will become a stale snapshot."
                )
                if input("Type MOVE to confirm: ").strip() != "MOVE":
                    raise SystemExit("Handoff cancelled before any changes.")
                journal.handoff(slot)
        exchange(
            port, dict(cmd="load", ssid=ssid, password=password, **packet), b"LOADED"
        )
        if args.standalone:
            print(
                f"Saved on SmartThing ({packet['amount']} credits). USB may now be disconnected if the battery is connected."
            )
        elif journal:
            supervise(port, journal)
        else:
            print("Loaded in RAM. Select Check offer for an unpaid test.")


if __name__ == "__main__":
    try:
        main()
    except (
        OSError,
        serial.SerialException,
        getpass.GetPassWarning,
        EOFError,
        KeyboardInterrupt,
        KeyError,
        ValueError,
        TypeError,
    ):
        raise SystemExit(
            "Stopped. Check the device first. Retry an interrupted handoff only with the same board, journal and flags."
        ) from None
