import contextlib
import io

from studio.setup.factory_console import FactoryConsole
from studio.setup.tee import Tee


def run_esptool(arguments):
    """Runs esptool, and returns what it printed."""
    try:
        import esptool
    except Exception as error:
        raise RuntimeError("The bundled ESP32 flashing engine could not load: " + str(error))
    console = FactoryConsole()
    captured = io.StringIO()
    output = Tee(console, captured)
    try:
        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(output):
            esptool.main(arguments)
    except SystemExit as error:
        code = error.code if isinstance(error.code, int) else 1
        if code:
            raise RuntimeError("ESP32 flashing engine stopped with error " + str(code) + ".")
    finally:
        console.flush()
    return captured.getvalue()
