# CursorRift

A lightweight Windows cursor halo and full-desktop crosshair with configurable high-frequency updates. Written in C using Win32, with an independent reusable scheduler DLL. No hooks, injection, game-memory access, elevation, telemetry, network access or background installation.

**Experimental 0.1.0 source release.** Windows 10 version 1803 or newer for the high-resolution scheduler; Windows 11 recommended. Build on x86_64 Linux, run the resulting 32-bit Windows executable on Windows (including 64-bit Windows). This is not a native Linux overlay.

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
sudo apt install -y build-essential gcc-mingw-w64-i686 binutils file git unzip
```

### Arch Linux (x86_64, native)

```sh
sudo pacman -Syu --needed base-devel mingw-w64-gcc binutils file git unzip
```

The MinGW compiler is available from the official Extra repository. No AUR helper, Wine or Windows SDK is required to cross-compile. The native GCC toolchain supplies the portable test compiler and UBSan runtime.

### Build and test (either distro)

From the extracted project directory or a clone:

```sh
i686-w64-mingw32-gcc --version
bash test.sh
bash build.sh
```

Outputs in `build/`:

- `CursorRift.exe` — Win32 overlay executable
- `highrefresh.dll` — paired native scheduler library
- `SHA256SUMS.txt` — hashes of both Windows binaries
- `exports.txt` — DLL export inspection

The scripts compile with warnings treated as errors. The portable tests use the host compiler; the Windows build uses MinGW-w64. Override `CC` for the host tests or `CC_WIN` for the cross-compiler if needed. The default Windows target is x86. Keep the DLL and executable together; the application loads the DLL from its own directory. No installer is required.

### Run on Windows

Copy the two Windows binaries into a folder of your choosing and double-click `CursorRift.exe`. Do not replace files belonging to another application. On WSL, you can copy them into your Windows local application data directory with:

```sh
WIN_APPDATA=$(wslpath "$(powershell.exe -NoProfile -Command '$env:LOCALAPPDATA' | tr -d '\r')")
DEST="$WIN_APPDATA/CursorRift"
mkdir -p "$DEST"
cp build/CursorRift.exe build/highrefresh.dll "$DEST/"
explorer.exe "$(wslpath -w "$DEST")"
```

On native Arch, transfer the two files to your Windows machine by any normal file-copy method. The built executable is not a Linux binary.

## Usage

The default is the green ring and cyan crosshair, with a 144 Hz requested update rate. Edit the settings and press **Apply / reset**. Transparency is 0% for opaque and 100% for invisible. Colors are six hexadecimal RGB digits without a `#` prefix. Gap is measured from cursor center to each arm. Hide overlay leaves the scheduler running for measurements; Exit stops it.

For a scheduler comparison, select Legacy SetTimer at 144 Hz, Apply, move the mouse for 20 seconds, and record the rates. Repeat with the high-resolution option and identical appearance. Test the ring alone, crosshair alone and both. Rates are cumulative since Apply. The status display uses a separate slow timer.

**Callback rate and successful window reposition rate are not display FPS.** No guarantee of exact display-synchronized presentation is made. The overlay follows the OS cursor; exclusive fullscreen, custom-rendered cursors, mixed DPI and application overlay restrictions may prevent desired behavior. Do not bypass game restrictions. Test the desktop first.

Current limitations: no saved settings, global hotkeys, arrow patterns or click indicators. Mixed-DPI/multi-monitor behavior and the new combined overlay need runtime testing.

## Architecture

See [DESIGN.md](DESIGN.md) for scheduler lifecycle, timing and API contracts, and [TESTING.md](TESTING.md) for validation and known limitations. `vb6/HighRefreshBridge.bas` is an optional integration skeleton for other applications; it is not required to use CursorRift.

## License

[The Unlicense](UNLICENSE). Use, modify, distribute or fork at your own risk. No support or warranty is promised. The license applies to the original project code, not Windows, toolchains or other third-party software.
