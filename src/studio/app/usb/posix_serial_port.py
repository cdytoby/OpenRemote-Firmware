import errno
import os
import select
import shutil
import subprocess
import termios


class PosixSerialPort:
    """Talks to the port through raw termios, not pyserial."""

    def __init__(self, port, baud):
        self._fd = self._open(port)
        attrs = termios.tcgetattr(self._fd)
        attrs[0] = 0
        attrs[1] = 0
        attrs[2] = termios.CS8 | termios.CLOCAL | termios.CREAD
        attrs[3] = 0
        speed = getattr(termios, f"B{baud}")
        attrs[4] = speed
        attrs[5] = speed
        attrs[6][termios.VMIN] = 0
        attrs[6][termios.VTIME] = 0
        termios.tcsetattr(self._fd, termios.TCSANOW, attrs)
        termios.tcflush(self._fd, termios.TCIFLUSH)

    def read(self, size):
        """Up to size bytes, or b"" after a short wait."""
        readable, _, _ = select.select([self._fd], [], [], 0.05)
        return os.read(self._fd, size) if readable else b""

    def write(self, data):
        """Returns how many bytes were accepted, which can be none."""
        try:
            return os.write(self._fd, data)
        except (BlockingIOError, InterruptedError):
            return 0

    def wait_until_writable(self):
        select.select([], [self._fd], [], 0.05)

    def flush(self):
        pass   # os.write() does not buffer

    def close(self):
        os.close(self._fd)

    @staticmethod
    def _open(port):
        try:
            return os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        except OSError as error:
            if error.errno == errno.EBUSY:
                raise RuntimeError(busy_port_message(port))
            # EACCES on Linux almost always means the user is not in the group
            # that owns /dev/tty*, not that anything is actually wrong. Distros
            # differ on the name ("dialout" on Debian/Ubuntu, "uucp" on Arch and
            # Fedora), so the real owning group is read off the device itself
            # rather than guessed at.
            if error.errno == errno.EACCES:
                group = owning_group(port)
                raise RuntimeError(f"No permission to open {port}. Add your user to the '{group}' group with: "
                                   f"sudo usermod -aG {group} $USER — then log out and back in.")
            raise


def owning_group(port):
    try:
        import grp
        return grp.getgrgid(os.stat(port).st_gid).gr_name
    except Exception:
        return "dialout"


def busy_port_message(port):
    message = ("USB serial port is busy. Close Arduino Serial Monitor, Arduino upload, "
               "or any other app using the port, then try again.")
    owners = port_owners(port)
    if owners:
        message += " Currently using it: " + ", ".join(owners) + "."
    return message


def port_owners(port):
    # lsof is not installed by default on every distro. Its absence
    # just means no owner names in the message, so this is best-effort.
    lsof = shutil.which("lsof") or "/usr/sbin/lsof"
    try:
        result = subprocess.run([lsof, port], capture_output=True, text=True, timeout=2)
    except (OSError, subprocess.SubprocessError):
        return []
    rows = [line.split() for line in result.stdout.splitlines()[1:] if line.strip()]
    return [row[0] + " PID " + row[1] for row in rows[:3] if len(row) >= 2]
