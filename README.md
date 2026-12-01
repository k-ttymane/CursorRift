# CursorRift

A lightweight Windows cursor halo and full-desktop crosshair with configurable high-frequency updates. Written in C using Win32, with an independent reusable scheduler DLL. No hooks, injection, game-memory access, telemetry, network access or background installation. Optional mouse-only Raw Input receives button presses while the app is in the background; only selected modifier states are sampled. No input history is saved. The optional MSI is per-user and normally requires no administrator privileges.

**Experimental 0.4.2 release.** Windows 10 version 1803 or newer for the high-resolution scheduler; Windows 11 recommended. Build on x86_64 Linux (native or WSL2), run the resulting 32-bit Windows executable on Windows (including 64-bit Windows). This is not a native Linux overlay. Windows users only need the finished MSI (or portable EXE and DLL); no compiler, Bash, MSYS2 or WSL is needed to run it.

![CursorRift overlay preview: green ring halo and cyan full-desktop crosshair](assets/cursorrift-preview.svg)

*Illustrative preview of the default overlay, not a Windows screenshot or measured performance result.*

## Features

![Illustration of optional click circles, trail, arrows, modifiers and inner crosshair](assets/effects-preview.svg)

- Ring halo: independent RGB and 0–100% transparency; outer diameter 16–512 px; inner diameter 0 to outer minus 2 px. Thickness is half the difference; edit either the inner diameter or thickness (whole or half pixels). Last edit wins.
- Full virtual-desktop crosshair: 1–64 px bars, RGB and independent transparency; independent horizontal and vertical gaps in pixels or 0–50% of the remaining space to each virtual-desktop edge, with optional linking. Optional inward chevrons with independent RGB, transparency and stroke width (Auto or 1–32 px, capped at bar width; visible from 5 px bar thickness) and a center cross clipped inside the ring opening.
- Left/right click circles: red/blue defaults, independent toggles, color, 8–512 px diameter and linear 1–1000 ms fade. The circles stay at the click location, not at the moving cursor. No mouse hook is used.
- Optional pink cursor trail: RGB, 1–64 px width, 0–5000 ms hold, 1–1000 ms fade, independent transparency and a 0–8000 px maximum path length slider (0 = Auto). Fades even when the pointer stops. Retains a bounded recent path, dropping old segments during very large jumps or high drawing load.
- Optional Ctrl, Win, Shift, Alt badges: independent checkboxes, 8–96 px scalable badges, shown only while the selected modifier is held. No keyboard hook or general key capture.
- Five settings pages, sliders paired with every scalar numeric edit, native color pickers, live settings, automatic persistence, Defaults, Hide/show and Exit. The tray icon provides Open settings, Hide/Show overlay and Exit. Close-to-tray defaults to on; minimize-to-tray is optional (off by default).
- 38 integer-Hz presets from 10 to 1000 Hz; 144 Hz default. High-resolution and legacy scheduling; live callback and movement rates, worst callback gap and skipped deadlines. See the full preset list below.
- Topmost overlay stack reasserted periodically and when effects appear, without stealing focus; geometry includes the taskbar area.
- Optional whole-overlay idle fade: delay 0–30000 ms, fade duration 1–10000 ms. Off by default. Mouse movement restores visibility.
- The base ring and bars remain pre-rendered layered windows, positioned together. Cached static surfaces permit global alpha changes without rasterizing the bars again. Dynamic effects are optional and require additional rendering work.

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
bash build-local.sh msi
```

This runs the portable tests, cross-compiles the EXE and DLL with version resources and icon, builds a self-contained x86 MSI with `wixl`, extracts and verifies the package payload and checks the MSI database tables. The output is `build/CursorRift-0.4.2-x86.msi`, plus `build/CursorRift.exe`, `build/highrefresh.dll`, `build/SHA256SUMS.txt` and `build/exports.txt`. The MSI includes its cabinet, so it needs no external payload. All builds are local; no CI workflow is included.

The diagnostic entry point streams output to your terminal and automatically saves it to `build-logs/msi.log`, including toolchain preflight, test results, traced commands and final exit status. For a portable build use `bash build-local.sh portable` (log: `build-logs/portable.log`). The latest log for each mode replaces the previous one. No dependencies are installed automatically. On failure, do not use leftover artifacts; inspect the log and redact private paths before sharing it.

The build scripts compile with warnings treated as errors. Override `CC` for the host compiler, or `CC_WIN`, `WINDRES` and `OBJDUMP_WIN` for a compatible i686 cross-toolchain. Package version comes from `VERSION`. The package code changes per build, so byte-identical repeat MSI builds are not promised. See [installer documentation](installer/README.md) for versioning, MSI logs, upgrades and release gates.

### Install on Windows

Exit any running CursorRift using the Exit button or tray menu (closing the settings window may only hide it). Copy **only the MSI** to the Windows machine and double-click it. Use the standard Windows Installer prompts; launch **CursorRift** from the Start menu after installation. The installer is per-user, with a fixed default destination `%LOCALAPPDATA%\Programs\CursorRift`. It installs the executable, the scheduler DLL and the Unlicense text together. It does not create an autostart entry, service or scheduled task. Remove it through Settings > Apps > Installed apps > CursorRift > Uninstall. The package is unsigned; Windows may show a publisher warning. Verify the SHA-256 checksum before installing.

On WSL, open the build directory in Windows Explorer:

```sh
explorer.exe "$(wslpath -w "$PWD/build")"
```

On Arch, transfer the MSI to your Windows machine. Arch is a build host, not a native runtime.

### Portable build (no installer)

```sh
bash build-local.sh portable
```

Copy `build/CursorRift.exe` and `build/highrefresh.dll` into the same Windows directory and launch the EXE. No installer is needed for this mode. Avoid mixing portable files into the MSI-managed directory, and never replace another application's DLLs.

## Usage

Choose a settings page and edit values, or use the native color picker next to each RGB field. **No Apply or Save button is needed.** Checkboxes, color-picker selections, refresh-rate selections and slider releases commit immediately; dragging sliders coalesces updates at about 40 ms. Typed values commit after about 180 ms of inactivity or on focus loss. Invalid/incomplete entries leave the last valid settings active, show a status message and revert on focus loss. Defaults immediately restores and saves the defaults. Preferences are written automatically to `HKCU\Software\CursorRift\Settings` after a short (350 ms) save debounce and flushed on normal minimize, close-to-tray and Exit. Closing a process forcibly before the write can lose a recent edit. Older rate indices migrate to actual Hz values. Existing fixed safe-zone settings migrate into linked pixel-gap mode; other existing settings are retained. If a scheduler fails, its error is shown instead of silently switching to another scheduler; valid preferences are still saved. Retry is available for runtime errors, not required for ordinary edits.

In the **Behavior** page choose whether X closes to the tray and whether the minimize button hides to the tray instead of the taskbar. The notification icon is present even when both options are off. Double-click the icon or use its Open settings menu item to restore the panel; right-click for Hide/Show overlay and Exit. Exit always stops the scheduler and closes the app. If adding the icon fails, CursorRift will not hide itself in an inaccessible tray. Explorer restarts trigger icon recreation. No autostart is configured. The icon may be in Windows' notification-area overflow menu.

**Idle fade:** In Behavior, enable Fade entire overlay while idle, then choose the delay and fade duration. All effects share an opacity multiplier, preserving their individual settings. Moving the mouse (or clicking while click input is enabled) wakes the overlay. Fully faded overlays hide their windows and discard remaining transient click/trail samples; subsequent movement starts a fresh trail. The normal scheduler keeps polling so motion wakes the overlay. Disable idle fade for continuous visibility. Settings changes that rebuild the overlay also reset idle timing.

**Stacking:** The overlay covers the virtual desktop, not just the work area, and reasserts topmost positioning every 250 ms while visible and when effects appear. It stays click-through and does not take focus. This is best effort against other topmost desktop windows, including the taskbar; Windows shell/system bands can override it. Borderless or windowed games are the intended use. True exclusive fullscreen, protected surfaces and the secure desktop cannot be guaranteed by an ordinary topmost window. No injection or bypass is implemented.

Transparency means 0% opaque, 100% invisible. Ring thickness is derived from the inner and outer diameters: e.g. outer 168, inner 88 gives 40 px thickness. Editing thickness instead computes the inner diameter automatically. Dragging the outer diameter slider automatically reduces the inner diameter if needed; when typing, reduce the inner diameter first. All scalar numeric edits have paired sliders, including ring thickness (half-pixel steps) and max path length. RGB fields retain their hex editor and native color picker; the frequency uses its existing preset dropdown.

**Crosshair gaps:** Choose percentage mode for a 0–50% slider on each axis, or pixel mode for fixed distances. Each arm measures the space beyond the outer ring to its corresponding edge of the full virtual desktop, even if the ring is hidden. Percentage mode applies the selected fraction to that remaining space; pixel mode caps the requested extra gap at half that space. Consequently the left and right arms may have different physical gaps when the cursor is off-center. Linking copies the edited axis to the other; enabling Link copies horizontal to vertical. Switching units reinterprets the numbers (clamping to 50 when entering percentage mode), rather than attempting to preserve the current physical distance. Fresh profiles default to linked 2% gaps; existing profiles retain their fixed-pixel setting, subject to the edge cap. The inside crosshair is clipped to the opening so it cannot cover the ring. Chevron pixels replace the corresponding bar pixels with their own RGB and opacity: 100% transparency retains the old cutout look; 0% makes them opaque even with translucent bars. Chevrons are disabled on bars narrower than 5 px. Modifier badge scaling changes both text and badge dimensions.

Clicks are enabled by default; optional trail and modifiers are off by default. Click positions are sampled when the Raw Input message is handled, not hardware timestamps. A 1 ms fade is accepted, but an effect this short may never be visibly presented at a normal display refresh rate. The click pool contains up to 16 active circles and replaces the oldest if full. The max path slider caps the cumulative length of the sampled trail polyline, not the distance in a straight line; 0 removes the additional cap. Hold and fade durations remain independent: each sample stays at its selected opacity for the hold time, then fades. Actual visible length can be shorter. Trail rendering is bounded to a 2048 × 2048 pixel surface, 1024 samples and a per-update raster work budget; extreme movements or load may truncate older segments. Fades use QPC elapsed time, not frame counts. Hide clears transient effects; Exit stops the worker. No input history or click positions are written to disk. The only persisted application data are settings. Uninstall intentionally preserves settings; reset via Defaults or delete the settings key manually while the application is closed.

For a scheduler comparison, disable clicks, trail and modifiers, select Legacy SetTimer at 144 Hz, move the mouse for 20 seconds, and record the rates. Repeat using high-resolution mode and identical appearance. Enable optional features one at a time to assess overhead. Raw Input delivers movement messages as well as button presses; if your high-polling-rate mouse loads the UI thread, disable click circles. The application does not claim synchronized display FPS. Exclusive fullscreen, custom-rendered cursors, mixed DPI and game overlay restrictions may prevent desired behavior. Do not bypass game restrictions. Test on the desktop first.

## Refresh presets

10 (low-refresh test), 24, 25, 30, 48, 50, 60, 70, 72, 75, 85, 90, 100, 120, 144, 160, 165, 170, 175, 180, 200, 240, 250, 280, 300, 320, 360, 380, 390, 400, 480, 500, 540, 600, 720, 750, 800 and 1000 Hz. These are requested integer scheduling rates, not display modes or guarantees of physical presentation. Use the high-resolution scheduler above 100 Hz. At 1000 Hz the interval is 1 ms; actual delivery may be lower due to UI processing, mouse input and rendering. Optional effects can cost CPU/GPU time, so benchmark with effects disabled first. Fractional video rates such as 23.976 Hz are not offered. Changing appearance alone does not restart the timing epoch; changing mode/rate does. Static bitmap changes may clear transient effects, while the trail distance slider does not rebuild the overlay.

## Architecture

See [DESIGN.md](DESIGN.md) for scheduler lifecycle, timing and API contracts, and [TESTING.md](TESTING.md) for validation and known limitations. `vb6/HighRefreshBridge.bas` is an optional integration skeleton for other applications; it is not required to use CursorRift.

## License

[The Unlicense](UNLICENSE). Use, modify, distribute or fork at your own risk. No support or warranty is promised. The license applies to the original project code, not Windows, toolchains or other third-party software.
