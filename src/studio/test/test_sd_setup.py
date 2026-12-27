"""Tests setting up the SD card inside a remote. test_download_mode.py says how to run them."""
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import studio_path  # noqa: F401
from pretend_remote import PretendRemote
from studio.environment import FACTORY_SD_TEMPLATE
from studio.jobs.factory_job import factory_job
from studio.setup import remote_sd_setup
from studio.setup.remote_sd_setup import FORMAT_ANY_CARD, FORMAT_UNREADABLE_CARD, KEEP_CARD, RemoteSdSetup
from studio.setup.setup_selection import setup_selection
from studio.usb import remote_connection

WEBCONFIG = b'<html><meta name="openremote-webconfig-version" content="4.2.0">' + b" " * 300 + b"</html>"
THEMES = (FACTORY_SD_TEMPLATE / "themes/Default/themes.json").read_bytes()


class SdSetup(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        webconfig = Path(folder.name, "webconfig.html")
        webconfig.write_bytes(WEBCONFIG)
        setup_selection.choose_webconfig(webconfig)
        self.addCleanup(setup_selection.clear)

    def set_up(self, remote, format_card):
        factory_job.reset("remote-sd", "", "setup")
        with mock.patch.object(remote_connection, "open_serial_port", lambda port: remote), \
             mock.patch.object(remote_sd_setup.time, "sleep"):
            factory_job.run(RemoteSdSetup("COM1", format_card, "7.2.0").run)
        return factory_job.state

    def test_an_empty_card_gets_every_file(self):
        remote = PretendRemote()
        state = self.set_up(remote, KEEP_CARD)
        self.assertEqual(state["error"], "")
        self.assertEqual(remote.files["/www/index.html"], WEBCONFIG)
        self.assertEqual(remote.files["/themes/Default/themes.json"], THEMES)
        self.assertIn("/config/runtime.json", remote.files)
        self.assertEqual(state["filesInstalled"], len(remote.files))

    def test_files_on_the_card_are_kept(self):
        remote = PretendRemote(files={"/config/runtime.json": b"settings", "/themes/Default/themes.json": THEMES,
                                      "/www/index.html": b"x" * len(WEBCONFIG)})
        self.assertEqual(self.set_up(remote, KEEP_CARD)["filesSkipped"], 1)
        self.assertEqual(remote.files["/config/runtime.json"], b"settings")
        self.assertEqual(remote.files["/www/index.html"], WEBCONFIG)

    def test_an_unreadable_card_is_formatted_only_when_asked(self):
        remote = PretendRemote(card_readable=False)
        state = self.set_up(remote, KEEP_CARD)
        self.assertTrue(state["cardUnreadable"])
        self.assertNotIn("FORMATSD", " ".join(remote.commands))
        self.assertEqual(self.set_up(remote, FORMAT_UNREADABLE_CARD)["error"], "")

    def test_format_erases_the_card(self):
        remote = PretendRemote(files={"/devices/tv.ir": b"x"})
        self.assertEqual(self.set_up(remote, FORMAT_ANY_CARD)["error"], "")
        self.assertNotIn("/devices/tv.ir", remote.files)


if __name__ == "__main__":
    unittest.main()
