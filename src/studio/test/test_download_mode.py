"""Tests that Studio never leaves a remote in download mode, its screen dark.

    src\\studio\\.venv\\Scripts\\python -m unittest discover src/studio/test     (Windows)
    src/studio/.venv/bin/python -m unittest discover src/studio/test         (Linux)

No remote is needed: a pretend serial port behaves like an ESP32 on one.
"""
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

# Studio makes its data folders when it loads. Keep them away from the real ones.
FOLDER = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
for name in ("APPDATA", "LOCALAPPDATA", "XDG_DATA_HOME", "XDG_CACHE_HOME"):
    os.environ[name] = FOLDER.name
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "app"))
import openremote_studio as studio
import serial


class Board:
    """An ESP32 behind a USB serial chip: RTS holds it in reset, DTR selects download mode."""
    def __init__(self, download=False):
        self.download, self.resets = download, 0


def pretend_serial(board):
    class Port:
        def __init__(self):
            self.port, self.is_open, self._rts, self._dtr, self.reply = None, False, False, False, b""

        dtr = property(lambda self: self._dtr, lambda self, value: setattr(self, "_dtr", value))

        @property
        def rts(self): return self._rts

        @rts.setter
        def rts(self, value):
            if self.is_open and self._rts and not value:
                board.resets += 1
                board.download = self._dtr
            self._rts = value

        def open(self): self.is_open = True
        def close(self): self.is_open = False
        def reset_input_buffer(self): self.reply = b""
        def read(self, size=1): return self.reply

        def write(self, data):
            answers = board.download and data == studio.DOWNLOAD_SYNC
            self.reply = b"\xc0\x01\x08\x04\x00\x07\x07\x12\x20\x00\x00\x00\x00\xc0" if answers else b""
            return len(data)
    return Port


class DownloadMode(unittest.TestCase):
    def use(self, board, chip="ESP32-S3", error=None):
        def esptool(arguments):
            board.download = True
            if error: raise RuntimeError(error)
            if arguments[arguments.index("--after") + 1] == "hard_reset": board.download = False
            return "Chip is " + chip + " (revision v0.2)"
        studio.RUNNING_PORTS.clear()
        for patch in (mock.patch.object(serial, "Serial", pretend_serial(board)),
                      mock.patch.object(studio, "run_esptool", esptool)):
            patch.start()
            self.addCleanup(patch.stop)
        return board

    def test_detect_restarts_the_remote(self):
        board = self.use(Board())
        self.assertEqual(studio.detect_factory_board("COM1")["device"], "remote")
        self.assertFalse(board.download)

    def test_failed_detect_restarts_the_remote(self):
        board = self.use(Board(), error="no answer")
        with self.assertRaises(RuntimeError): studio.detect_factory_board("COM1")
        self.assertFalse(board.download)

    def test_detect_leaves_a_dock_as_it_is(self):
        board = self.use(Board(), chip="ESP32-C3")
        self.assertEqual(studio.detect_factory_board("COM1")["device"], "dock")
        self.assertEqual(board.resets, 0)

    def test_failed_installation_restarts_the_remote(self):
        board = self.use(Board(), error="cable pulled")
        with self.assertRaises(RuntimeError):
            studio.write_complete_image("COM1", "x.bin", studio.DEVICE_SPECS["remote"], "80m", "16MB")
        self.assertFalse(board.download)

    def test_connecting_rescues_a_remote_in_download_mode(self):
        board = self.use(Board(download=True))
        studio.wake_from_download_mode("COM1")
        self.assertEqual((board.download, board.resets), (False, 1))

    def test_connecting_does_not_restart_a_running_remote(self):
        board = self.use(Board())
        studio.wake_from_download_mode("COM1")
        studio.wake_from_download_mode("COM1")
        self.assertEqual(board.resets, 0)


if __name__ == "__main__":
    unittest.main()
