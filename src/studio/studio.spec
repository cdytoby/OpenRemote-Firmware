# PyInstaller settings for OpenRemote Studio, the same on Windows and Linux.
# Used by build-windows.ps1 and build-linux.sh.
from pathlib import Path
from PyInstaller.utils.hooks import collect_data_files

app = Path(SPECPATH) / "app"

a = Analysis(
    [str(app / "openremote_studio.py")],
    datas=[
        (str(Path(SPECPATH) / "version.txt"), "."),
        (str(app / "studio.html"), "."),
        (str(app / "OpenRemote.png"), "."),
        (str(app / "openremote_product.png"), "."),
        (str(app / "factory"), "factory"),
        # esptool reads its flasher stubs from data files.
        *collect_data_files("esptool"),
    ],
)
exe = EXE(
    PYZ(a.pure),
    a.scripts,
    exclude_binaries=True,
    name="OpenRemote Studio",
    icon=str(app / "OpenRemoteIcon.png"),
    # The window shows that Studio is running, and closing it stops Studio.
    console=True,
)
COLLECT(exe, a.binaries, a.datas, name="OpenRemote Studio")
