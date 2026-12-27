import io

from studio.jobs.factory_job import factory_job


class FactoryConsole(io.TextIOBase):
    """Turns what a program prints into lines of the job's log."""

    def __init__(self):
        self.pending = ""

    def writable(self):
        return True

    def isatty(self):
        return False

    def write(self, text):
        self.pending += str(text).replace("\r", "\n")
        *lines, self.pending = self.pending.split("\n")
        for line in lines:
            factory_job.log(line)
        return len(text)

    def flush(self):
        if self.pending:
            factory_job.log(self.pending)
            self.pending = ""
