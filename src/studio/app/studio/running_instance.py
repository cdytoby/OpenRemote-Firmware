"""Where a running Studio can be reached, so that a second start can find it."""
import json
import os
import time
import urllib.request

from studio.environment import APP_VERSION, DATA_DIR

INSTANCE_STATE = DATA_DIR / "instance.json"


def record_running_instance(port):
    INSTANCE_STATE.write_text(json.dumps({"pid": os.getpid(), "port": port, "version": APP_VERSION}),
                              encoding="utf-8")


def forget_running_instance():
    try:
        if int(_read_state().get("pid", 0)) == os.getpid():
            INSTANCE_STATE.unlink(missing_ok=True)
    except (OSError, ValueError):
        pass


def running_instance_url(timeout=5.0):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        try:
            url = f"http://127.0.0.1:{int(_read_state()['port'])}/"
            with urllib.request.urlopen(url + "app/ping", timeout=0.6) as response:
                if json.loads(response.read()).get("ok"):
                    return url
        except (OSError, ValueError, KeyError):
            pass
        time.sleep(0.15)
    return None


def _read_state():
    return json.loads(INSTANCE_STATE.read_text(encoding="utf-8"))
