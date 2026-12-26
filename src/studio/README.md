<div align="center">
  <img src="../../docs/images/openremote-studio.jpg" alt="OpenRemote Studio — design, configure, control" width="100%">

  ### The desktop toolkit

  Turns a bare circuit board into a working remote, finds the infrared codes
  for your equipment, and rescues a remote that will not start.

  <a href="#download">Download</a> ·
  <a href="#running-studio">Running it</a> ·
  <a href="#what-it-does">What it does</a> ·
  <a href="#setting-up-a-brand-new-remote">First-time setup</a> ·
  <a href="#recovery">Recovery</a> ·
  <a href="#for-developers">Developers</a>
</div>

---

> **New in Studio 2.87: the entire Logitech Harmony IR database.** The remote
> can now store ALL of it: **257,210 devices with over 13 million IR
> commands**. Build it in *IRDB Builder* with *Logitech Harmony* ticked. It
> goes into the same OpenRemote.irdb as the Flipper, IRDB and LIRC devices,
> giving 271,761 devices in one 129 MB file, and the remote searches it
> straight from WebConfig.
>
> **You need the latest Studio (2.88 or newer) and WebConfig (3.45 or newer)**, plus remote
> firmware 5.86 or newer. Older versions cannot read the new database format.

## Download

Always the newest build:

| Platform | Download |
|---|---|
| **Windows** — 10 and 11, 64-bit | [**Download for Windows**](https://github.com/LORDSn1per/OpenRemote-Firmware/releases/latest/download/OpenRemote-Studio-2.88-Windows.zip) |
| **Linux** — x86_64 | [**Download for Linux**](https://github.com/LORDSn1per/OpenRemote-Firmware/releases/latest/download/OpenRemote-Studio-2.88-Linux.AppImage) |

There is nothing to install and no account to make. Python and everything else
Studio needs is included. Only *IRDB Builder* needs internet access.

---

## Running Studio

1. Extract the **whole folder**. The `_internal` folder must stay beside the
   program.
2. Start `OpenRemote Studio.exe` on Windows, or `OpenRemote Studio` on Linux.

Studio opens in your default browser but runs entirely on your own computer.
Nothing you load into it is sent anywhere.

**Stopping it.** Studio stops by itself shortly after you close its page in the
browser. On Windows it also has a console window, and runs for as long as that
window is there; closing the window stops Studio too. On Linux, start it from a
terminal to see the same messages. Ctrl+C works on both. Don't stop Studio while
it is writing to a remote, a dock or an SD card.

Starting Studio again while it is running only opens its page.

**Removing it.** Delete the folder. Settings and the infrared database are kept
separately; delete these as well to remove every trace:

| Windows | Linux |
|---|---|
| `%APPDATA%\OpenRemote Studio` | `~/.local/share/OpenRemoteStudio` |
| `%LOCALAPPDATA%\OpenRemote Studio` | `~/.cache/OpenRemoteStudio` |

### Linux notes

Up to 2.88 the download is an AppImage: mark it executable (`chmod +x`) and run
it. Later versions are a `.tar.gz` to extract.

- **Nothing happens on a double-click.** Some file managers do not start
  programs. Open a terminal in the folder and type `./"OpenRemote Studio"`. If
  that says "Permission denied", run `chmod +x "OpenRemote Studio"` once.
- **A message about GLIBC** means the system is too old for this package.
- **Studio cannot open the USB port.** The remote appears as `/dev/ttyACM0` or
  `/dev/ttyUSB0`, and your account must be in the group that owns it. Studio
  names the group in its message. Usually it is `dialout` (Debian, Ubuntu, Mint,
  Fedora) or `uucp` (Arch):

  ```bash
  sudo usermod -aG dialout $USER
  ```

  Then log out and back in.
- **Choosing files** needs `zenity` (GNOME, Cinnamon, XFCE) or `kdialog` (KDE
  Plasma). One of them is almost always installed already.
- **ARM** computers such as a Raspberry Pi are not supported.

Studio has been started on Debian 13 under WSL, but not on a Linux desktop. USB
flashing and SD card setup are untested on Linux, so please report anything that
does not work.

---

## What it does

### Remote Config
Connect over USB or type your remote's Wi-Fi address. Studio reads what is on
the remote and lets you edit it: devices, activities, macros, screen layouts,
icons and themes.

### IRDB Builder & Browser
Builds the infrared database so you can pick your TV, amplifier or set-top box
by make and model instead of teaching every button by hand. It combines five
sources: Flipper IRDB, the official Flipper firmware set, probonopd/irdb, LIRC
and the Logitech Harmony archive. Together that is 271,761 devices in about
130 MB. The Browser shows how many devices, brands and buttons each source
adds, and you can search all of them or only Logitech Harmony.

To put the database on a remote, use WebConfig: it sends it straight to the SD
card, and the remote then searches it on its own.

### Setup New Remote
Writes the firmware, partition table and a complete SD card in one pass, to a
blank board or one that is already in use. See
[Setting up a brand-new remote](#setting-up-a-brand-new-remote).

### Set Up a New Dock
The same for a dock: flashes an ESP32-C3 and prepares it for pairing. Choose a
complete dock image, `firmware.factory.bin` from a PlatformIO build. After that
first flash, every later dock update goes over the air.

### Recovery
For a remote that will not boot or has lost its configuration. See
[Recovery](#recovery).

---

## Which firmware file

Every firmware version is one file, `OpenRemote_<version>.bin`. It has the
firmware, and the bootloader and partition table that a blank board needs. What
happens to the data in the remote depends on where you use it:

| In Studio | Writes | Your settings |
|---|---|---|
| *Recovery → Update Firmware* | Only the firmware | **Kept** |
| *Setup New Remote* | Everything, on any board, blank or not | **Kept on the SD card**; Bluetooth pairings and battery history are lost |

The remote keeps a copy of its settings on the SD card, Wi-Fi networks and logins
included, and loads them from there when it starts.

Versions before 6.17 came as two files. For those, *Setup New Remote* needs the
one whose name ends in `factory.bin`.

Do not install 6.17 or newer over Wi-Fi with an old WebConfig: firmware before 6.15
accepts the file but writes it to the wrong place.

---

## Setting up a brand-new remote

You need the firmware `.bin`, a WebConfig `.html`, a USB cable, and
an SD card. It does not have to be formatted: if the remote cannot read the card,
Studio asks whether to format it, which erases it, and then finishes the setup.
That needs remote firmware 6.16 or newer. A card the remote can read is only
formatted if you turn on **Format SD card**.

1. Put the SD card in the remote and plug the remote in over USB. Close the
   Arduino Serial Monitor if it is open.
2. In *Setup New Remote*, choose the USB port and press **Detect**. There is no
   button to hold down; if Studio cannot find the board, tap Reset once and try
   again.
3. Choose the firmware and WebConfig files. Turn on **Format SD card** only to
   erase everything on the card, backups included, and start from scratch.
4. Press **Install**. Studio writes the firmware, waits for the remote to
   restart, and puts the folders, WebConfig, icons and themes on the card.
5. When it restarts, join it to your Wi-Fi and switch to
   [WebConfig](../webconfig/README.md) for everyday changes.

On a remote that was already in use, the settings, devices, activities and backups
on the SD card stay, unless you turned on **Format SD card**, and the remote uses
them again. Pair Bluetooth devices again afterwards.

To start over, use *Recovery → Restore Factory Settings*. It keeps the backups on
the card, which contain your Wi-Fi password and logins. Before giving a remote
away, use *Prepare SD Card* as well. It formats the card without overwriting the
old data, which recovery software may still find, so keep or replace a card that
matters.

If only the SD card part fails, press **Install** again.

### Checking the hardware first

After Detect, **Install Sensor Test** installs a hardware self-test instead. It
checks every display bus pin, the SD card and the microphone, and prints a
pass/fail report to the USB serial monitor. The SD card, with your
settings, is not changed; Bluetooth pairings are lost. Studio asks for its file,
which is not included: build it from [`src/sensor-test/`](../sensor-test/).

Afterwards, choose the OpenRemote firmware and WebConfig and press **Install**.

---

## Recovery

These work over USB, with the SD card left in the remote:

- **Update Firmware** — installs a firmware `.bin` and keeps every setting: saved
  Wi-Fi, Bluetooth pairings, devices, activities and display options.
- **Install WebConfig** — restores the browser configurator to the SD card.
- **Prepare SD Card** — **erases the whole card, backups included**, and sets it
  up again: the remote formats it, then Studio installs the folders, a WebConfig
  `.html` you choose, icons and themes. For a new card, one in the wrong format
  (exFAT, NTFS), or a clean start. Needs remote firmware 6.16 or newer, so on a
  blank board use *Setup New Remote* first.
- **Load Backup** and **Load .IR File** — restore a saved configuration.
- **Restore Factory Settings** — start over.

---

## For developers

Studio is one Python program, the same on Windows and Linux:

    app/openremote_studio.py     the application
    app/studio.html              its interface
    app/factory/                 flash settings, and what it puts on a new SD card
    themes/                      makes the default themes in app/factory
    version.txt                  the version
    requirements.txt             the libraries it uses
    requirements-build.txt       those, and what packaging needs
    studio.spec                  what goes into the package
    build-windows.ps1            makes the Windows package
    build-linux.sh               makes the Linux package

### Building a package

You need Python 3.12 or newer, and internet access the first time. Raise the
version in `version.txt` before building a new release. Then, from the repository
root:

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

**Linux.** The package has to be built on Linux. WSL works too, but in a clone of
its own, because Windows and Linux cannot share one `.venv`. Debian and Ubuntu
also need these packages (`libpython3.13` is for Python 3.13; match your
version):

```bash
sudo apt install python3-venv binutils libpython3.13
```

A package only runs on systems whose glibc is at least as new as the one it was
built with, so build a release on the oldest distribution you want to support.

### Running from source

Once a build script has created `.venv`, in `src/studio`:

| Windows | Linux |
|---|---|
| `.\.venv\Scripts\python app\openremote_studio.py` | `.venv/bin/python app/openremote_studio.py` |

Packages are attached to
[Releases](https://github.com/LORDSn1per/OpenRemote-Firmware/releases/latest)
rather than committed.
