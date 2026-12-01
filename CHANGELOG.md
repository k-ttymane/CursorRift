# Changelog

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
