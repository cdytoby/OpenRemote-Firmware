"""Tests that the server has what the page asks for. test_download_mode.py says how to run them."""
import json
import re
import threading
import unittest
import urllib.error
import urllib.request

import studio_path  # noqa: F401
from studio.environment import APP_VERSION, WEB_DIR
from studio.server.request_handler import RequestHandler
from studio.server.studio_server import StudioServer

SCRIPTS = "\n".join(file.read_text(encoding="utf-8") for file in WEB_DIR.glob("js/*.js"))


class Server(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.server = StudioServer()
        threading.Thread(target=cls.server.serve_forever, daemon=True).start()
        cls.addClassCleanup(cls.server.server_close)
        cls.addClassCleanup(cls.server.shutdown)

    def get(self, path):
        with urllib.request.urlopen(self.server.url + path) as response:
            return response.headers["Content-Type"], response.read()

    def test_every_file_of_the_page_is_served(self):
        _, page = self.get("")
        files = re.findall(r'(?:src|href)="([^"]+)"', page.decode())
        files += ["js/" + name for name in re.findall(r"from '\./([^']+)'", SCRIPTS)]
        for file in files:
            with self.subTest(file):
                content_type, data = self.get(file)
                self.assertEqual(data, (WEB_DIR / file).read_bytes())
                if file.endswith(".js"): self.assertIn("text/javascript", content_type)

    def test_the_page_only_asks_for_routes_that_exist(self):
        gets = set(re.findall(r"getJson\([`']([^`'?]+)", SCRIPTS))
        posts = set(re.findall(r"(?:postJson|postFile|postSetup)\('([^'?]+)", SCRIPTS))
        posts |= set(re.findall(r"path: '([^']+)'", SCRIPTS))
        self.assertEqual(gets, set(RequestHandler.GET_ROUTES))
        self.assertEqual(posts, set(RequestHandler.POST_ROUTES))

    def test_answers_and_errors(self):
        self.assertEqual(json.loads(self.get("app/ping")[1]), {"ok": True, "version": APP_VERSION})
        for path in ("nothing", "../openremote_studio.py", "%2e%2e/version.txt"):
            with self.assertRaises(urllib.error.HTTPError) as caught: self.get(path)
            self.assertEqual(caught.exception.code, 404)
            caught.exception.close()


if __name__ == "__main__":
    unittest.main()
