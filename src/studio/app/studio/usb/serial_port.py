from studio.environment import IS_WINDOWS
from studio.usb.download_mode import wake_from_download_mode

if IS_WINDOWS:
    from studio.usb.windows_serial_port import WindowsSerialPort as SerialPort
else:
    from studio.usb.posix_serial_port import PosixSerialPort as SerialPort

SERIAL_BAUD = 460800


def open_serial_port(port):
    wake_from_download_mode(port)
    return SerialPort(port, SERIAL_BAUD)
