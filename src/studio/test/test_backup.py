"""Tests saving a backup from a remote and restoring it, over a pretend USB port.

Run with the other tests; test_download_mode.py says how.
"""
import os
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import studio_path  # noqa: F401
from pretend_remote import BACKUP, PretendRemote
from studio.jobs.factory_job import factory_job
from studio.recovery.remote_backup import restore_backup, save_backup
from studio.usb import remote_connection


def connected(remote):
    return mock.patch.object(remote_connection, "open_serial_port", lambda port: remote)


class Backup(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.path = os.path.join(folder.name, "saved.json")

    def back_up(self, remote):
        factory_job.reset("backup", "", "recovery")
        with connected(remote):
            factory_job.run(save_backup, "COM1", self.path)
        self.assertFalse(factory_job.state["running"])
        self.assertFalse(os.path.exists(self.path + ".part"))
        return factory_job.state["error"]

    def test_the_file_is_saved_unchanged(self):
        self.assertEqual(self.back_up(PretendRemote()), "")
        self.assertEqual(Path(self.path).read_bytes(), BACKUP)
        self.assertTrue(factory_job.state["done"])

    def test_a_failure_leaves_an_existing_file_alone(self):
        Path(self.path).write_text("older backup")
        self.assertIn("card is full", self.back_up(PretendRemote(error="card is full")))
        self.assertIn("SD read failed", self.back_up(PretendRemote(stop_at=4096)))
        self.assertIn("not valid JSON", self.back_up(PretendRemote(backup=BACKUP[:-5])))
        self.assertIn("other than a full backup", self.back_up(PretendRemote(backup=b'{"category":"devices"}')))
        self.assertEqual(Path(self.path).read_text(), "older backup")

    def test_older_firmware_is_told_what_to_do(self):
        remote = PretendRemote(version="7.0.0")
        self.assertIn("in WebConfig", self.back_up(remote))
        self.assertNotIn("BACKUP", remote.commands)

    def test_restore(self):
        remote = PretendRemote()
        with connected(remote):
            self.assertEqual(restore_backup("COM1", "b.json"),
                             {"ok": True, "name": "b.json", "restarting": True})
        self.assertIn("RESTORE b.json", remote.commands)


if __name__ == "__main__":
    unittest.main()
