import os

from studio.environment import IS_WINDOWS

if IS_WINDOWS:
    import msvcrt
else:
    import fcntl


class InstanceLock:
    """Held by the one Studio process that runs the server."""

    def __init__(self, path):
        self._path = path
        self._file = None

    def acquire(self):
        file = open(self._path, "a+b")
        try:
            self._lock(file)
        except OSError:
            file.close()
            return False
        self._file = file
        return True

    def release(self):
        if self._file is None:
            return
        try:
            self._unlock(self._file)
        except OSError:
            pass
        self._file.close()
        self._file = None

    @staticmethod
    def _lock(file):
        if IS_WINDOWS:
            file.seek(0, os.SEEK_END)
            if file.tell() == 0:
                file.write(b"0")
                file.flush()
            file.seek(0)
            msvcrt.locking(file.fileno(), msvcrt.LK_NBLCK, 1)
        else:
            fcntl.flock(file.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)

    @staticmethod
    def _unlock(file):
        if IS_WINDOWS:
            file.seek(0)
            msvcrt.locking(file.fileno(), msvcrt.LK_UNLCK, 1)
        else:
            fcntl.flock(file.fileno(), fcntl.LOCK_UN)
