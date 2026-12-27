import os
import threading
import webbrowser
from pathlib import Path

from studio.environment import APP_VERSION, DATA_DIR
from studio.instance_lock import InstanceLock
from studio.running_instance import forget_running_instance, record_running_instance, running_instance_url
from studio.server.studio_server import StudioServer


def run_studio():
    print("OpenRemote Studio " + APP_VERSION, flush=True)
    # The browser starts in the folder Studio is in. On Windows, Studio's own
    # folder could then not be deleted or replaced until the browser is closed.
    os.chdir(Path.home())
    lock = InstanceLock(DATA_DIR / "instance.lock")
    if not lock.acquire():
        open_running_instance()
        return
    try:
        serve_until_page_closes()
    finally:
        lock.release()


def open_running_instance():
    """Opens a tab onto the Studio that already owns the server.

    Closing that tab does not touch the other process; that one keeps running
    exactly as it was.
    """
    url = running_instance_url()
    if not url:
        raise RuntimeError("Studio is already running but does not answer. Close its window, then start it again.")
    print("Studio is already running. Opening " + url, flush=True)
    webbrowser.open(url)


def serve_until_page_closes():
    with StudioServer() as server:
        try:
            record_running_instance(server.server_port)
            threading.Thread(target=server.stop_when_idle, daemon=True).start()
            # On its own thread, so it already answers when the browser opens.
            server_thread = threading.Thread(target=server.serve_forever, daemon=True)
            server_thread.start()
            announce(server.url)
            webbrowser.open(server.url)
            # The browser tab is the app: stop_when_idle() shuts the server
            # down once the tab stops making requests. Waiting in short steps lets
            # Ctrl+C through on Windows.
            while server_thread.is_alive():
                server_thread.join(0.5)
        except KeyboardInterrupt:
            print("Stopping.", flush=True)
            server.shutdown()
        finally:
            forget_running_instance()


def announce(url):
    print(f"""
Studio is running and opens in your browser: {url}

It stops by itself shortly after you close the page in the browser. You can
also close this window or press Ctrl+C, but not while Studio is writing to a
remote, a dock or an SD card.
""", flush=True)
