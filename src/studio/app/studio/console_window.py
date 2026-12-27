import sys

from studio.environment import APP_VERSION, IS_PACKAGED, IS_WINDOWS

STD_INPUT_HANDLE = -10
ENABLE_QUICK_EDIT_MODE = 0x40
ENABLE_EXTENDED_FLAGS = 0x80


def prepare_console():
    """Names the console window, and returns True if it is Studio's own and
    so disappears with it, rather than a terminal it was started from."""
    if sys.stdout:
        sys.stdout.reconfigure(errors="replace")
    if not IS_WINDOWS or not IS_PACKAGED:
        return False
    import ctypes
    kernel32 = ctypes.WinDLL("kernel32")
    if kernel32.GetConsoleProcessList((ctypes.c_uint32 * 2)(), 2) != 1:
        return False
    kernel32.SetConsoleTitleW("OpenRemote Studio " + APP_VERSION)
    # Without this, a click in the window selects text, and Studio then hangs
    # at its next message until the selection is cleared.
    kernel32.GetStdHandle.restype = ctypes.c_void_p
    stdin = ctypes.c_void_p(kernel32.GetStdHandle(STD_INPUT_HANDLE))
    mode = ctypes.c_uint32()
    if kernel32.GetConsoleMode(stdin, ctypes.byref(mode)):
        kernel32.SetConsoleMode(stdin, (mode.value & ~ENABLE_QUICK_EDIT_MODE) | ENABLE_EXTENDED_FLAGS)
    return True
