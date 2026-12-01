#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#define HS_BUILD
#include "highrefresh.h"
#include "deadline.h"
#include <stdint.h>
#include <string.h>
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
#define HS_TICK (WM_APP + 1)
static const WCHAR cls[] = L"HighRefreshScheduler.Reference.1.7D47CBCD";
static HINSTANCE module;
static DWORD owner; /* API contract: all calls serialized on one UI thread */
static LONG api_error;
static ULONG serial;
static LONG last_skipped;
static struct {
    HWND window;
    HANDLE timer, stop, thread, ready;
    HS_CALLBACK callback;
    uint64_t freq;
    uint32_t hz;
    ULONG generation;
    BOOL in_callback, stopping;
    volatile LONG pending, worker_error, skipped, started;
} s;

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID reserved) {
    (void)reserved;
    if (why == DLL_PROCESS_ATTACH) module = h;
    /* No worker management, waits or UI calls under the loader lock. */
    return TRUE;
}
static LONG fail(DWORD e) { api_error = (LONG)(e ? e : ERROR_GEN_FAILURE); return 0; }
static BOOL on_owner(void) { return !owner || owner == GetCurrentThreadId(); }
static LONG load(volatile LONG *p) { return InterlockedCompareExchange(p, 0, 0); }
static void worker_fail(DWORD e) {
    InterlockedExchange(&s.worker_error, (LONG)(e ? e : ERROR_GEN_FAILURE));
    SetEvent(s.ready);
}
static BOOL sample(uint64_t *out) {
    LARGE_INTEGER q;
    if (!QueryPerformanceCounter(&q) || q.QuadPart < 0) return FALSE;
    *out = (uint64_t)q.QuadPart;
    return TRUE;
}
static LRESULT CALLBACK window_proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == HS_TICK && w == s.window) {
        if (a == (WPARAM)s.generation && !s.stopping && !s.in_callback &&
            !load(&s.worker_error) && load(&s.pending) && s.callback) {
            s.in_callback = TRUE;
            s.callback(); /* Same thread that called HS_Start. */
            s.in_callback = FALSE;
            InterlockedExchange(&s.pending, 0);
        }
        return 0;
    }
    return DefWindowProcW(w, m, a, b);
}
static DWORD WINAPI worker(LPVOID unused) {
    uint64_t epoch, now, n = 1, target;
    HANDLE waits[2] = {s.stop, s.timer};
    (void)unused;
    if (!sample(&epoch)) { worker_fail(ERROR_GEN_FAILURE); return 1; }
    for (;;) {
        LARGE_INTEGER due;
        DWORD result;
        uint64_t elapsed, next;
        result = WaitForSingleObject(s.stop, 0);
        if (result == WAIT_OBJECT_0) break;
        if (result != WAIT_TIMEOUT) { worker_fail(GetLastError()); return 1; }
        if (!sample(&now) || now < epoch || !hs_deadline(n, s.freq, s.hz, &target)) {
            worker_fail(ERROR_ARITHMETIC_OVERFLOW); return 1;
        }
        elapsed = now - epoch;
        if (elapsed < target) {
            due.QuadPart = hs_due(target - elapsed, s.freq);
            if (!SetWaitableTimer(s.timer, &due, 0, NULL, NULL, FALSE)) {
                worker_fail(GetLastError()); return 1;
            }
            if (!load(&s.started)) {
                InterlockedExchange(&s.started, 1);
                SetEvent(s.ready);
            }
            result = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
            if (result == WAIT_OBJECT_0) break;
            if (result != WAIT_OBJECT_0 + 1) { worker_fail(GetLastError()); return 1; }
            /* Re-sample; an early signal must not produce a premature tick. */
            continue;
        }
        next = hs_next(elapsed, s.freq, s.hz);
        /* n is due. Count all additional elapsed deadlines as skipped. */
        if (next > n + 1) InterlockedExchangeAdd(&s.skipped, (LONG)(next - n - 1));
        n = next;
        /* Re-check stop before publishing. Stop joins before destroying window. */
        if (WaitForSingleObject(s.stop, 0) == WAIT_OBJECT_0) break;
        if (InterlockedCompareExchange(&s.pending, 1, 0) == 0) {
            if (!PostMessageW(s.window, HS_TICK, (WPARAM)s.generation, 0)) {
                DWORD e = GetLastError();
                InterlockedExchange(&s.pending, 0);
                worker_fail(e); return 1;
            }
        } else {
            InterlockedIncrement(&s.skipped);
        }
    }
    return 0;
}
/* Used only after worker has exited or was never created. */
static void cleanup(void) {
    MSG msg;
    last_skipped = load(&s.skipped);
    if (s.window) {
        while (PeekMessageW(&msg, s.window, HS_TICK, HS_TICK, PM_REMOVE)) {}
        DestroyWindow(s.window);
    }
    if (s.timer) { CancelWaitableTimer(s.timer); CloseHandle(s.timer); }
    if (s.thread) CloseHandle(s.thread);
    if (s.stop) CloseHandle(s.stop);
    if (s.ready) CloseHandle(s.ready);
    UnregisterClassW(cls, module);
    memset(&s, 0, sizeof(s));
    owner = 0;
}
HS_API LONG WINAPI HS_Start(LONG hz, HS_CALLBACK callback) {
    WNDCLASSW wc;
    LARGE_INTEGER f;
    DWORD e, result;
    if (!on_owner()) return fail(ERROR_INVALID_THREAD_ID);
    if (owner) return fail(ERROR_BUSY);
    if (!callback || hz < 1 || hz > 1000) return fail(ERROR_INVALID_PARAMETER);
    if (!QueryPerformanceFrequency(&f) || f.QuadPart <= 0 ||
        !hs_valid((uint64_t)f.QuadPart, (uint32_t)hz)) return fail(ERROR_NOT_SUPPORTED);
    owner = GetCurrentThreadId();
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = window_proc;
    wc.hInstance = module;
    wc.lpszClassName = cls;
    if (!RegisterClassW(&wc)) { e = GetLastError(); owner = 0; return fail(e); }
    s.freq = (uint64_t)f.QuadPart;
    s.hz = (uint32_t)hz;
    s.callback = callback;
    if (++serial == 0) ++serial;
    s.generation = serial;
    s.window = CreateWindowExW(0, cls, L"", 0, 0,0,0,0, HWND_MESSAGE, NULL, module, NULL);
    if (!s.window) goto init_fail;
    s.stop = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!s.stop) goto init_fail;
    s.ready = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!s.ready) goto init_fail;
    /* No silent downgrade: if high resolution is unavailable, report failure. */
    s.timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                     TIMER_MODIFY_STATE | SYNCHRONIZE);
    if (!s.timer) goto init_fail;
    s.thread = CreateThread(NULL, 0, worker, NULL, 0, NULL);
    if (!s.thread) goto init_fail;
    /* Worker makes no synchronous UI calls; ready is signaled after first arm
       or error. Bound startup wait, then stop and join on failure. */
    result = WaitForSingleObject(s.ready, 3000);
    if (result != WAIT_OBJECT_0 || load(&s.worker_error) || !load(&s.started)) {
        e = result == WAIT_FAILED ? GetLastError() : (DWORD)load(&s.worker_error);
        if (!e) e = result == WAIT_TIMEOUT ? ERROR_TIMEOUT : ERROR_GEN_FAILURE;
        if (!HS_Stop()) return 0; /* resources remain owned if join failed */
        return fail(e);
    }
    api_error = 0;
    return 1;
init_fail:
    e = GetLastError();
    cleanup();
    return fail(e);
}
HS_API LONG WINAPI HS_Stop(void) {
    DWORD result;
    if (!on_owner()) return fail(ERROR_INVALID_THREAD_ID);
    if (!owner) { api_error = 0; return 1; }
    if (s.in_callback) return fail(ERROR_BUSY);
    s.stopping = TRUE;
    if (!SetEvent(s.stop)) return fail(GetLastError());
    /* Never close handles or release callback while worker can access them. */
    result = WaitForSingleObject(s.thread, 5000);
    if (result != WAIT_OBJECT_0) return fail(result == WAIT_TIMEOUT ? ERROR_TIMEOUT : GetLastError());
    cleanup();
    api_error = 0;
    return 1;
}
HS_API LONG WINAPI HS_Status(void) {
    if (!on_owner()) { fail(ERROR_INVALID_THREAD_ID); return -1; }
    if (!owner) return 0;
    if (load(&s.worker_error) || s.stopping) return -1;
    return 1;
}
HS_API LONG WINAPI HS_LastError(void) {
    if (!on_owner()) return ERROR_INVALID_THREAD_ID;
    return api_error ? api_error : load(&s.worker_error);
}
HS_API LONG WINAPI HS_Skipped(void) {
    if (!on_owner()) { fail(ERROR_INVALID_THREAD_ID); return 0; }
    return owner ? load(&s.skipped) : last_skipped;
}
