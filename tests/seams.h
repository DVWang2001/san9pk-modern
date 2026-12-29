// Windows calls of patch.c that a test wants to control are routed to t_* functions; everything else stays real.
#define COBJMACROS
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d3dcompiler.h>
#include <stdio.h>
#include <setjmp.h>
#include <string.h>
static HWND t_wnd, t_fg; static int t_find_skip;                 // the "game window"; FindWindow fails t_find_skip times first
static HWND t_FindWindowA(LPCSTR c, LPCSTR n) { if (t_find_skip > 0) { t_find_skip--; return NULL; } return strcmp(c, "KOEI_SAN9WINDOW") ? NULL : t_wnd; }
static HWND t_GetForegroundWindow(void) { return t_fg; }
static BOOL t_SetForegroundWindow(HWND w) { t_fg = w; return TRUE; }
static char t_files[256];                                        // names of the toggle files that "exist"
static DWORD t_GetFileAttributesA(LPCSTR n) { return strstr(t_files, n) ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES; }
static BYTE t_key[256]; static SHORT t_GetAsyncKeyState(int k) { return t_key[k] ? (SHORT)0x8000 : 0; }
// endless thread loops: RUN_LOOP(n, call) lets Sleep return n times (t_tick runs each time), then leaves the loop
static jmp_buf t_loop; static int t_ticks = -1, t_tickno, t_slept; static void (*t_tick)(int);
static void t_Sleep(DWORD ms) { t_slept += ms; if (t_ticks < 0) return; if (t_ticks-- == 0) longjmp(t_loop, 1); if (t_tick) t_tick(t_tickno); t_tickno++; }
#define RUN_LOOP(n, tick, call) do { t_tick = tick; t_tickno = 0; t_ticks = n; if (!setjmp(t_loop)) { call; } t_ticks = -1; t_tick = NULL; } while (0)
static LPTHREAD_START_ROUTINE t_thr[32]; static int t_nthr;      // threads are recorded, not started
static HANDLE t_CreateThread(LPTHREAD_START_ROUTINE f) { t_thr[t_nthr++ & 31] = f; return (HANDLE)1; }
static int t_sw = 640, t_sh = 400; static int t_GetSystemMetrics(int i) { return i == SM_CXSCREEN ? t_sw : i == SM_CYSCREEN ? t_sh : GetSystemMetrics(i); }
static DWORD t_now;
static const char *t_nolib = "\1", *t_noproc = "\1", *t_subname = "\1"; static void *t_subst;
static HMODULE t_LoadLibraryA(LPCSTR n) { return strstr(n, t_nolib) ? NULL : LoadLibraryA(n); }
static FARPROC t_GetProcAddress(HMODULE m, LPCSTR n) { return strstr(n, t_noproc) ? NULL : strstr(n, t_subname) ? (FARPROC)t_subst : GetProcAddress(m, n); }
// the test window stays hidden and never takes the focus
static LONG t_SetWindowLongA(HWND w, int i, LONG v) { return SetWindowLongA(w, i, i == GWL_STYLE ? v & ~WS_VISIBLE : v); }
static BOOL t_SetWindowPos(HWND w, HWND a, int x, int y, int cx, int cy, UINT f) { return SetWindowPos(w, a, x, y, cx, cy, (f & ~SWP_SHOWWINDOW) | SWP_NOACTIVATE | SWP_NOZORDER); }
#define DllMain patch_DllMain
#define FindWindowA(a, b) t_FindWindowA(a, b)
#define GetForegroundWindow() t_GetForegroundWindow()
#define SetForegroundWindow(w) t_SetForegroundWindow(w)
#define GetFileAttributesA(n) t_GetFileAttributesA(n)
#define GetAsyncKeyState(k) t_GetAsyncKeyState(k)
#define Sleep(ms) t_Sleep(ms)
#define CreateThread(a, b, f, p, c, i) t_CreateThread(f)
#define GetSystemMetrics(i) t_GetSystemMetrics(i)
#define timeGetTime() t_now
#define LoadLibraryA(n) t_LoadLibraryA(n)
#define GetProcAddress(m, n) t_GetProcAddress(m, n)
#define SetWindowLongA(w, i, v) t_SetWindowLongA(w, i, v)
#define SetWindowPos(w, a, x, y, cx, cy, f) t_SetWindowPos(w, a, x, y, cx, cy, f)
