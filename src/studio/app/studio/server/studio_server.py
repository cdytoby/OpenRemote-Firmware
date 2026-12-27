import time
from http.server import ThreadingHTTPServer

from studio.server.activity import is_busy
from studio.server.request_handler import RequestHandler

IDLE_SECONDS = 15.0


class StudioServer(ThreadingHTTPServer):
    """Serves Studio's page to this computer only, on any free port."""

    def __init__(self):
        super().__init__(("127.0.0.1", 0), RequestHandler)
        self._client_last_seen = None

    @property
    def url(self):
        return f"http://127.0.0.1:{self.server_port}/"

    def mark_client_seen(self):
        self._client_last_seen = time.monotonic()

    def stop_when_idle(self):
        while not self._is_idle():
            time.sleep(1.0)
        print("No Studio page is open in the browser any more. Stopping.", flush=True)
        self.shutdown()

    def _is_idle(self):
        return (self._client_last_seen is not None
                and time.monotonic() - self._client_last_seen > IDLE_SECONDS
                and not is_busy())
