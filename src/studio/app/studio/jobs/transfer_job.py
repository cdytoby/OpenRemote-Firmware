import threading

from studio.jobs.job_already_running import JobAlreadyRunning


class TransferJob:
    """Sends one file from the Recovery tab to the remote.

    A WebConfig HTML is well over a megabyte and the USB transfer is
    acknowledged window-by-window, so it needs real byte progress rather than a
    spinner.
    """

    def __init__(self):
        self._lock = threading.Lock()
        self.state = {"running": False, "done": False, "error": "", "sent": 0, "total": 0, "status": "Ready."}

    def is_running(self):
        return self.state["running"]

    def start(self, target, *args, total):
        with self._lock:
            if self.is_running():
                raise JobAlreadyRunning("A USB transfer is already running.")
            self.state.update({"running": True, "done": False, "error": "", "sent": 0,
                               "total": total, "status": "Connecting to the remote..."})
        threading.Thread(target=self.run, args=(target, *args), daemon=True).start()

    def run(self, target, *args):
        """target returns the message to show once it has succeeded."""
        try:
            status = target(*args)
            self.state.update({"running": False, "done": True, "sent": self.state["total"], "status": status})
        except Exception as error:
            self.state.update({"running": False, "done": True, "error": str(error),
                               "status": "Failed: " + str(error)})

    def progress(self, status):
        """The callback that reports an upload's progress under this status."""
        def report(sent, total):
            self.state.update({"sent": sent, "total": total, "status": status})
        return report


transfer_job = TransferJob()
