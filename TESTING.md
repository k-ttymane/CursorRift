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

## 0.3.0 effect and Windows build gates

Portable tests add settings ranges, fade monotonicity for 1–1000 ms, ring coverage, safe-zone geometry, arrow visibility, bounded trail capacity/pruning and reference pixel comparisons for the band rasterizer. On Windows the same portable C tests are built and run natively without UBSan; Linux uses UBSan. A passing portable test is not proof that any particular Win32 operation works.

- Build the Windows-native installer with MSYS2 using `build-msi-windows.cmd`, and also build on Linux. Compare MSI ProductCode, version, UpgradeCode, payload filenames and checksums via the included verification script; binary hashes need not match across different compiler versions or MSI package GUIDs.
- Ring: try 16/0, 168/88 and 512/510 outer/inner; edit thickness instead and verify the derived inner diameter. Test transparency 0, 33, 100 and independent crosshair alpha. Set the safe zone 0 and 512; ensure bars remain outside the ring. Check 1, 5 and 64 px bars with arrows and interior cross. Verify that no interior cross pixels intrude into the ring.
- Clicks: verify left red/right blue, separate toggles/colors/sizes, 1, 100, 350 and 1000 ms fade, rapid clicks, mouse movement after clicking, input through overlays and behavior when app loses focus. Short fades are not guaranteed to appear on screen.
- Trail: verify default disabled, pink when enabled, independent RGB/opacity/width/fade, stationary fade-out, large jumps, monitor transitions and repeated enabling/disabling. Compare scheduler measurements with trail off/on and test high polling-rate mice. The trail has a fixed work budget; loss of old segments during extremes is intentional.
- Modifiers: test each checkbox independently, both left/right physical modifier keys, combinations, release while stationary, and text sizes 8–48. Only held, enabled modifiers should show; no sticky badges after Hide/Apply/Exit.
- Settings: Apply, exit and relaunch, confirm values persist; invalid values must be rejected without stopping the existing overlay. Defaults then Apply restores defaults. Upgrade/uninstall preserves user settings. Hide clears click and trail history. Test rapid Apply/Exit and verify GDI objects/handles do not accumulate.
- Test desktop first. Confirm that the application doesn't intercept mouse buttons, prevent other applications from receiving normal input, or alter game processes. Test windowed/borderless games only if permitted.

Release-preparation result: native Linux portable tests ran successfully. Windows compiler/runtime, native Windows CMD launcher, Linux MSI generation and native Windows MSI generation are not available in the release-preparation container and remain unverified. Prior successful halo demo does not establish new effect performance or Windows compatibility.

## 0.3.1 build diagnostics

On Windows, double-click both CMD launchers, including from a path containing spaces. Verify that successful and failed builds both display the saved log and wait for a keypress. Try a missing MSYS2 root, missing compiler, missing MSI tool and deliberate compile error; verify nonzero exit codes and diagnostic output. Verify a successful build produces a new artifact of the expected version, not a stale previous build.

On Linux, run `bash build-local.sh portable` and `bash build-local.sh msi` with the matching toolchains. A deliberately missing tool must fail preflight before compilation. The release-preparation environment can validate shell scripts and portable tests but cannot execute CMD or compile Windows binaries.
