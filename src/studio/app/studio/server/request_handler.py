import json
from http.server import BaseHTTPRequestHandler
from urllib.parse import parse_qs, urlsplit

from studio.jobs.job_already_running import JobAlreadyRunning
from studio.server import app_routes, irdb_routes, recovery_routes, setup_routes
from studio.server.activity import is_busy
from studio.server.web_files import read_web_file
from studio.setup.setup_selection import setup_selection

COPY_BLOCK_BYTES = 1024 * 1024


class RequestHandler(BaseHTTPRequestHandler):
    """Answers the page. A route is a function that takes this handler and
    returns what to send back as JSON, or raises."""

    GET_ROUTES = {**app_routes.GET, **setup_routes.GET, **irdb_routes.GET, **recovery_routes.GET}
    POST_ROUTES = {**setup_routes.POST, **irdb_routes.POST, **recovery_routes.POST}

    def do_GET(self):
        self.server.mark_client_seen()
        path = urlsplit(self.path).path
        if path in self.GET_ROUTES:
            self._send_answer(self.GET_ROUTES[path])
            return
        # Serving the page is a fresh session: drop any firmware/WebConfig
        # picked in a previous one so they are not silently reused. Skipped
        # while a job is running so a mid-run refresh cannot clear them.
        if path == "/" and not is_busy():
            setup_selection.clear()
        self._send_web_file(path)

    def do_POST(self):
        self.server.mark_client_seen()
        path = urlsplit(self.path).path
        if path in self.POST_ROUTES:
            self._send_answer(self.POST_ROUTES[path])
        else:
            self.send_error(404)

    def log_message(self, *args):
        pass

    def query(self, name):
        return parse_qs(urlsplit(self.path).query).get(name, [""])[0].strip()

    def json_body(self):
        return json.loads(self.body() or b"{}")

    def body(self):
        return self.rfile.read(self._body_length())

    def copy_body_to(self, file):
        remaining = self._body_length()
        while remaining:
            block = self.rfile.read(min(COPY_BLOCK_BYTES, remaining))
            if not block:
                raise RuntimeError("The upload ended early.")
            file.write(block)
            remaining -= len(block)

    def _body_length(self):
        return int(self.headers.get("Content-Length") or 0)

    def _send_answer(self, route):
        status = 200
        try:
            answer = route(self)
        except JobAlreadyRunning as error:
            status, answer = 409, {"ok": False, "error": str(error)}
        except Exception as error:
            status, answer = 400, {"ok": False, "error": str(error)}
        self._send(status, "application/json", json.dumps(answer, ensure_ascii=False).encode("utf-8"))

    def _send_web_file(self, path):
        file = read_web_file(path)
        if file:
            self._send(200, *file)
        else:
            self.send_error(404)

    def _send(self, status, content_type, data):
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)
