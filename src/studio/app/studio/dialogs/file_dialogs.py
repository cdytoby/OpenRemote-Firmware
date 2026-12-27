"""The questions Studio asks with the system's own file dialogs. "" means cancelled."""
import time

from studio.dialogs.linux_dialog import show_linux_dialog
from studio.dialogs.windows_dialog import show_windows_dialog
from studio.environment import IS_WINDOWS


def choose_release_folder():
    title = "Choose where to save the OpenRemote.irdb release folder"
    if IS_WINDOWS:
        return show_windows_dialog(
            "$dialog=New-Object System.Windows.Forms.FolderBrowserDialog; "
            f"$dialog.Description='{title}';",
            "SelectedPath")
    return show_linux_dialog(title, directory=True)


def choose_firmware_file():
    return _choose_file("Choose OpenRemote Firmware", "ESP32 firmware", ["*.bin"])


def choose_sensor_test_file():
    return _choose_file("Choose OpenRemote Sensor Test", "ESP32 firmware", ["*.bin"])


def choose_webconfig_file():
    return _choose_file("Choose OpenRemote WebConfig", "OpenRemote WebConfig", ["*.html", "*.htm"])


def choose_backup_target():
    title = "Save the backup of the remote"
    name = "OpenRemote_Backup_" + time.strftime("%Y-%m-%d_%H-%M") + ".json"
    if IS_WINDOWS:
        path = show_windows_dialog(
            "$dialog=New-Object System.Windows.Forms.SaveFileDialog; "
            f"$dialog.Title='{title}'; $dialog.Filter='OpenRemote backup (*.json)|*.json'; "
            f"$dialog.FileName='{name}';",
            "FileName")
    else:
        path = show_linux_dialog(title, file_filter="*.json", save_as=name)
    return path + ".json" if path and not path.lower().endswith(".json") else path


def _choose_file(title, description, patterns):
    if IS_WINDOWS:
        windows_patterns = ";".join(patterns)
        return show_windows_dialog(
            "$dialog=New-Object System.Windows.Forms.OpenFileDialog; "
            f"$dialog.Title='{title}'; $dialog.Filter='{description} ({windows_patterns})|{windows_patterns}';",
            "FileName")
    return show_linux_dialog(title, file_filter=" ".join(patterns))
