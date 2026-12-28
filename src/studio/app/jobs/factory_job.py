import re
import threading

from app.jobs.job_already_running import JobAlreadyRunning

LOG_LINES = 120


class FactoryJob:
    """The one setup, installation or backup job that can run at a time.

    The page polls `state` and draws it. "id" tells it one job from the next.
    """

    def __init__(self):
        self._lock = threading.Lock()
        self._thread = None
        self.state = {"id": 0, "running": False, "operation": "", "view": "setup", "progress": 0,
                      "status": "Ready to set up or update a remote.", "error": "", "done": False, "log": []}

    def is_running(self):
        """True only if a job is genuinely still executing.

        state["running"] used to be trusted on its own, so a worker that
        died without clearing it latched the flag on forever: every later attempt
        was refused with 409 and the front end's poller kept re-disabling the
        Install button, which is why a failed run could only be recovered by
        restarting Studio. Checking the thread is alive makes a stale flag
        self-healing.
        """
        with self._lock:
            return self._is_running()

    def require_idle(self):
        if self.is_running():
            raise JobAlreadyRunning("Another operation is already running.")

    def start(self, target, *args, operation, status, view):
        with self._lock:
            if self._is_running():
                raise JobAlreadyRunning("Another operation is already running.")
            self.reset(operation, status, view)
            self._thread = threading.Thread(target=self.run, args=(target, *args), daemon=True)
            self._thread.start()

    def run(self, target, *args):
        try:
            target(*args)
        except Exception as error:
            self.fail(error)

    def reset(self, operation, status, view):
        """view is the tab that started the job.

        Setup and Recovery share this one job channel, and the UI used to guess
        which tab's widgets to update - which leaked a Recovery job's progress
        bar, status line and log into the Setup tab three separate times. The
        owner is now recorded here and the front end renders only that view.
        """
        self.state.update({
            "id": self.state["id"] + 1, "running": True, "operation": operation, "progress": 0, "status": status,
            "view": view, "error": "", "done": False, "log": [],
            "filesInstalled": 0, "bytesInstalled": 0, "filesSkipped": 0,
            "bytesSent": 0, "bytesTotal": 0,
            "foldersCreated": 0, "foldersTotal": 0, "cardMb": 0,
            "cardUnreadable": False, "webConfigMissing": False, "port": "",
        })

    def update(self, **changes):
        self.state.update(changes)

    def finish(self, **changes):
        self.state.update({"running": False, "done": True, "progress": 100, "error": "", **changes})

    def fail(self, error):
        self.state.update({"running": False, "done": False, "error": str(error), "status": "Failed."})

    def log(self, message):
        message = re.sub(r"\x1b\[[0-9;?]*[A-Za-z]", "", str(message)).strip()
        if not message:
            return
        self.state["status"] = message
        self.state["log"] = (self.state["log"] + [message])[-LOG_LINES:]
        percentages = re.findall(r"(?:\(|\s)(\d{1,3})\s*%", message)
        if percentages:
            percentage = min(100, int(percentages[-1]))
            self.state["progress"] = max(self.state["progress"], 5 + int(percentage * 0.9))

    def _is_running(self):
        if not self.state["running"]:
            return False
        if self._thread is None:
            return False
        if not self._thread.is_alive():
            self.state["running"] = False
            return False
        return True


factory_job = FactoryJob()
