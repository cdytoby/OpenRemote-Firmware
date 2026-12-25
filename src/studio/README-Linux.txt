OpenRemote Studio {VERSION} for Linux
=================================

HOW TO RUN IT
-------------
    1. Extract the complete OpenRemote-Studio-{VERSION}-Linux folder.
    2. Run the file "OpenRemote Studio" inside it.

Studio opens in your web browser. Keep the _internal folder beside the program.
There is no installer and nothing to set up.

Some file managers do not start programs on a double-click. In that case open a
terminal in the folder and type:

    ./"OpenRemote Studio"

If that says "Permission denied", the extracting tool dropped the permission to
run the file. Restore it once with:

    chmod +x "OpenRemote Studio"

Closing the browser tab also closes Studio after a short idle period.


REQUIREMENTS
------------
A recent 64-bit Intel or AMD Linux system (x86_64, sometimes called amd64) and a
web browser. If Studio stops with a message about GLIBC, the system is too old
for this package.

Python is included. You do not need to install Python, pip, Arduino IDE,
PlatformIO, or have an internet connection.

This build will NOT run on ARM machines such as a Raspberry Pi. Ask if you need
an aarch64 build.


CONNECTING THE REMOTE OVER USB
------------------------------
Plug the remote in with a USB cable. It appears as /dev/ttyACM0, or
/dev/ttyUSB0 if it is behind a USB-to-serial adapter.

If Studio says it cannot open the port, your user account is probably not in
the group that owns serial devices. Add yourself to it:

    sudo usermod -aG dialout $USER      Debian, Ubuntu, Mint
    sudo usermod -aG uucp $USER         Arch, Fedora

Then log out and back in, or reboot. The change does not take effect until you
do.

Studio reads the actual owning group from the device and names it in the error
message, so if your distribution uses a different name, follow what Studio
tells you rather than guessing from the two above.


FILE CHOOSER DIALOGS
--------------------
"Set Up a New Remote" needs to open a file picker. Linux has no single built-in
dialog for this, so Studio uses whichever one your desktop provides:

    zenity     GNOME, Cinnamon, XFCE and most GTK desktops
    kdialog    KDE Plasma

One of these is almost always installed already. If neither is, Studio tells
you which to install. Everything that does not involve picking a file works
regardless.


UNINSTALLING
------------
Delete the folder.

Settings and the IR database are stored in these two folders, which you can
also delete if you want every trace gone:

    ~/.local/share/OpenRemoteStudio
    ~/.cache/OpenRemoteStudio


SETTING UP A NEW REMOTE
-----------------------
Remote Config includes Set Up a New Remote. Choose any compatible OpenRemote
firmware .bin and WebConfig .html file. Studio shows the versions it detects
from those files, verifies the ESP32-S3, and installs the firmware.

For SD card setup, put the FAT32 card in your computer, not the remote, then
choose the card in Studio. Studio creates all the folders it needs and installs
the selected WebConfig as www/index.html.

The remote programs itself automatically over USB. It has only a Reset button;
there is no BOOT button to hold down.

After Detect succeeds, Install Sensor Test becomes available. It installs the
bundled Rev 6 hardware self-test firmware. It checks every display bus
pin, the microSD card and the microphone, and prints a pass/fail report to
the USB serial monitor without touching the SD card. When
you have finished testing, use Install to put the normal OpenRemote firmware
back. IRDB Browser sends selected .ir devices to the SD card only while that
card is in the remote.


PLEASE READ - TESTING STATUS
----------------------------
Studio has been started on Debian 13 under WSL, but not on a Linux desktop.
USB flashing and SD card setup in particular are untested on Linux.

ARM (Raspberry Pi and similar) is still not supported. The Python included
here is x86_64 only, and producing an ARM one needs an ARM Linux
machine to build on. Ask if you need it.

If something does not work, please report it rather than assuming you have done
something wrong.
