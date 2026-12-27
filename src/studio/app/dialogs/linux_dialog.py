import shutil
import subprocess
from pathlib import Path


def show_linux_dialog(title, directory=False, file_filter=None, save_as=""):
    """Returns the chosen path, or "".

    Linux has no single system file dialog the way Windows does, so
    this uses whichever of the two near-universal desktop helpers is present:
    zenity (GTK/GNOME) or kdialog (KDE). Both ship as separate packages, so
    neither is guaranteed - if the user has neither, that is reported plainly
    rather than failing with a bare FileNotFoundError, and the message names
    the packages to install.
    """
    zenity = shutil.which("zenity")
    kdialog = shutil.which("kdialog")
    if zenity:
        command = [zenity, *_zenity_arguments(title, directory, file_filter, save_as)]
    elif kdialog:
        command = [kdialog, *_kdialog_arguments(title, directory, file_filter, save_as)]
    else:
        raise RuntimeError("No file chooser is available. Install 'zenity' (GNOME/GTK desktops) "
                           "or 'kdialog' (KDE), then try again.")
    # A cancelled dialog exits non-zero on both tools. That is an ordinary
    # outcome, not an error, and must come back as "".
    result = subprocess.run(command, capture_output=True, text=True)
    return result.stdout.strip() if result.returncode == 0 else ""


def _zenity_arguments(title, directory, file_filter, save_as):
    arguments = ["--file-selection", "--title", title]
    if save_as:
        arguments += ["--save", "--confirm-overwrite", "--filename", str(Path.home() / save_as)]
    if directory:
        arguments.append("--directory")
    elif file_filter:
        arguments += ["--file-filter", file_filter]
    return arguments


def _kdialog_arguments(title, directory, file_filter, save_as):
    if directory:
        action = "--getexistingdirectory"
    elif save_as:
        action = "--getsavefilename"
    else:
        action = "--getopenfilename"
    arguments = ["--title", title, action, str(Path.home() / save_as)]
    if file_filter and not directory:
        arguments.append(file_filter)
    return arguments
