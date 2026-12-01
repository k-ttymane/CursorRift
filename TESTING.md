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

## MSI release gate (0.2.0)

Run `bash build-msi.sh` on Ubuntu 24.04/WSL or native Arch x86_64. It checks actual installer tables and extracts the payload for byte-for-byte comparison with the newly built binaries and license. This is not Windows Installer runtime validation. The MSI uses the system's standard installer UI, not a custom wizard.

On a clean Windows 10 (1803+) or Windows 11 user profile, test the following before a public binary release:

1. Install as a standard user with CursorRift closed; check the expected per-user path, Start menu shortcut and Installed apps entry.
2. Check Explorer's executable icon, product name, file description, file version and filename. Launch from the shortcut and exercise both scheduling modes and overlay controls.
3. Uninstall with the app closed; verify the three installed files, shortcut and installer registry values are removed. Confirm unrelated user files are untouched.
4. Reinstall and test a later-version major upgrade with the app closed; verify only one product remains, the new version launches and older versions are rejected. Test repair/reinstall separately.
5. Inspect verbose `msiexec` logs if any operation fails.

This release-preparation environment lacks MinGW-w64, wixl and Windows; only portable and source-level checks can be run here. Do not describe the MSI as built or installed until those steps actually succeed.
