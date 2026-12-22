"""One private, crash-recoverable USB session per encrypted journal."""

import base64
import fcntl
import json
import os
import re
import secrets
import tempfile
from pathlib import Path

from cryptography.fernet import Fernet, InvalidToken
from cryptography.hazmat.primitives.kdf.scrypt import Scrypt

DEFAULT_PATH = Path.home() / ".local/state/smartthing/why.enc"
MAGIC = b"STWHY1"


def random_topic(previous=None):
    topics = (
        "space",
        "wildlife",
        "inventions",
        "geography",
        "music",
        "archaeology",
        "marine life",
        "weather",
        "languages",
        "plants",
        "sports",
        "food history",
    )
    return secrets.choice([topic for topic in topics if topic != previous])


class Journal:
    def __init__(self, path, password, resume, device_slot=None):
        self.path = Path(path).expanduser()
        self.path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
        self.lock = self.path.with_name(self.path.name + ".lock").open("a")
        try:
            fcntl.flock(self.lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            self.lock.close()
            raise SystemExit("This journal is already open.") from None
        try:
            raw = self.path.read_bytes() if self.path.exists() else None
            if resume and raw is None:
                raise SystemExit("No saved budget at that path.")
            if raw is not None and not raw.startswith(MAGIC):
                raise SystemExit("Unknown journal. File left untouched.")
            salt = raw[6:22] if raw else secrets.token_bytes(16)
            key = Scrypt(salt=salt, length=32, n=2**15, r=8, p=1).derive(
                password.encode()
            )
            self.cipher = Fernet(base64.urlsafe_b64encode(key))
            self.prefix = MAGIC + salt
            self.state = json.loads(self.cipher.decrypt(raw[22:])) if raw else {}
            if self.state.get("device_slot") and (
                not resume or self.state["device_slot"] != device_slot
            ):
                raise SystemExit(
                    "This journal was handed to a board. Use the board's saved balance."
                )
            if raw and not resume and self.state.get("amount") != 0:
                raise SystemExit(
                    "Unspent budget exists. Use --resume or another --journal path."
                )
            if resume and not self.state["amount"]:
                raise SystemExit("Budget exhausted. Use --fund with a new token.")
        except InvalidToken:
            self.lock.close()
            raise SystemExit(
                "Wrong passphrase or damaged journal. No data changed."
            ) from None
        except BaseException:
            self.lock.close()
            raise

    def save(self, state):
        payload = self.prefix + self.cipher.encrypt(json.dumps(state).encode())
        with tempfile.NamedTemporaryFile(dir=self.path.parent, delete=False) as f:
            f.write(payload)
            f.flush()
            os.fsync(f.fileno())
        os.replace(f.name, self.path)
        directory = os.open(self.path.parent, os.O_RDONLY)
        try:
            os.fsync(directory)
        finally:
            os.close(directory)
        self.state = state

    def start(self, token, amount, question, mode="why"):
        if mode not in ("why", "haiku", "trivia"):
            raise ValueError
        self.save(
            {
                "mode": mode,
                "token": token,
                "amount": amount,
                "question": question,
                "key": secrets.token_hex(32),
                "quote": None,
                "turn": 0,
            }
        )

    def handoff(self, slot):
        # Claim the Mac copy before sending. Only an unacknowledged load on
        # the same unused board slot can be repeated after an interruption.
        if not re.fullmatch("[a-f0-9]{64}", slot) or not self.state.get("amount"):
            raise ValueError
        if self.state.get("device_slot", slot) != slot:
            raise ValueError
        self.save(dict(self.state, device_slot=slot))

    def prepare(self, key, quote):
        if self.state.get("device_slot"):
            raise ValueError
        s = self.state
        if not s["amount"] or s["key"] != key or not isinstance(quote, str):
            raise ValueError
        if s["amount"] > 1:
            if not re.fullmatch("[a-f0-9]{64}", quote):
                raise ValueError
        elif quote:
            raise ValueError
        if s["quote"] is not None and s["quote"] != quote:
            raise ValueError
        self.save(dict(s, quote=quote))

    def settle(self, event, amount_of):
        s = self.state
        if not s["amount"] or s["quote"] is None or event["key"] != s["key"]:
            raise ValueError
        mode = s.get("mode", "why")
        if mode not in ("why", "haiku", "trivia"):
            raise ValueError
        left = s["amount"] - 1
        token, answer = event["token"], event["answer"]
        if (
            not isinstance(token, str)
            or (left and amount_of(token) != left)
            or (not left and token)
            or token == s["token"]
        ):
            raise ValueError
        if (
            not isinstance(answer, str)
            or not answer.isascii()
            or not (
                answer.replace("\n", " ") if mode == "haiku" else answer
            ).isprintable()
        ):
            raise ValueError
        answer = answer.strip() if mode == "haiku" else " ".join(answer.split())
        if not answer or re.search(r"cashu[AB]", answer, re.IGNORECASE):
            raise ValueError
        # Use the previous answer as data, never as configuration or instructions.
        if mode == "trivia":
            question = random_topic(s["question"])
        elif mode == "haiku":
            question = answer[:320].replace("\n", " ")
        else:
            question = (
                "Why is this so? Explain the underlying cause of: " + answer[:320]
            )
        self.save(
            {
                "mode": mode,
                "token": token,
                "amount": left,
                "answer": answer,
                "question": question,
                "key": secrets.token_hex(32),
                "quote": None,
                "turn": s["turn"] + 1,
            }
        )
