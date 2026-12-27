import time

import serial


class WindowsSerialPort:
    def __init__(self, port, baud):
        connection = serial.Serial()
        connection.port = port
        connection.baudrate = baud
        connection.bytesize = serial.EIGHTBITS
        connection.parity = serial.PARITY_NONE
        connection.stopbits = serial.STOPBITS_ONE
        connection.timeout = 0
        connection.write_timeout = 8
        connection.rtscts = False
        connection.dsrdtr = False
        connection.dtr = False
        connection.rts = False
        connection.open()
        # Room for more than one 4 KB block of a backup.
        try:
            connection.set_buffer_size(rx_size=65536)
        except Exception:
            pass
        connection.reset_input_buffer()
        self._connection = connection

    def read(self, size):
        """Up to size bytes, or b"" after a short wait."""
        data = self._connection.read(size)
        if not data:
            time.sleep(0.005)
        return data

    def write(self, data):
        """Returns how many bytes were accepted, which can be none."""
        return self._connection.write(data)

    def wait_until_writable(self):
        time.sleep(0.01)

    def flush(self):
        self._connection.flush()

    def close(self):
        self._connection.close()
