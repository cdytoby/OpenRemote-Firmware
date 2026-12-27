import glob

from serial.tools import list_ports

from studio.environment import IS_WINDOWS


def usb_ports():
    if IS_WINDOWS:
        return [port.device for port in list_ports.comports()]
    # The ESP32-S3's native USB CDC enumerates as /dev/ttyACM*; a board behind a
    # CP210x/CH34x/FTDI bridge appears as /dev/ttyUSB*.
    return sorted(glob.glob("/dev/ttyACM*") + glob.glob("/dev/ttyUSB*"))
