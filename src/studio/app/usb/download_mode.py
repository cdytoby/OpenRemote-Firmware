"""Keeps a remote out of the ESP32's download mode, where its screen stays dark."""
import time

import serial

# Ports whose board was seen running since Studio last had reason to doubt it.
RUNNING_PORTS = set()

# The bootloader's SYNC command. Only a chip in download mode answers it.
DOWNLOAD_SYNC = b"\xc0\x00\x08\x24\x00\x00\x00\x00\x00\x07\x07\x12\x20" + b"\x55" * 32 + b"\xc0"
DOWNLOAD_SYNC_REPLY = b"\xc0\x01\x08"


def restart_board(port):
    """Restarts the board into its firmware, out of the ESP32's download mode.

    In download mode the chip only waits for a flashing tool: the remote's screen
    is dark, buttons and movement do nothing, and its battery keeps it that way
    when the cable is pulled. Only a reset ends it.
    """
    RUNNING_PORTS.discard(port)
    connection = serial.Serial()
    connection.port = port
    connection.dtr = False   # IO0 high: start the firmware
    connection.rts = False
    connection.open()
    try:
        connection.rts = True    # EN low: hold in reset
        connection.dtr = False   # some Windows drivers send RTS only with DTR
        time.sleep(0.1)
        connection.rts = False
        connection.dtr = False
    finally:
        connection.close()


def in_download_mode(port):
    connection = serial.Serial()
    connection.port = port
    connection.baudrate = 115200   # what esptool leaves the bootloader at
    connection.timeout = 0.15
    connection.write_timeout = 1
    connection.dtr = False
    connection.rts = False
    connection.open()
    try:
        connection.reset_input_buffer()
        for _ in range(3):
            connection.write(DOWNLOAD_SYNC)
            if DOWNLOAD_SYNC_REPLY in connection.read(256):
                return True
        return False
    finally:
        connection.close()


def wake_from_download_mode(port):
    """Restarts a remote that an interrupted installation left in download mode."""
    if port in RUNNING_PORTS:
        return
    try:
        if in_download_mode(port):
            restart_board(port)
            print("The board on " + port + " was in download mode and has been restarted.")
    except Exception:
        return   # such as a busy port, which opening it for the job reports better
    RUNNING_PORTS.add(port)


def forget_running_ports():
    """Makes the next connection look for download mode again."""
    RUNNING_PORTS.clear()
