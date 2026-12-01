# CursorRift

A lightweight Windows cursor halo and full-desktop crosshair with configurable high-frequency updates. Written in C using Win32, with an independent reusable scheduler DLL. No hooks, injection, game-memory access, telemetry, network access or background installation. Optional mouse-only Raw Input receives button presses while the app is in the background; only selected modifier states are sampled. No input history is saved. The optional MSI is per-user and normally requires no administrator privileges.

**Experimental 0.3.1 release.** Windows 10 version 1803 or newer for the high-resolution scheduler; Windows 11 recommended. Build on x86_64 Linux or directly on Windows, run the resulting 32-bit Windows executable on Windows (including 64-bit Windows). This is not a native Linux overlay.

![CursorRift overlay preview: green ring halo and cyan full-desktop crosshair](assets/cursorrift-preview.svg)

*Illustrative preview of the default overlay, not a Windows screenshot or measured performance result.*

## Features

![Illustration of optional click circles, trail, arrows, modifiers and inner crosshair](assets/effects-preview.svg)

- Ring halo: independent RGB and 0–100% transparency; outer diameter 16–512 px; inner diameter 0 to outer minus 2 px. Thickness is half the difference; edit either the inner diameter or thickness (whole or half pixels). Last edit wins.
- Full virtual-desktop crosshair: 1–64 px bars, RGB and independent transparency; safe zone 0–512 px beyond the outer ring edge. Optional inward chevron cutouts (visible from 5 px bar thickness) and a center cross clipped inside the ring opening.
- Left/right click circles: red/blue defaults, independent toggles, color, 8–512 px diameter and linear 1–1000 ms fade. The circles stay at the click location, not at the moving cursor. No mouse hook is used.
- Optional pink cursor trail: RGB, 1–64 px width, 1–1000 ms fade and independent transparency. Fades even when the pointer stops. Retains a bounded recent path, dropping old segments during very large jumps or high drawing load.
- Optional Ctrl, Win, Shift, Alt badges: independent checkboxes, 8–48 px text size, shown only while the selected modifier is held. No keyboard hook or general key capture.
- Four settings pages, native color pickers, Defaults, Apply/save, Hide/show and Exit. Last successfully applied settings are persisted under `HKCU\Software\CursorRift\Settings`.
- Target rates 10, 60, 100, 120, 144, 165, 240, 360 and 500 Hz; high-resolution and legacy scheduling; live callback and movement rates, worst callback gap and skipped deadlines.
- The base ring and bars remain pre-rendered layered windows, positioned together. Dynamic effects are optional and require additional rendering work.

## Build directly on Windows (no WSL)

Install [MSYS2](https://www.msys2.org/) for 64-bit Windows. Open its **UCRT64** terminal, update packages (if asked to close the terminal, reopen it and repeat), then install the native compiler and packaging tools:

```bash
pacman -Syu
pacman -S --needed file mingw-w64-i686-gcc mingw-w64-i686-binutils mingw-w64-ucrt-x86_64-msitools mingw-w64-ucrt-x86_64-python
```

The i686 compiler is intentional for the existing x86 application and VB6 scheduler compatibility. The MSI tooling and Python run natively as x64 Windows programs. MSYS2's MINGW32 environment is deprecated, but the i686 GCC package remains available as of December 2026; it is used only as the compiler, from UCRT64. If packages are retired in the future, a compatible standalone i686 MinGW-w64 toolchain may be supplied via `CC_WIN`, `WINDRES` and `OBJDUMP_WIN` in the UCRT64 shell.

Extract the whole source ZIP to a writable folder. Double-click one of these Command Prompt launchers in Explorer:

| Launcher | Output | Log |
| --- | --- | --- |
| `build-msi-windows.cmd` | MSI, EXE and DLL | `build-logs/windows-msi.log` |
| `build-windows.cmd` | Portable EXE and DLL | `build-logs/windows-portable.log` |

The launcher captures all output (including startup, toolchain checks, compiler diagnostics, tests and MSI packaging) in the indicated log, displays it when the build finishes, and pauses before closing. The latest log for each mode replaces the previous one. It returns the original build exit code. If a build fails, do not use leftover artifacts; share the log after reviewing it for personal paths or other sensitive information.

No PowerShell, execution-policy changes or GitHub Actions required. The default MSYS2 location is `C:\msys64`. If you installed MSYS2 elsewhere, open Command Prompt in the source folder and run, for example:

```bat
set "MSYS2_ROOT=D:\msys64"
build-msi-windows.cmd
```

Alternatively, from an existing UCRT64 terminal, navigate to this folder and run `bash build-local.sh msi` or `bash build-local.sh portable` (see the logging command below). The Windows and Linux MSI builds share the same WiX-compatible XML, version, product GUID calculation and extracted-payload verification. No Visual Studio, WiX installation, Wine or WSL needed.

Package references: [i686 GCC](https://packages.msys2.org/packages/mingw-w64-i686-gcc), [native msitools](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-msitools), [native Python](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-python).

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

This runs the portable tests, cross-compiles the EXE and DLL with version resources and icon, builds a self-contained x86 MSI with `wixl`, extracts and verifies the package payload and checks the MSI database tables. The output is `build/CursorRift-0.3.1-x86.msi`, plus `build/CursorRift.exe`, `build/highrefresh.dll`, `build/SHA256SUMS.txt` and `build/exports.txt`. The MSI includes its cabinet, so it needs no external payload. All builds are local; no CI workflow is included.

For a diagnostic log on Linux or in an existing MSYS2 Bash terminal:

```bash
mkdir -p build-logs
(set -o pipefail; bash build-local.sh msi 2>&1 | tee build-logs/msi.log)
```

Use `portable` instead of `msi` (and `portable.log` instead of `msi.log`) to diagnose just the EXE/DLL build. The diagnostic entry point prints missing tools, compiler version and target, then traces build commands. No dependencies are installed automatically.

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

Choose a settings page and edit values, or use the native color picker next to each RGB field. Press **Apply / save** to update and persist all pages. Defaults fills the controls without applying them. Transparency means 0% opaque, 100% invisible. Ring thickness is derived from the inner and outer diameters: e.g. outer 168, inner 88 gives 40 px thickness. Editing thickness instead computes the inner diameter on Apply. The safe zone is measured beyond the configured outer ring, even if the ring is hidden. The inside crosshair is clipped to the opening so it cannot cover the ring. Arrow cutouts are disabled on bars narrower than 5 px.

Clicks are enabled by default; optional trail and modifiers are off by default. Click positions are sampled when the Raw Input message is handled, not hardware timestamps. A 1 ms fade is accepted, but an effect this short may never be visibly presented at a normal display refresh rate. The click pool contains up to 16 active circles and replaces the oldest if full. Trail rendering is bounded to a 1024 × 1024 pixel surface, 512 samples and a per-update raster work budget; extreme movements or load may truncate older segments. Fades use QPC elapsed time, not frame counts. Hide clears transient effects; Exit stops the worker. No input history or click positions are written to disk. The only persisted application data are settings. Uninstall intentionally preserves settings; reset via Defaults + Apply or delete the settings key manually while the application is closed.

For a scheduler comparison, disable clicks, trail and modifiers, select Legacy SetTimer at 144 Hz, Apply, move the mouse for 20 seconds, and record the rates. Repeat using high-resolution mode and identical appearance. Enable optional features one at a time to assess overhead. Raw Input delivers movement messages as well as button presses; if your high-polling-rate mouse loads the UI thread, disable click circles. The application does not claim synchronized display FPS. Exclusive fullscreen, custom-rendered cursors, mixed DPI and game overlay restrictions may prevent desired behavior. Do not bypass game restrictions. Test on the desktop first.

## Architecture

See [DESIGN.md](DESIGN.md) for scheduler lifecycle, timing and API contracts, and [TESTING.md](TESTING.md) for validation and known limitations. `vb6/HighRefreshBridge.bas` is an optional integration skeleton for other applications; it is not required to use CursorRift.

## License

[The Unlicense](UNLICENSE). Use, modify, distribute or fork at your own risk. No support or warranty is promised. The license applies to the original project code, not Windows, toolchains or other third-party software.
