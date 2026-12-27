"""Tests starting Studio. Run with the other tests; test_download_mode.py says how."""
import os
import unittest
from pathlib import Path
from unittest import mock

import studio_path  # noqa: F401
from studio import application


class Start(unittest.TestCase):
    def test_the_browser_does_not_keep_studios_folder_open(self):
        self.addCleanup(os.chdir, os.getcwd())
        folders = []
        # As if Studio already runs, so that it only opens the browser.
        with mock.patch.object(application.InstanceLock, "acquire", return_value=False), \
             mock.patch.object(application, "running_instance_url", return_value="http://127.0.0.1/"), \
             mock.patch.object(application.webbrowser, "open", lambda url: folders.append(Path.cwd())):
            application.run_studio()
        self.assertEqual(folders, [Path.home()])


if __name__ == "__main__":
    unittest.main()
