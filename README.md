# CursorRift

A lightweight Windows cursor halo and full-desktop crosshair with configurable high-frequency updates. Written in C using Win32, with an independent reusable scheduler DLL. No hooks, injection, game-memory access, telemetry, network access or background installation. The optional MSI is per-user and normally requires no administrator privileges.

**Experimental 0.2.0 release.** Windows 10 version 1803 or newer for the high-resolution scheduler; Windows 11 recommended. Build on x86_64 Linux, run the resulting 32-bit Windows executable on Windows (including 64-bit Windows). This is not a native Linux overlay.

![CursorRift overlay preview: green ring halo and cyan full-desktop crosshair](assets/cursorrift-preview.svg)

*Illustrative preview of the default overlay, not a Windows screenshot or measured performance result.*

## Features

- Ring halo: adjustable diameter (16–512 px), thickness, RGB color and transparency.
- Full virtual-desktop crosshair: adjustable gap radius (0–512 px), line width (1–64 px), RGB color and transparency.
- Independent effect toggles; hide/show and exit controls.
- Target update rates: 10, 60, 100, 120, 144, 165, 240, 360 and 500 Hz.
- High-resolution waitable timer and legacy SetTimer modes using the same drawing path.
- Live callback rate, successful cursor-position update rate, worst callback gap and skipped deadlines.
- Four thin layered crosshair windows and one halo window, with batched positioning and no per-tick bitmap generation.

## Build from Linux

Both configurations use the `i686-w64-mingw32-gcc` cross-compiler. The 32-bit target is intentional: it also allows the independent scheduler to be used from classic 32-bit Visual Basic. A 64-bit Linux build host does not change the Windows target architecture.

### Ubuntu 24.04 (including WSL2)

```sh
sudo apt update
sudo apt install -y build-essential gcc-mingw-w64-i686 binutils file git unzip python3 wixl msitools
```

### Arch Linux (x86_64, native)

```sh
sudo pacman -Syu --needed base-devel mingw-w64-gcc binutils file git unzip python msitools
```

The MinGW compiler and `msitools` (including `wixl`) are available from the official Extra repository. Ubuntu provides `wixl` separately from `msitools` in Universe. No AUR helper, Wine or Windows SDK is required to cross-compile. The native GCC toolchain supplies the portable test compiler and UBSan runtime.

### Build the Windows MSI (either distro)

From the project directory:

```sh
bash build-msi.sh
```

This runs the portable tests, cross-compiles the EXE and DLL with version resources and icon, builds a self-contained x86 MSI with `wixl`, extracts and verifies the package payload and checks the MSI database tables. The output is `build/CursorRift-0.2.0-x86.msi`, plus `build/CursorRift.exe`, `build/highrefresh.dll`, `build/SHA256SUMS.txt` and `build/exports.txt`. The MSI includes its cabinet, so it needs no external payload. The GitHub Actions **Windows MSI** workflow runs the same script on Ubuntu 24.04 when pushed to `main`, or manually via Actions; download the resulting artifact. It does not publish a GitHub Release.

The build scripts compile with warnings treated as errors. Override `CC` for the host compiler, or `CC_WIN`, `WINDRES` and `OBJDUMP_WIN` for a compatible i686 cross-toolchain. Package version comes from `VERSION`. The package code changes per build, so byte-identical repeat MSI builds are not promised. See [installer documentation](installer/README.md) for versioning, MSI logs, upgrades and release gates.

### Install on Windows

Close any running CursorRift first. Copy **only the MSI** to the Windows machine and double-click it. Use the standard Windows Installer prompts; launch **CursorRift** from the Start menu after installation. The installer is per-user, with a fixed default destination `%LOCALAPPDATA%\Programs\CursorRift`. It installs the executable, the scheduler DLL and the Unlicense text together. It does not create an autostart entry, service or scheduled task. Remove it through Settings > Apps > Installed apps > CursorRift > Uninstall. The package is unsigned; Windows may show a publisher warning. Verify the SHA-256 checksum before installing.

On WSL, open the build directory in Windows Explorer:

```sh
explorer.exe "$(wslpath -w "$PWD/build")"
```

On Arch, transfer the MSI to your Windows machine. Arch is a build host, not a native runtime.

### Portable build (no installer)

```sh
bash test.sh
bash build.sh
```

Copy `build/CursorRift.exe` and `build/highrefresh.dll` into the same Windows directory and launch the EXE. No installer is needed for this mode. Avoid mixing portable files into the MSI-managed directory, and never replace another application's DLLs.

## Usage

The default is the green ring and cyan crosshair, with a 144 Hz requested update rate. Edit the settings and press **Apply / reset**. Transparency is 0% for opaque and 100% for invisible. Colors are six hexadecimal RGB digits without a `#` prefix. Gap is measured from cursor center to each arm. Hide overlay leaves the scheduler running for measurements; Exit stops it.

For a scheduler comparison, select Legacy SetTimer at 144 Hz, Apply, move the mouse for 20 seconds, and record the rates. Repeat with the high-resolution option and identical appearance. Test the ring alone, crosshair alone and both. Rates are cumulative since Apply. The status display uses a separate slow timer.

**Callback rate and successful window reposition rate are not display FPS.** No guarantee of exact display-synchronized presentation is made. The overlay follows the OS cursor; exclusive fullscreen, custom-rendered cursors, mixed DPI and application overlay restrictions may prevent desired behavior. Do not bypass game restrictions. Test the desktop first.

Current limitations: no saved settings, global hotkeys, arrow patterns or click indicators. Mixed-DPI/multi-monitor behavior and the new combined overlay need runtime testing.

## Architecture

See [DESIGN.md](DESIGN.md) for scheduler lifecycle, timing and API contracts, and [TESTING.md](TESTING.md) for validation and known limitations. `vb6/HighRefreshBridge.bas` is an optional integration skeleton for other applications; it is not required to use CursorRift.

## License

[The Unlicense](UNLICENSE). Use, modify, distribute or fork at your own risk. No support or warranty is promised. The license applies to the original project code, not Windows, toolchains or other third-party software.
