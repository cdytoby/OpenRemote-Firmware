#!/usr/bin/env python3
import sys

from studio.application import run_studio
from studio.console_window import prepare_console
from studio.environment import prepare_environment


def main():
    own_console = prepare_console()
    try:
        prepare_environment()
        run_studio()
    except Exception as error:
        if not own_console:
            raise
        # The window would close before anyone could read this.
        print("\nStudio could not run: " + str(error), flush=True)
        input("Press Enter to close this window.")
        sys.exit(1)


if __name__ == "__main__":
    main()
