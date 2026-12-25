# Building OpenRemote Studio for Linux

The package has to be built on Linux; WSL works too, in a clone of its own,
because Windows and Linux cannot share one `.venv`. You need Python 3.12 or newer. Debian and Ubuntu also
need these packages (`libpython3.13` is for Python 3.13; match your version):

```bash
sudo apt install python3-venv binutils libpython3.13
```

Then, from the repository root:

```bash
./src/studio/build-linux.sh
```

The first run creates `.venv` in `src/studio`, a virtual environment, and
downloads Studio's libraries into it. It is not in Git; if it ever breaks,
delete it and run the script again.

The result, a folder and a `.tar.gz` of it, goes to `releases/studio/<version>/`,
which is not in Git either. `README-Linux.txt` is the text users get with it.

A package only runs on systems whose glibc is at least as new as the one it was
built with. Build the version you publish on the oldest distribution you want to
support.

For the firmware images in `app/factory/`, see
[BUILD-Windows.md](BUILD-Windows.md#firmware-images).
