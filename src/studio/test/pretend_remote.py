import json

BACKUP = json.dumps({"format": "OpenRemote Full Backup", "category": "full-backup",
                     "counts": {"devices": 2}, "data": "\u00e4" * 9000}).encode()


class PretendRemote:
    """A serial port with a remote on it, which answers like the firmware's handleUsbCommand()."""
    def __init__(self, version="7.1.0", backup=BACKUP, error="", stop_at=None, files=None, card_readable=True):
        self.version, self.backup, self.error, self.stop_at = version, backup, error, stop_at
        self.files, self.card_readable = dict(files or {}), card_readable
        self.out, self.sent, self.commands = b"", 0, []
        self.receiving, self.received, self.expected = None, b"", 0

    def say(self, text): self.out += ("ORUSB " + text + "\n").encode()

    def write(self, data):
        if self.receiving: self.receive(bytes(data))
        else:
            for line in bytes(data).decode().split("\n"):
                command = line.removeprefix("ORUSB ")
                if command: self.answer(command)
        return len(data)

    def answer(self, command):
        self.commands.append(command)
        name, *arguments = command.split(" ")
        if name == "PING": self.say(json.dumps({"ok": True, "firmwareVersion": self.version, "uptimeSec": 99}))
        elif name in ("BACKUP", "RESTORE"): self.say('{"ok":true,"started":true}')
        elif name == "BACKUPSTATUS":
            self.say(json.dumps({"ok": True, "running": False, "name": "" if self.error else "b.json",
                                 "error": self.error, "restarting": True}))
        elif command == "READ /backups/b.json":
            self.sent = 0
            self.say("FILE %d CHUNKED" % len(self.backup))
        elif name == "NEXT": self.send_block()
        elif name in ("WRITE", "IRFILE"):
            self.receiving = arguments[0] if name == "WRITE" else "/devices/" + arguments[0]
            self.received, self.expected = b"", int(arguments[1])
            self.say("READY 4096")
        elif name == "STAT":
            self.say(json.dumps({"ok": True, "exists": arguments[0] in self.files,
                                 "size": len(self.files.get(arguments[0], b""))}))
        elif name == "FORMATSD":
            formatted = not arguments or not self.card_readable
            if formatted: self.files, self.card_readable = {}, True
            self.say(json.dumps({"ok": True, "formatted": formatted}))
        elif name == "PREPARESD" and self.card_readable:
            self.say(json.dumps({"ok": True, "foldersCreated": 1, "foldersTotal": 14, "cardMb": 8000,
                                 "runtimeExists": "/config/runtime.json" in self.files}))
        elif name == "PREPARESD": self.say('{"ok":false,"cardUnreadable":true,"error":"cannot read"}')
        elif name == "FACTORYRESET": self.say('{"ok":true}')

    def receive(self, data):
        self.received += data
        if len(self.received) < self.expected:
            self.say("ACK %d" % len(self.received))
            return
        self.files[self.receiving] = self.received
        self.say(json.dumps({"ok": True, "path": self.receiving}))
        self.receiving = None

    def send_block(self):
        if self.stop_at is not None and self.sent >= self.stop_at:
            self.say('{"ok":false,"error":"SD read failed"}')
            return
        block = self.backup[self.sent:self.sent + 4096]
        self.out += b"ORUSB DATA %d %d\n" % (self.sent, len(block)) + block + b"\n"
        self.sent += len(block)
        if self.sent == len(self.backup): self.say("DONE")

    def read(self, size=1):
        data, self.out = self.out[:size], self.out[size:]
        return data

    def flush(self): pass
    def close(self): self.out = b""
