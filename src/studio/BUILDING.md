# Building OpenRemote Studio

Studio is one Python program, the same on every system:

    app/                       the program, its interface and what it bundles
    app/vendor/                Python libraries used on every system
    app/factory/               firmware images and SD card template it installs
    vendor-macos/              extra libraries for the native macOS window
    packaging/<system>/        what each system's package needs besides the app
    build-studio-windows.ps1   makes the Windows package

The version is `APP_VERSION` in `app/openremote_studio.py`. Built applications
go to `releases/studio/<version>/`, which is not in Git.

To run it from source: `python src/studio/app/openremote_studio.py`

## Firmware images

`app/factory/manifest.json` names three `.bin` images: the factory firmware,
the sensor test and the dock bootstrap. They are not in Git, so copy them into
`app/factory/` (from a released Studio of the same version) before making a
package to publish. The sensor test is built from [`src/sensor-test/`](../sensor-test/);
after replacing it, update its name, size and SHA-256 in the manifest, or
Studio refuses the image.

## Windows

From the repository root:

```powershell
.\src\studio\build-studio-windows.ps1
```

Nothing is compiled. The `.exe` is a fixed launcher, the same file in every
version, that starts the bundled Python 3.12 on the app. Both are kept in
`releases/studio/windows-base/`, the only part of `releases/` that is in Git,
because the launcher's source is not in this repository.

## macOS

See [`packaging/macos/BUILDING.txt`](packaging/macos/BUILDING.txt).

## Linux

There is no script. The AppImage is an existing one unpacked, given the new
`app/`, and packed again with `mksquashfs`. Two traps:

- The first `hsqs` in the file is a false match inside the AppImage runtime.
  Find where the image starts from the ELF header instead.
- Use `app/vendor/` only. `vendor-macos/` does not belong in it.
