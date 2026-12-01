# CursorRift design

## Scheduler design

A worker owns a one-shot high-resolution waitable timer. It maintains a fixed QPC epoch and integer-Hz deadline sequence, rounding each deadline up to the next QPC tick. It converts *remaining* ticks to negative relative 100 ns units, rounded up. Late wakes skip obsolete deadlines rather than replaying them. A synchronization timer (auto reset), stop event and WaitForMultipleObjects keep the worker blocked when idle between deadlines. Stop event has priority over timer when both signal.

The worker posts a private WM_APP message to a message-only window created by HS_Start on the calling UI thread. One atomic pending flag covers both queued and executing callbacks. A failed PostMessage resets the flag and reports a worker failure. No APC callbacks or foreign-thread VB6 execution. The UI thread invokes the supplied stdcall callback, clears pending only on return, and handles any drawing itself. No locks held during callback. The DLL does not attempt to alter MSVBVM60, the original timer control or DWM.

Shutdown sets the stop event, waits for the actual thread handle, drains private queued notifications, destroys the window and releases handles. If stop fails/times out, ownership remains with the DLL; retry from the UI thread and do not unload the DLL or destroy callback code. All API calls are single-instance and must be serialized by the same UI thread. Never start/stop, pump messages or unload inside a callback. Do not use VB6 End / IDE Reset with an active scheduler. On older Windows or unsupported high-resolution flag, HS_Start reports failure rather than silently selecting a conventional timer. No timeBeginPeriod or busy-waiting.

## VB6 integration (optional integration in your own application)

See `vb6/HighRefreshBridge.bas`. It uses VB6 Long for 32-bit BOOL/status/error/address parameters, standard-module AddressOf and a zero-argument stdcall callback. The example intentionally does **not** invent the application's original procedure names. Import the module, fill the indicated callback with the existing shared UI update procedure, and keep the original Timer event as a legacy fallback. Move the body of the real refresh event into a shared procedure; both callbacks call that same procedure. Disable the existing refresh timer (set the existing timer control’s `Enabled` property to `False`) before enabling the native scheduler; otherwise the two clocks compete. If start fails, ensure HS_Stop succeeds before restoring the existing timer and its intended settings (100 ms for 10 Hz, about 7 ms for a requested 144 Hz). Report fallback visibly. Use a low-frequency UI health check for HS_Status and RefreshCallbackError, not as a refresh source. To change rate: stop/join, start again at 10 or 144 Hz. On form unload, stop/join before destroying the form or releasing callback code; if it fails, cancel unloading and retry. The VB6 skeleton is not a complete standalone VB6 project and has not been VB6-compiled.

If it uses SetTimer, the documented 10 ms minimum prevents a nominal 144 Hz interval; actual delivery can be slower. A higher-resolution scheduler addresses only scheduling, not rendering/composition or visual display latency.

## References

- https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createwaitabletimerexw
- https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-setwaitabletimer
- https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitformultipleobjects
- https://learn.microsoft.com/en-us/windows/win32/sysinfo/acquiring-high-resolution-time-stamps
- https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-settimer
- https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-timer
- https://learn.microsoft.com/en-us/windows/win32/winmsg/window-features
- https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-updatelayeredwindow

- https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-deferwindowpos

## Overlay effects (0.3.0)

The four full-desktop arm surfaces and the ring/inner-cross surface are generated on relevant appearance or display changes and moved via DeferWindowPos. Chevrons are transparent cutouts in the arm bitmaps. The center cross is composed in the ring surface only inside its antialiased inner edge. Inner diameter plus outer diameter define ring thickness; the edit controls resolve thickness versus inner diameter during validated live updates.

Mouse-only Raw Input (`RIDEV_INPUTSINK`, no `RIDEV_NOLEGACY`) is registered while click circles are enabled. The UI thread discards movement-only packets and handles button-down flags. Click positions and birth times are sampled on message handling; the 16 slots share two pre-rendered source DIBs, one per button. `UpdateLayeredWindow` applies the current opacity without regenerating the circles. The oldest slot is reused when full. No keyboard Raw Input or hooks. Modifier badges are pre-rendered using GDI; only the enabled Ctrl, Win, Shift and Alt states are polled with `GetAsyncKeyState`, and hidden badges remain hidden until held.

The trail stores only recent sampled pointer positions in memory. A bounded reusable DIB (2048 × 2048) holds its newest connected suffix. The renderer clips each capsule to a narrow band along its dominant axis, interpolates age along the segment and retains maximum alpha at overlap; it stops rendering older segments at a fixed work budget. Lifetime is based on QPC, so fading continues while stationary. The worker, all window operations and these data structures follow the original scheduler contract: all application rendering and effect state are on the UI thread. No effects are persisted as history. Settings are DWORD values under `HKCU\Software\CursorRift\Settings`, validated at startup and on each live commit, separate from installer metadata.

API references:
- https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerrawinputdevices
- https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-input
- https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getrawinputdata
- https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getasynckeystate
- https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-updatelayeredwindow

## Live settings and notification area (0.4.0)

The panel receives standard checkbox, combobox, edit and trackbar notifications. Input is read into a temporary validated settings structure. Numeric/color text edits coalesce through a 180 ms timer; focus loss commits or restores the last valid value. A guard suppresses recursive notifications from programmatic control updates. Only scheduler changes or recovery restart the worker; geometry/static appearance changes rebuild the relevant existing surface set; dynamic trail length/fade/width/color changes do not recreate bitmaps. A 350 ms save timer coalesces registry writes, with explicit flush on minimize, close, exit and Windows session shutdown. High load can delay message-based debounce timers. The persisted `rate_hz` is an actual integer frequency; if missing or invalid, the old nine-element `rate` index is mapped using its original order. The old key is retained for downgrade compatibility (newer settings are not necessarily understood by old versions).

The notification icon uses Shell_NotifyIconW (NIM_ADD, NIM_SETVERSION with version 3 callback layout, NIM_DELETE). The UI thread receives tray commands; Exit bypasses close-to-tray handling. TaskbarCreated triggers re-registration, and failure after hiding restores the settings panel. Hidden settings windows do not stop overlays; Hide overlay does. The trail max path slider uses a native trackbar and prunes the cumulative polyline length by interpolating its oldest segment; screen-coordinate rounding is toward the newer point. Fade lifetime and existing sample, surface and work budgets still apply.

References:
- https://learn.microsoft.com/en-us/windows/win32/shell/taskbar
- https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shell_notifyiconw
- https://learn.microsoft.com/en-us/windows/win32/controls/trackbar-controls

## 0.4.1 appearance controls

Scalar numeric fields pair edit controls with trackbars. Synchronization suppresses recursive edit notifications. Slider drags coalesce commits at approximately 40 ms; releases and keyboard changes commit directly. Thickness uses doubled integer pixels to support half-pixel values. Gap settings are interpreted independently for each axis and each arm using the virtual desktop origin and extent. Pixel gap requests are capped at half the remaining distance beyond the ring; percent mode selects 0–50% of that distance. Gap-only updates reposition constant-size strips; no scheduler restart or surface rebuild is needed. Chevron pixels replace bar pixels using independent premultiplied RGBA, including fully transparent cutouts. Modifier badge scale controls font and dimensions.

## 0.4.2 stacking and idle fade

All windows retain their original topmost/noactivate/click-through styles. Normal movement batches preserve Z-order, while a separate UI-thread pass reasserts HWND_TOPMOST without activation at 250 ms intervals, on newly visible effects, and after show/rebuild/Explorer restart. The stack orders trail, base arms/ring, clicks, then badges. This does not change Windows system bands or guarantee exclusive-fullscreen composition.

Static DIBs for arms, ring and badges are now retained until rebuild or exit. Idle opacity is derived from elapsed QPC time since pointer movement (or click while Raw Input is registered). The global alpha multiplies existing per-pixel or transient alpha via UpdateLayeredWindow; it does not replace the saved component settings. Cached static surfaces are uploaded only when alpha changes (or after a failed movement/upload). At zero alpha the windows hide and transient history clears. Scheduler polling continues so motion restores the overlay. No scheduler restart is necessary for idle settings.

Trail hold shifts the age used for both pruning and rasterization, so both agree on expiration. The path cap is 8000 px, with a 2048-square surface, 1024 samples and the previous fixed raster budget. Large paths can still be truncated. Longer hold and bigger bounds may increase composition and CPU cost. Chevron stroke width controls the horizontal/vertical stroke span in pixels along the arm, capped at bar width; Auto preserves the previous 2/3 px span.
