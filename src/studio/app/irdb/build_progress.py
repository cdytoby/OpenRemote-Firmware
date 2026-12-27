LOG_LINES = 1000


class BuildProgress:
    """What the IRDB Builder tab shows. The page polls `state`."""

    def __init__(self):
        self.state = {"running": False, "done": False, "error": "", "progress": 0, "downloaded_mb": 0.0,
                      "current": "Ready.", "log": ["Ready."], "records": 0, "bin_mb": 0.0}

    def is_running(self):
        return self.state["running"]

    def start(self):
        self.state.update({"running": True, "done": False, "error": "", "progress": 0,
                           "downloaded_mb": 0.0, "records": 0, "bin_mb": 0.0})

    def update(self, **changes):
        self.state.update(changes)

    def add_downloaded(self, size):
        self.state["downloaded_mb"] += size / 1024 / 1024

    def log(self, message):
        print(message, flush=True)
        self.state["current"] = message
        self.state["log"] = (self.state["log"] + [message])[-LOG_LINES:]

    def finish(self):
        self.state.update({"running": False, "done": True, "progress": 100})

    def fail(self, error):
        self.state.update({"running": False, "error": str(error)})
        self.log("ERROR: " + str(error))


build_progress = BuildProgress()
