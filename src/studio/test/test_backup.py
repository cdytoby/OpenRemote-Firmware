"""Tests saving a backup from a remote and restoring it, over a pretend USB port.

Run with the other tests; test_download_mode.py says how.
"""
import json
import os
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from test_download_mode import studio

BACKUP = json.dumps({"format": "OpenRemote Full Backup", "category": "full-backup",
                     "counts": {"devices": 2}, "data": "\u00e4" * 9000}).encode()


class Remote:
    """Answers like the firmware's handleUsbCommand()."""
    def __init__(self, version="7.1.0", backup=BACKUP, error="", stop_at=None):
        self.version, self.backup, self.error, self.stop_at = version, backup, error, stop_at
        self.out, self.sent, self.commands = b"", 0, []

    def say(self, text): self.out += ("ORUSB " + text + "\n").encode()

    def write(self, data):
        for line in bytes(data).decode().split("\n"):
            command = line.removeprefix("ORUSB ")
            if command: self.commands.append(command)
            if command == "PING": self.say(json.dumps({"ok": True, "firmwareVersion": self.version}))
            elif command == "BACKUP" or command.startswith("RESTORE "): self.say('{"ok":true,"started":true}')
            elif command == "BACKUPSTATUS":
                self.say(json.dumps({"ok": True, "running": False, "name": "" if self.error else "b.json",
                                     "error": self.error, "restarting": True}))
            elif command == "READ /backups/b.json": self.say("FILE %d CHUNKED" % len(self.backup))
            elif command == "NEXT":
                chunk = self.backup[self.sent:self.sent + 4096]
                if self.stop_at is not None and self.sent >= self.stop_at:
                    self.say('{"ok":false,"error":"SD read failed"}')
                    continue
                self.out += b"ORUSB DATA %d %d\n" % (self.sent, len(chunk)) + chunk + b"\n"
                self.sent += len(chunk)
                if self.sent == len(self.backup): self.say("DONE")
        return len(data)

    def read(self, size=1):
        data, self.out = self.out[:size], self.out[size:]
        return data

    def flush(self): pass
    def close(self): pass


class Backup(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.path = os.path.join(folder.name, "saved.json")

    def back_up(self, remote):
        studio.reset_factory_state("backup", "")
        with mock.patch.object(studio, "open_serial_port", lambda port: (remote, None)), \
             mock.patch.object(studio.os, "name", "nt"):
            studio.backup_remote("COM1", self.path)
        self.assertFalse(studio.FACTORY_STATE["running"])
        self.assertFalse(studio.USB_TRANSFER_STATE["active"])
        self.assertFalse(os.path.exists(self.path + ".part"))
        return studio.FACTORY_STATE["error"]

    def test_the_file_is_saved_unchanged(self):
        self.assertEqual(self.back_up(Remote()), "")
        self.assertEqual(Path(self.path).read_bytes(), BACKUP)
        self.assertTrue(studio.FACTORY_STATE["done"])

    def test_a_failure_leaves_an_existing_file_alone(self):
        Path(self.path).write_text("older backup")
        self.assertIn("card is full", self.back_up(Remote(error="card is full")))
        self.assertIn("SD read failed", self.back_up(Remote(stop_at=4096)))
        self.assertIn("not valid JSON", self.back_up(Remote(backup=BACKUP[:-5])))
        self.assertIn("other than a full backup", self.back_up(Remote(backup=b'{"category":"devices"}')))
        self.assertEqual(Path(self.path).read_text(), "older backup")

    def test_older_firmware_is_told_what_to_do(self):
        remote = Remote(version="7.0.0")
        self.assertIn("Update Firmware", self.back_up(remote))
        self.assertNotIn("BACKUP", remote.commands)

    def test_restore(self):
        remote = Remote()
        with mock.patch.object(studio, "open_serial_port", lambda port: (remote, None)), \
             mock.patch.object(studio.os, "name", "nt"):
            self.assertEqual(studio.usb_restore_backup("COM1", "b.json"),
                             {"ok": True, "name": "b.json", "restarting": True})
        self.assertIn("RESTORE b.json", remote.commands)


if __name__ == "__main__":
    unittest.main()
