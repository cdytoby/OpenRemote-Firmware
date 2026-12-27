import json
import re
import time

from studio.usb.download_mode import forget_running_ports
from studio.usb.firmware_version import version_at_least
from studio.usb.serial_port import open_serial_port
from studio.usb.usb_lock import USB_LOCK

USB_FIRMWARE = "1.24"  # the first with the USB commands
MAX_BLOCK = 4096


class RemoteConnection:
    """A remote on a USB port, speaking the firmware's ORUSB commands.

    Use it in a with statement, which holds the USB lock until it ends.
    """

    def __init__(self, port, minimum_firmware=USB_FIRMWARE, handshake_timeout=30, open_timeout=0):
        self.port = port
        self.hello = {}
        self._minimum_firmware = minimum_firmware
        self._handshake_timeout = handshake_timeout
        self._open_timeout = open_timeout
        self._serial = None

    def __enter__(self):
        USB_LOCK.acquire()
        try:
            self._open()
            self._handshake()
            self._require_firmware()
        except BaseException:
            self._close()
            raise
        return self

    def __exit__(self, *_):
        self._close()

    @property
    def uptime(self):
        """Seconds the remote had been running when it answered, or None."""
        return self.hello.get("uptimeSec")

    @property
    def firmware_version(self):
        return str(self.hello.get("firmwareVersion", "unknown"))

    def send(self, command):
        self._write(("ORUSB " + command + "\n").encode("ascii"))

    def read_json(self, timeout):
        reply = self._read_line(timeout)
        if not reply.startswith("{"):
            raise RuntimeError("Unexpected remote response: " + reply[:80])
        return json.loads(reply)

    def request(self, command, timeout):
        """Sends a command and returns the remote's JSON reply."""
        self.send(command)
        return self.read_json(timeout)

    def file_size(self, path):
        """The size of a file on the SD card, or None if it is not there.

        Also None for firmware older than 2.71, which has no STAT command.
        """
        try:
            info = self.request("STAT " + path, timeout=15)
        except (RuntimeError, TimeoutError, ValueError):
            return None
        return int(info.get("size", 0)) if info.get("ok") and info.get("exists") else None

    def write_file(self, path, payload, progress=None):
        return self._upload(f"WRITE {path} {len(payload)}", payload, progress)

    def write_ir_file(self, filename, payload, progress=None):
        return self._upload(f"IRFILE {filename} {len(payload)}", payload, progress)

    def read_file(self, path, progress):
        try:
            self.send("READ " + path)
            header = self._read_transfer_line("Remote rejected the file read.", timeout=12)
            match = re.fullmatch(r"FILE (\d+) CHUNKED", header)
            if not match:
                raise RuntimeError("Unexpected remote USB response: " + header[:80])
            return self._read_chunks(int(match.group(1)), progress)
        except Exception:
            self._cancel_transfer()
            raise

    def _open(self):
        """Tries for open_timeout: the port of a remote that just restarted can be gone briefly."""
        deadline = time.time() + self._open_timeout
        while True:
            try:
                self._serial = open_serial_port(self.port)
                return
            except Exception:
                if time.time() >= deadline:
                    raise
                time.sleep(1)

    def _close(self):
        try:
            if self._serial:
                self._serial.close()
        except Exception:
            pass
        finally:
            self._serial = None
            USB_LOCK.release()

    def _handshake(self):
        deadline = time.time() + self._handshake_timeout
        last_error = "No OpenRemote USB response"
        while time.time() < deadline:
            try:
                self._write(b"\nORUSB PING\n")
                response = self.read_json(timeout=1.2)
                if response.get("ok"):
                    self.hello = response
                    return
                last_error = response.get("error", "Remote rejected ping.")
            except Exception as error:
                last_error = str(error)
            time.sleep(0.35)
        forget_running_ports()
        raise TimeoutError(last_error + ". Make sure firmware " + USB_FIRMWARE + " or newer is installed, "
                           "the remote is awake, and Arduino Serial Monitor is closed.")

    def _require_firmware(self):
        if not version_at_least(self.firmware_version, self._minimum_firmware):
            raise RuntimeError("Remote USB answered, but firmware " + self.firmware_version
                               + " does not support this USB feature. Flash OpenRemote firmware "
                               + self._minimum_firmware + " or newer.")

    def _write(self, data):
        view = memoryview(data)
        sent = 0
        deadline = time.time() + max(8, len(data) / 4000)
        while sent < len(view):
            written = self._serial.write(view[sent:])
            if written:
                sent += written
                continue
            if time.time() >= deadline:
                raise TimeoutError(f"Only sent {sent} of {len(view)} byte(s) to the remote.")
            self._serial.wait_until_writable()
        self._serial.flush()

    def _read_line(self, timeout):
        """The next line the remote addressed to Studio; others are its log.

        Reads single bytes, because a line can be followed by a block of data.
        """
        deadline = time.time() + timeout
        line = b""
        while time.time() < deadline:
            byte = self._serial.read(1)
            if byte != b"\n":
                line += byte
                continue
            text = line.decode("utf-8", "ignore").strip()
            if text.startswith("ORUSB "):
                return text[6:]
            line = b""
        raise TimeoutError("No OpenRemote USB response. Check the port and that the remote is awake.")

    def _read_exact(self, length, timeout):
        deadline = time.time() + timeout
        data = bytearray()
        while len(data) < length and time.time() < deadline:
            data.extend(self._serial.read(min(MAX_BLOCK, length - len(data))))
        if len(data) != length:
            raise TimeoutError(f"Only read {len(data)} of {length} byte(s) from the remote.")
        return bytes(data)

    def _read_transfer_line(self, default_error, timeout):
        """A line of a transfer. A JSON reply in its place is the remote refusing."""
        line = self._read_line(timeout)
        if line.startswith("{"):
            raise RuntimeError(json.loads(line).get("error", default_error))
        return line

    def _upload(self, command, payload, progress):
        self.send(command)
        ready = self._read_transfer_line("Remote rejected the upload.", timeout=12)
        match = re.fullmatch(r"READY (\d+)", ready)
        if not match:
            raise RuntimeError("Unexpected remote upload response: " + ready[:80])
        window = int(match.group(1))
        if window < 32 or window > MAX_BLOCK:
            raise RuntimeError("Remote supplied an invalid upload window.")
        sent = 0
        while sent < len(payload):
            chunk = payload[sent:sent + window]
            self._write(chunk)
            sent += len(chunk)
            response = self._read_line(timeout=20)
            if progress:
                progress(sent, len(payload))
            if sent == len(payload):
                result = json.loads(response)
                if not result.get("ok"):
                    raise RuntimeError(result.get("error", "Remote rejected the upload."))
                return result
            if response != f"ACK {sent}":
                raise RuntimeError("Remote upload acknowledgement was missing or out of sequence.")
        raise RuntimeError("USB upload contained no data.")

    def _read_chunks(self, size, progress):
        data = bytearray()
        while True:
            if len(data) < size:
                self.send("NEXT")
            frame = self._read_transfer_line("Remote stopped the file transfer.", timeout=15)
            if frame == "DONE":
                break
            data.extend(self._read_chunk(frame, len(data), size))
            progress(len(data), size)
        if len(data) != size:
            raise RuntimeError(f"Only read {len(data)} of {size} byte(s) from the remote.")
        return bytes(data)

    def _read_chunk(self, frame, expected_offset, size):
        match = re.fullmatch(r"DATA (\d+) (\d+)", frame)
        if not match:
            raise RuntimeError("Unexpected remote USB transfer frame: " + frame[:80])
        offset, length = int(match.group(1)), int(match.group(2))
        if offset != expected_offset or not 1 <= length <= MAX_BLOCK or offset + length > size:
            raise RuntimeError("Remote USB transfer frame was out of sequence.")
        chunk = self._read_exact(length, timeout=15)
        separator = self._read_exact(1, timeout=3)
        if separator == b"\r":
            separator = self._read_exact(1, timeout=3)
        if separator != b"\n":
            raise RuntimeError("Remote USB transfer frame was not terminated correctly.")
        return chunk

    def _cancel_transfer(self):
        try:
            self.send("CANCEL")
        except Exception:
            pass
