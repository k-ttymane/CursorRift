# Testing and release status

## Portable checks

Run `bash test.sh` on Linux. These exercise integer QPC deadlines and due-time conversion, long-run phase accuracy, crosshair geometry, and transparency/premultiplied color. GCC warnings are errors and UBSan is enabled. These tests do not exercise Win32.

## Windows build and runtime gates

1. Run `bash build.sh` with an i686 MinGW-w64 cross-compiler. Confirm both files are PE32 x86 and the five HS_ exports are undecorated. Check hashes with `sha256sum -c SHA256SUMS.txt` from `build/`.
2. Start CursorRift on a Windows desktop. Verify each effect, size, transparency, color, click-through behavior and Exit. Check invalid settings are rejected.
3. Compare both scheduling modes at identical appearance and target rates, including 10, 60, 144 and 240 Hz. Record requested frequency, callbacks/s, moves/s, worst gap and skipped count. Move continuously; then test stationary cursor behavior.
4. Repeat mode/rate changes, Hide/Show, start/exit, monitor transitions, resolution changes and suspend/resume. Inspect resource usage over repeated runs. Test mixed-DPI and multiple monitors separately. Try windowed applications only where ordinary overlays are permitted.
5. Check that unsupported high-resolution timer creation is reported, not silently downgraded. Never unload the DLL if its worker could still be running.

The earlier halo-only version was reported to run successfully on Windows by its user. The combined ring and crosshair version retains the same scheduler code. That report does not validate the renamed release, the new multi-window drawing path, or the optional VB6 bridge. This repository has not been Windows-compiled or runtime-tested in the release-preparation environment; Arch and Ubuntu cross-build instructions are provided but not independently executed there. The portable tests are the only automated test evidence presently recorded. No measured presentation rate or game compatibility is claimed.

## MSI release gate (0.2.0 and later)

Run `bash build-msi.sh` on Ubuntu 24.04/WSL or native Arch x86_64. It checks actual installer tables and extracts the payload for byte-for-byte comparison with the newly built binaries and license. This is not Windows Installer runtime validation. The MSI uses the system's standard installer UI, not a custom wizard.

On a clean Windows 10 (1803+) or Windows 11 user profile, test the following before a public binary release:

1. Install as a standard user with CursorRift closed; check the expected per-user path, Start menu shortcut and Installed apps entry.
2. Check Explorer's executable icon, product name, file description, file version and filename. Launch from the shortcut and exercise both scheduling modes and overlay controls.
3. Uninstall with the app closed; verify the three installed files, shortcut and installer registry values are removed. Confirm unrelated user files are untouched.
4. Reinstall and test a later-version major upgrade with the app closed; verify only one product remains, the new version launches and older versions are rejected. Test repair/reinstall separately.
5. Inspect verbose `msiexec` logs if any operation fails.

This release-preparation environment lacks MinGW-w64, wixl and Windows; only portable and source-level checks can be run here. Do not describe the MSI as built or installed until those steps actually succeed.

## Effect and Windows runtime gates

Portable tests add settings ranges, fade monotonicity for 1–1000 ms, ring coverage, safe-zone geometry, arrow visibility, bounded trail capacity/pruning and reference pixel comparisons for the band rasterizer. Linux uses UBSan for the portable tests. Windows-hosted builds are not supported. A passing portable test is not proof that any particular Win32 operation works.

- Ring: try 16/0, 168/88 and 512/510 outer/inner; edit thickness instead and verify the derived inner diameter. Test transparency 0, 33, 100 and independent crosshair alpha. Set the safe zone 0 and 512; ensure bars remain outside the ring. Check 1, 5 and 64 px bars with arrows and interior cross. Verify that no interior cross pixels intrude into the ring.
- Clicks: verify left red/right blue, separate toggles/colors/sizes, 1, 100, 350 and 1000 ms fade, rapid clicks, mouse movement after clicking, input through overlays and behavior when app loses focus. Short fades are not guaranteed to appear on screen.
- Trail: verify default disabled, pink when enabled, independent RGB/opacity/width/fade, stationary fade-out, large jumps, monitor transitions and repeated enabling/disabling. Compare scheduler measurements with trail off/on and test high polling-rate mice. The trail has a fixed work budget; loss of old segments during extremes is intentional.
- Modifiers: test each checkbox independently, both left/right physical modifier keys, combinations, release while stationary, and text sizes 8–48. Only held, enabled modifiers should show; no sticky badges after Hide/live reconfiguration/Exit.
- Settings: Change values, exit and relaunch, confirm values persist; invalid values must be rejected without stopping the existing overlay. Defaults restores defaults immediately. Upgrade/uninstall preserves user settings. Hide clears click and trail history. Test rapid edits/Exit and verify GDI objects/handles do not accumulate.
- Test desktop first. Confirm that the application doesn't intercept mouse buttons, prevent other applications from receiving normal input, or alter game processes. Test windowed/borderless games only if permitted.

Release-preparation result: native Linux portable tests ran successfully. Windows cross-compiler/runtime and Linux MSI generation are not available in the release-preparation container and remain unverified. Prior successful halo demo does not establish new effect performance or Windows compatibility.

## 0.3.2 Linux build diagnostics

Use `bash build-local.sh portable` and `bash build-local.sh msi` on Arch or Ubuntu/WSL. Check live output and `build-logs/portable.log` or `build-logs/msi.log`. A missing tool must fail preflight, retain a nonzero exit status and log the failure. Windows-hosted builds and CI are no longer supported. Windows runtime and MSI install/upgrade/uninstall testing remain required.

## 0.4.0 live settings, tray and 1000 Hz release gates

Portable tests cover all 38 target rates (1,900,000 deadline/index/conversion cases), legacy rate index migration, change classification, 186,050 trail distance cap cases, clipping of horizontal/diagonal and multi-segment paths, and the previous geometry/effect tests. The tests do not execute the Registry, tray icon, Windows notifications or actual scheduler thread.

On Windows before publishing binaries:

1. Upgrade with old settings including 144, 165 or 500 Hz. Confirm the correct rate is retained. Change to 1000 Hz, exit and restart. Confirm all settings and new behavior switches survive. Check a fresh profile defaults to 144 Hz, X-to-tray on, minimize-to-tray off and Auto trail length.
2. Change checkbox, color-picker and combo selections without Apply. Type multiple digits or a hex color, check the debounce and confirm typing/caret are not disrupted. Clear a numeric field, enter an out-of-range value and change focus; the running overlay must not stop and the field must revert. Check inner/outer/thickness changes. Defaults acts immediately. Change appearance repeatedly; scheduler measurements should not reset unless mode/rate changes or recovery is required.
3. Drag the max path slider from Auto to 100 px and 2000 px with trail enabled. Verify shorter recent path, not shorter fade time, and no scheduler reset. Test keyboard arrows, PageUp/Down, stationary fade, loops and quick cross-monitor jumps. Existing sample/bounding/work limits can shorten the path further.
4. Close X with close-to-tray enabled and disabled. Minimize with minimize-to-tray on and off. Reopen using tray icon and tray menu. Hide/show overlay from the tray while settings are hidden. Exit from the tray and panel; verify the process and icon disappear. Restart Explorer with the settings window hidden; verify icon recovery or window restoration. Ensure normal exit flushes pending settings immediately. No autostart should be created.
5. Test the high-resolution presets at 24, 144, 240, 500 and 1000 Hz, both idle and with continuous motion. Compare callbacks and movement rates with effects off/on, monitor CPU and memory/GDI handles, and check UI responsiveness. Legacy scheduling is not expected to reach 1000 Hz. A requested 1 ms interval is not a measured frame rate or a display-sync guarantee.
6. Test unsupported high-resolution timer startup or runtime failure, check visible error and Retry, then select Legacy. Test saving failure if practical. Verify no stale queued settings or timer callback can restart the scheduler during exit. Exit via tray before testing MSI upgrade and uninstall.

Release preparation: Linux portable tests pass. Windows cross-compilation, MSI build, and all new Windows runtime gates remain unverified here.

## 0.4.1 slider, chevron and adaptive gap gates

Portable tests exercise 689,418 independent adaptive gap geometry cases (including negative origins), 357,760 chevron pixel cases, linked gap validation, scale limits and change classification. Previous timing, trail and geometry tests remain.

Windows checks before release:

- Drag every slider, including thickness (0.5 px increments), outer/inner diameters, both click fades and sizes, all transparency fields, modifier scale and trail width/fade/length. Compare typed values, keyboard increments, slider range and restored settings. Verify no scheduler restart for appearance-only changes and no overlapping controls.
- Test 0, 25 and 50% horizontal/vertical gaps independently and linked, including near each edge, off-center, and negative-coordinate multi-monitor layouts. Test fixed pixels at 0 and large values; confirm cap and old preference migration. Gap-only changes should move strips even when the pointer is stationary and not rebuild surfaces.
- Set chevron transparency to 0, 50, 100 with bar transparency at 0, 50, 100; check independent colors, disabled chevrons, 1–4 px cutoff and correct inward orientation.
- Hold each modifier at 8 and 96 px text scale, including near screen edges. Check live changes, restart persistence, Defaults, tray behavior and MSI upgrade.

Portable tests do not exercise Windows messages, sliders, registry migration, GDI or actual installer behavior. No Windows cross-compile or MSI generation was performed in this environment.

## 0.4.2 release gates

Portable tests pass 12,100 idle timing cases, 65,536 alpha-product cases, 66,560 variable chevron stroke cases, hold-time pruning and raster boundary tests, plus all prior timing, geometry and rasterizer tests. These tests do not execute the Windows compositor.

Windows manual tests (outstanding):

- Move the cursor across the taskbar, including auto-hide, secondary displays, Start/menu transitions, switching applications, and Explorer restart. Verify focus and clicks go to the underlying window. Check windowed and borderless games only where overlays are permitted. System UI/exclusive fullscreen may override topmost.
- Set chevrons to 1, 2, 8 and 32 px on several bar widths; verify clipping, colors and opacity; Auto must match earlier default.
- Test trail max path 0/100/2000/8000 px with hold 0/1000/5000 ms and fade 1/350/1000 ms. Verify age starts at creation, stationary expiration, large jumps and limits.
- With ring, bars, badges, trail and click circles enabled, enable idle fade; test delay 0/1500/30000 ms and fade 1/300/10000 ms. Verify all effects fade, wake on movement, preserve local alpha, and do not reappear after manually hiding. Disable idle fade while fully hidden; confirm restoration. Test close-to-tray, scheduler switch, display change, rapid slider edits and application exit during fade. Check GDI/handle counts across rebuilds and high-rate load.
- Confirm settings persist across restart and upgrade. Fresh installs must have idle fade off, hold 0 and automatic chevron width. Build MSI, install, upgrade and uninstall according to installer gates above.

This release was not cross-compiled or run on Windows in the authoring environment.
