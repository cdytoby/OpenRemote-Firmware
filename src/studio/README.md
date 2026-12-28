# OpenRemote Studio

The desktop app for the remote, for Windows and Linux. It installs the firmware over
USB, prepares the SD card, builds the infrared database, and repairs a remote that
does not start. For everyday changes, use [WebConfig](../webconfig/README.md).

[Install](#install) · [Features](#features) ·
[Supported firmware](#supported-firmware) · [How to use](#how-to-use) ·
[For developers](#for-developers) · [Credits](#credits)

## Install

Download Studio from the [releases page](../../../../releases):

| System | File |
|---|---|
| Windows 10 and 11, 64-bit | `OpenRemote-Studio-<version>-Windows.zip` |
| Linux, x86_64 | `OpenRemote-Studio-<version>-Linux.tar.gz` |

1. Extract the **whole folder**. The `_internal` folder must stay beside the program.
2. Start `OpenRemote Studio.exe` on Windows, or `OpenRemote Studio` on Linux.

Studio opens in your browser but runs only on your computer. Nothing else has to be
installed, and only *IRDB Builder* needs internet access.

**To stop it**, close its page in the browser; it stops shortly after. Closing its
console window or pressing Ctrl+C works too, but not while it is writing to a remote,
a dock or an SD card.

**To update it**, replace the folder. **To remove it**, delete the folder, and for its
settings and infrared database also these:

| Windows | Linux |
|---|---|
| `%APPDATA%\OpenRemote Studio` | `~/.local/share/OpenRemoteStudio` |
| `%LOCALAPPDATA%\OpenRemote Studio` | `~/.cache/OpenRemoteStudio` |

### Linux notes

Studio has been started on Debian 13 under WSL, but not on a Linux desktop.
Installing over USB is untested on Linux.

- **Nothing happens on a double-click:** open a terminal in the folder and type
  `./"OpenRemote Studio"`. If that says "Permission denied", first run
  `chmod +x "OpenRemote Studio"`.
- **A message about GLIBC** means the system is too old for this package.
- **Studio cannot open the USB port:** your account must be in the group that owns
  it. Studio names the group, usually `dialout` (Debian, Ubuntu, Fedora) or `uucp`
  (Arch). Then log out and back in:

  ```bash
  sudo usermod -aG dialout $USER
  ```
- **Choosing files** needs `zenity` or `kdialog`. Most desktops have one of them.

## Features

**New in this fork**

- Formats the SD card inside the remote, also one the remote cannot read
- Uses one firmware file for new remotes and for updates, and refuses a file that
  cannot start a new remote
- Installs the Sensor Test from a file you choose, so it can be updated separately
- Shows a console window on Windows, with messages while it runs

Studio for macOS was removed.

**All features**

- **Setup Remote:** installs the firmware, WebConfig, icons and themes in one step, on
  a new remote or to update one. WebConfig is optional if the remote already has it
- **Recovery:** repairs WebConfig or the SD card, backs up and
  restores the remote, and restores factory settings
- **IRDB Builder:** builds one infrared database from Flipper IRDB, the official
  Flipper firmware, probonopd/irdb, LIRC and Logitech Harmony
- **IRDB Browser:** searches that database by brand and model
- **Remote Config:** opens a remote's WebConfig by its Wi-Fi address
- **Set Up a New Dock:** installs dock firmware. Not tested in this fork, whose
  remote firmware no longer works with a dock

## Supported firmware

Studio works with OpenRemote Rev 6.

OMOTE Rev 5 has the same processor and should work too, but is untested. See
[Hardware compatibility](../../docs/HARDWARE.md).

| | This fork's firmware, `OpenRemote_<version>.bin` | The original's firmware 6.12 |
|---|---|---|
| Setup Remote | Yes | No, its file lacks parts that Studio installs |
| Prepare SD Card, Format SD card | Yes | No, needs 6.16 |
| Backup | Yes, from 7.1.0 | No |
| Other recovery actions | Yes | Yes |
| Infrared database | Yes | Yes |

Firmware 7.0.0 and newer needs Studio 3.0.0 or newer.

The infrared database needs remote firmware 5.86 and WebConfig 3.45, or newer. More in
[Compare to the original](../../README.md#compare-to-the-original).

## How to use

### Setting up a brand-new remote

You need the firmware `.bin` and the WebConfig `.html` from the
[releases page](../../../../releases), a USB cable and a microSD card.

1. Put the SD card in the remote and connect the remote over USB. Close other
   programs that use its USB port, such as a serial monitor.
2. In *Setup Remote*, choose the USB port and press **Detect**. If Studio does not
   find the board, tap Reset on the remote once and try again.
3. Press **Choose Firmware** and **Choose WebConfig**, and select the files.
   WebConfig is required for a new remote and with **Format SD card**. If the remote
   already has it, you can leave it out to keep the one on the SD card.
4. On a remote already in use, turn on **Make a backup of the remote first** to save everything
   to a file before anything is installed. It needs firmware 7.1.0 or newer.
   Turn on **Format SD card** only to erase everything on the card, backups included.
5. Press **Install**. Studio writes the firmware, waits for the remote to restart, and
   sets up the SD card. If the remote cannot read the card, Studio asks whether to
   format it.
6. On the remote, join your Wi-Fi in *Settings → Wi-Fi*, and continue in
   [WebConfig](../webconfig/README.md).

If only the SD card part fails, press **Install** again.

**To update a remote already in use**, follow the same steps. The settings, devices,
activities and backups on the SD card are kept, unless you format it. If the remote ran
firmware before 7.1, Bluetooth pairings and battery history are lost. If you formatted the
card, put your backup back with *Recovery → Restore Backup*.

**To check the hardware first**, press **Install Sensor Test** after **Detect** and
choose its file. Afterwards, install the firmware as above. See
[Sensor Test](../sensor-test/README.md).

### Recovery

These work over USB, without Wi-Fi. Leave the SD card in the remote, and choose the USB
port at the top.

| Action | What it does |
|---|---|
| **Install WebConfig** | Puts a WebConfig `.html` on the SD card, for when its page no longer opens |
| **Prepare SD Card** | **Erases the whole card, backups included**, formats it, and installs WebConfig, icons and themes. For a new card, one in the wrong format, or a clean start |
| **Backup** | Saves everything to one file on the computer: devices, activities, macros, own icons and themes, all settings with Wi-Fi and logins, Bluetooth pairings and battery history. Takes several minutes. A copy stays on the SD card |
| **Restore Backup** | Copies a backup to the SD card and restores it, also one from WebConfig or the remote. A full backup replaces the configuration; a backup of one kind, such as devices, is added to it. Bluetooth pairings and battery history come back only on the remote they are from, and if it has none |
| **Load .IR File** | Adds a Flipper `.ir` file as a device |
| **Restore Factory Settings** | Erases devices, activities, macros, own icons and themes, and all settings with Wi-Fi, logins and Bluetooth pairings. Keeps the firmware, WebConfig and the backups on the card |

**A backup contains your Wi-Fi passwords and logins in readable form.** Keep the file
private. Studio offers to make one before *Prepare SD Card* and *Restore Factory Settings*.

*Prepare SD Card* needs a remote that already runs firmware 6.16 or newer. On a blank
board, use *Setup Remote*.

**Before giving a remote away**, use *Restore Factory Settings* and then *Prepare SD
Card*: the card and its backups contain your Wi-Fi password and logins. Formatting does not overwrite
the old data, so recovery software may still find it. Keep or replace a card that
matters.

### If the remote's screen stays dark

If the screen went dark while Studio used the remote, and no button brings it back, the
remote is waiting for a firmware installation. Studio before 3.1.0 left it like that after
**Detect** if nothing was installed. Nothing is lost and no new firmware is needed:
connect the USB cable and press **Detect** in Studio 3.1.0 or newer, which restarts it.

### Infrared database

1. In *IRDB Builder*, choose the sources, press **Build OpenRemote.irdb** and choose a
   folder to save it in. The sources are downloaded from the internet; Logitech Harmony
   alone is 220 MB.
2. In WebConfig, open *Settings → Update the onboard IR database* and choose
   `OpenRemote.irdb` from that folder.

## For developers

Studio is one Python program, the same on Windows and Linux. It runs a small web
server, and its interface is a page in the browser:

    openremote_studio.py         starts Studio
    app/                         the program
      server/                    answers the page; one routes file per group of tabs
      jobs/                      long-running work, and the progress the page shows
      setup/                     detects and flashes a board, sets up the SD card
      recovery/                  backup, restore and the other repairs
      irdb/                      builds, searches and exports the infrared database
      firmware/                  checks firmware and WebConfig files
      usb/                       talks to the remote over its serial port
      dialogs/                   the file dialogs of Windows and Linux
      web/                       the page: index.html, css/ and js/
      factory/                   flash settings, and what it puts on the SD card
    themes/                      makes the default themes in app/factory (needs Pillow)
    version.txt                  the version
    requirements.txt             the libraries it uses
    requirements-build.txt       those, and what packaging needs
    studio.spec                  what goes into the package
    test/                        the tests
    build-windows.ps1            makes the Windows package
    build-linux.sh               makes the Linux package

### Building a package

You need Python 3.12 or newer, and internet access the first time. For a new
release, first raise the version in `version.txt`; it is the only place where it is
set. Then, from the repository root:

| Windows | Linux |
|---|---|
| `.\src\studio\build-windows.ps1` | `./src/studio/build-linux.sh` |

The script creates `.venv` in `src/studio`, a virtual environment with Studio's
libraries, and runs [PyInstaller](https://pyinstaller.org), which puts Studio,
the libraries and Python itself into one folder. That folder, with a copy of this
README, and a `.zip` or `.tar.gz` of it go to `releases/studio/<version>/`.
Neither `.venv` nor `releases/` is in Git. If `.venv` ever breaks, delete it and
run the script again.

**Windows.** If it refuses to run scripts, use
`powershell -ExecutionPolicy Bypass -File .\src\studio\build-windows.ps1`.

**Linux.** The package has to be built on Linux. WSL works too, also from the
checkout Windows uses: there, the virtual environment is in
`~/.cache/openremote-studio-build` instead. Debian and Ubuntu also need these
packages (`libpython3.13` is for Python 3.13; match your
version):

```bash
sudo apt install python3-venv binutils libpython3.13
```

A package only runs on systems whose glibc is at least as new as the one it was
built with, so build a release on the oldest distribution you want to support.

### Running from source

Run the build script once; it creates `.venv`. Then, in `src/studio`:

| Windows | Linux |
|---|---|
| `.\.venv\Scripts\python openremote_studio.py` | `.venv/bin/python openremote_studio.py` |

Changes to the program show after restarting Studio, and changes in `app/web` after
reloading the page. The JavaScript files are modules that the browser loads as they
are; there is no build step.

### Testing

The tests check that Studio never leaves a remote in the ESP32's download mode, saves
and restores backups correctly, sets up the SD card, builds and reads the infrared
database, and answers everything the page asks for. They need no remote. Run the build script once, then, from the top of the repository:

| Windows | Linux |
|---|---|
| `src\studio\.venv\Scripts\python -m unittest discover src/studio/test` | `src/studio/.venv/bin/python -m unittest discover src/studio/test` |

## Credits

This is a fork of [OpenRemote](https://github.com/LORDSn1per/OpenRemote-Firmware) by
LORDSn1per, based on its Studio 2.88. The infrared codes come from the projects named
under [Features](#features).
