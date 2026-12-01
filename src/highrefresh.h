#ifndef HIGHREFRESH_H
#define HIGHREFRESH_H
#include <windows.h>
#ifdef HS_BUILD
#define HS_API __declspec(dllexport)
#else
#define HS_API __declspec(dllimport)
#endif
#ifdef __cplusplus
extern "C" {
#endif
/* Single instance. Call all exports on the same UI thread. Callback is invoked
 * only on that thread, via a private message-only window. Do not pump messages,
 * unload the DLL, or call Start/Stop from inside the callback. */
typedef void (CALLBACK *HS_CALLBACK)(void);
HS_API LONG WINAPI HS_Start(LONG hz, HS_CALLBACK callback);
HS_API LONG WINAPI HS_Stop(void);
/* 1 running, 0 stopped, -1 worker failed; use HS_LastError for error code. */
HS_API LONG WINAPI HS_Status(void);
HS_API LONG WINAPI HS_LastError(void);
/* Count deadlines skipped because a refresh was pending or a wake was late.
 * Diagnostic unsigned 32-bit counter, wraps; valid until next successful start. */
HS_API LONG WINAPI HS_Skipped(void);
#ifdef __cplusplus
}
#endif
#endif
