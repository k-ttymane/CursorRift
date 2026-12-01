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
