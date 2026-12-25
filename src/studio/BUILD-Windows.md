# Building OpenRemote Studio for Windows

You need Python 3.12 or newer. From the repository root:

```powershell
.\src\studio\build-windows.ps1
```

If Windows refuses to run scripts, use
`powershell -ExecutionPolicy Bypass -File .\src\studio\build-windows.ps1`.

The first run creates `.venv` in `src/studio`, a virtual environment, and
downloads Studio's libraries into it. `.venv` is not in Git; if it ever breaks,
delete it and run the script again.

The result, a folder and a `.zip` of it, goes to `releases/studio/<version>/`,
which is not in Git either. The version is `APP_VERSION` in
`app/openremote_studio.py`.

The script uses [PyInstaller](https://pyinstaller.org), which puts Studio, its
libraries and Python itself into one folder with an `.exe`. `studio.spec` says
what goes in. `README-Windows.txt` is the text users get with it.

## Firmware images

Studio installs three ready-made images from `app/factory/`. Without them
Studio starts and builds, but these buttons fail:

| File | Needed for |
|---|---|
| `OpenRemote_2.03_factory.bin` | Setup New Remote. Only its first 64 KB is used, the bootloader and partition table; the firmware itself is the file the user chooses. |
| `OpenRemote_Sensor_Test_2.10_factory.bin` | Install Sensor Test. Built from [`src/sensor-test/`](../sensor-test/). |
| `OpenRemote_Dock_bootstrap.bin` | Set Up a New Dock: the dock's bootloader and partition table. |

They were taken from the released Studio 2.88 for Windows. `manifest.json` lists
the size and SHA-256 of each, and Studio refuses a file that does not match, so
update it when you replace one. Studio should not depend on them in the long
run; see [docs/TODO.md](../../docs/TODO.md).
