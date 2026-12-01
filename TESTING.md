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
