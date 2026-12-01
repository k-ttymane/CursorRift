# Changelog

## 0.4.2

- Reassert topmost overlay stacking without activation, including after Explorer restarts.
- Add chevron stroke width (0 = Auto, 1–32 px) with existing appearance retained by default.
- Extend trail distance cap to 8000 px; add 0–5000 ms pre-fade hold and expand bounded trail storage.
- Add optional whole-overlay idle fading with separate delay and duration; mouse movement wakes it.
- Preserve existing settings, Linux-only build process, and scheduler implementation.

## 0.4.1

- Pair all scalar numeric edits with live sliders, including half-pixel thickness and trail length. Keep color pickers and refresh presets.
- Independent horizontal and vertical gap settings, optional linking, pixel or adaptive 0–50% mode. Migrate older fixed gaps. Move pre-rendered arms without restarting the scheduler or rebuilding bitmaps for gap-only changes.
- Independent chevron RGB and transparency, preserving transparent cutout defaults. Modifier badge scale extended to 8–96 px.
- Expanded geometry and rendering tests. Linux-only build and MSI retained; no CI. Windows runtime testing pending.

## 0.4.0

- Live settings with debounced text input, automatic registry persistence and immediate Defaults; invalid text leaves the previous overlay active.
- Notification-area icon with open, hide/show and exit menu, separate close-to-tray and minimize-to-tray options, and Explorer restart recovery.
- 38 integer refresh presets through 1000 Hz, preserving 10 Hz test mode; migrate previous saved combo indices to actual Hz.
- Trail maximum cumulative path length slider (Auto or 1–2000 px), independent of fade and existing bounded renderer.
- Keep scheduler running during appearance-only changes; report failure and offer Retry rather than silent fallback.
- Retain Linux-only build and MSI pipeline; add portable migration, rate and trail tests. Windows compilation/runtime remains a release gate.

## 0.3.2

- Remove Windows-hosted compilation, MSYS2 setup and CMD launchers. Build on Arch or Ubuntu/WSL only; Windows runtime and MSI targets retained.
- Automatically stream and save Linux build diagnostics, with exit status preservation.
- No changes to overlay or scheduler code. No hosted CI.

## 0.3.1

- Replace PowerShell wrappers with double-clickable CMD launchers; capture complete output and preserve the build exit status, with a pause on both success and failure.
- Add shared diagnostic preflight and traced build commands; keep Windows native packaging tools ahead of the x86 compiler directory on PATH.
- Remove hosted CI configuration; build locally on Windows, Ubuntu or Arch.
- No changes to overlay or scheduler implementation. The original Windows build error remains unknown until a log is collected.

## 0.3.0

- Independently translucent ring and crosshair; inner/outer diameter and derived thickness; safe zone and optional inner cross and inward arrow cutouts.
- Independent left/right Raw Input click circles with elapsed-time fade, RGB and size.
- Optional time-fading pink trail and selected held modifier badges.
- Four settings pages, native color picker, persisted settings and Defaults.
- Native Windows/MSYS2 build and MSI scripts, plus native Windows CI job. Ubuntu and Arch continue to use the same package pipeline.
- Scheduler and MSI component identities retained. Added portable effect math and raster tests; new Windows build and runtime checks remain pending.

## 0.2.0

- Per-user Windows MSI installer with embedded payload, Start menu shortcut and uninstall registration.
- CursorRift icon and Windows version metadata for the executable and scheduler DLL.
- Linux MSI build and extracted-payload verification scripts, plus GitHub Actions artifact build.
- Retained README overlay preview, original overlay logic, scheduler API and Unlicense.
- Windows installer build and installation verification remain release gates.

## 0.1.0

- First named public-source release of CursorRift, based on the existing v2 overlay.
- Configurable ring and full virtual-desktop crosshair.
- Legacy and high-resolution scheduling, reusable x86 DLL and portable tests.
- Ubuntu 24.04/WSL2 and native x86_64 Arch Linux build instructions.
- Unlicense, architecture and testing documentation.
- Scheduler logic unchanged from the earlier prototype; application branding and output filename updated.
