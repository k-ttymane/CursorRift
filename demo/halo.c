#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <wchar.h>
#include <math.h>
#include "geometry.h"
#include "version.h"
#include "../src/highrefresh.h"

/* Independent desktop halo. No target process access or input hooks. */
#define ID_MODE 101
#define ID_RATE 102
#define ID_APPLY 103
#define ID_HIDE 104
#define ID_EXIT 105
#define T_LEGACY 1
#define T_STATUS 2
static HWND panel, layers[LAYER_COUNT], mode_box, rate_box, status_label, hide_button;
static HWND ring_check, cross_check, diameter_edit, thickness_edit, ring_alpha_edit, ring_color_edit;
static HWND gap_edit, line_edit, cross_alpha_edit, cross_color_edit;
static struct {
    BOOL ring, cross;
    int diameter, thickness, gap, line, vw, vh;
    unsigned ring_alpha, cross_alpha, ring_rgb, cross_rgb;
} cfg = {TRUE, TRUE, 168, 40, 100, 5, 0, 0, 171, 255, 0x00FF00u, 0x00FFFFu};
static BOOL configured;
static HMODULE dll;
static LONG (WINAPI *start)(LONG, HS_CALLBACK);
static LONG (WINAPI *stop)(void), (WINAPI *status)(void), (WINAPI *last_error)(void), (WINAPI *skipped)(void);
static BOOL modern, active, visible = TRUE, had_position, move_failed;
static POINT previous;
static LARGE_INTEGER freq, epoch, last_tick;
static uint64_t ticks, moves;
static double worst_ms;
static const LONG rates[] = {10, 60, 100, 120, 144, 165, 240, 360, 500};
static LONG hz = 144;
static void error_box(const WCHAR *msg, DWORD err) {
    WCHAR buf[384];
    swprintf(buf, 384, L"%ls\nError code: %lu", msg, (unsigned long)err);
    MessageBoxW(panel, buf, L"CursorRift", MB_OK | MB_ICONERROR);
}
static BOOL layer_enabled(int i) {
    return i==RING ? cfg.ring && cfg.ring_alpha!=0 : cfg.cross && cfg.cross_alpha!=0;
}
static void show_layers(BOOL show) {
    for(int i=0;i<LAYER_COUNT;++i)
        if(layers[i]) ShowWindow(layers[i],show && configured && layer_enabled(i)?SW_SHOWNOACTIVATE:SW_HIDE);
}
static BOOL make_layer(int i, OverlayRect r) {
    BITMAPINFO bi = {0};
    HDC screen = GetDC(NULL), mem = NULL;
    HBITMAP bitmap = NULL;
    HGDIOBJ old = NULL;
    uint32_t *pixels = NULL;
    BOOL ok = FALSE;
    POINT pos = {r.x,r.y}, src = {0,0};
    SIZE size = {r.w,r.h};
    BLENDFUNCTION blend = {AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    if (!screen) return FALSE;
    mem = CreateCompatibleDC(screen);
    if (!mem) goto done;
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = r.w;
    bi.bmiHeader.biHeight = -r.h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    bitmap = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, (void **)&pixels, NULL, 0);
    if (!bitmap || !pixels) goto done;
    old = SelectObject(mem, bitmap);
    if (!old || old == HGDI_ERROR) { old = NULL; goto done; }
    if(i==RING) {
        double outer=cfg.diameter/2.0-0.5, inner=outer-cfg.thickness;
        for(int y=0;y<r.h;++y) for(int x=0;x<r.w;++x) {
            double dx=x-(r.w-1)/2.0, dy=y-(r.h-1)/2.0;
            double d=sqrt(dx*dx+dy*dy), coverage=outer+0.5-d;
            if(inner>0 && d-inner+0.5<coverage) coverage=d-inner+0.5;
            if(coverage<0) coverage=0;
            if(coverage>1) coverage=1;
            pixels[(size_t)y*r.w+x]=overlay_pixel(cfg.ring_rgb,(unsigned)(cfg.ring_alpha*coverage+0.5));
        }
    } else {
        uint32_t color=overlay_pixel(cfg.cross_rgb,cfg.cross_alpha);
        for(size_t k=0;k<(size_t)r.w*r.h;++k) pixels[k]=color;
    }
    ok=UpdateLayeredWindow(layers[i],screen,&pos,&size,mem,&src,0,&blend,ULW_ALPHA);
done:
    if(old) SelectObject(mem,old);
    if(bitmap) DeleteObject(bitmap);
    if(mem) DeleteDC(mem);
    ReleaseDC(NULL,screen);
    return ok;
}
static BOOL move_layers(POINT p) {
    OverlayRect r[LAYER_COUNT];
    int count=0;
    for(int i=0;i<LAYER_COUNT;++i) if(layer_enabled(i)) ++count;
    if(!count) return TRUE;
    overlay_geometry(r,p.x,p.y,cfg.vw,cfg.vh,cfg.gap,cfg.line,cfg.diameter);
    HDWP batch=BeginDeferWindowPos(count);
    if(!batch) return FALSE;
    for(int i=0;i<LAYER_COUNT;++i) if(layer_enabled(i)) {
        batch=DeferWindowPos(batch,layers[i],NULL,r[i].x,r[i].y,0,0,
                             SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        if(!batch) return FALSE; /* abandon invalid batch */
    }
    return EndDeferWindowPos(batch);
}
static BOOL rebuild_layers(void) {
    POINT p;
    OverlayRect r[LAYER_COUNT];
    show_layers(FALSE); configured=FALSE;
    cfg.vw=GetSystemMetrics(SM_CXVIRTUALSCREEN);
    cfg.vh=GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if(cfg.vw<1||cfg.vh<1||cfg.vw>32768||cfg.vh>32768||!GetCursorPos(&p)) return FALSE;
    overlay_geometry(r,p.x,p.y,cfg.vw,cfg.vh,cfg.gap,cfg.line,cfg.diameter);
    for(int i=0;i<LAYER_COUNT;++i)
        if(layer_enabled(i) && !make_layer(i,r[i])) return FALSE;
    configured=TRUE; previous=p; had_position=TRUE;
    show_layers(visible);
    return TRUE;
}
static BOOL read_number(HWND edit,int lo,int hi,int *out) {
    WCHAR text[32], *end;
    int n=GetWindowTextW(edit,text,32);
    if(n<=0||n>=31) return FALSE;
    for(int i=0;i<n;++i) if(text[i]<L'0'||text[i]>L'9') return FALSE;
    /* Reject long input before conversion; all fields are at most 3 digits. */
    if(n>3) return FALSE;
    long v=wcstol(text,&end,10);
    if(*end || v<lo || v>hi) return FALSE;
    *out=(int)v; return TRUE;
}
static BOOL read_color(HWND edit,unsigned *out) {
    WCHAR text[16]; unsigned v=0;
    if(GetWindowTextW(edit,text,16)!=6) return FALSE;
    for(int i=0;i<6;++i) {
        WCHAR c=text[i]; unsigned d;
        if(c>=L'0'&&c<=L'9') d=(unsigned)(c-L'0');
        else if(c>=L'a'&&c<=L'f') d=(unsigned)(c-L'a'+10);
        else if(c>=L'A'&&c<=L'F') d=(unsigned)(c-L'A'+10);
        else return FALSE;
        v=v*16u+d;
    }
    *out=v; return TRUE;
}
static void CALLBACK tick(void) {
    LARGE_INTEGER q;
    POINT p;
    if (!active || !QueryPerformanceCounter(&q)) return;
    if (ticks) {
        double ms=1000.0*(double)(q.QuadPart-last_tick.QuadPart)/(double)freq.QuadPart;
        if (ms>worst_ms) worst_ms=ms;
    }
    last_tick=q; ++ticks;
    if (!visible || !configured || (!layer_enabled(RING) && !layer_enabled(LEFT_ARM)) || !GetCursorPos(&p)) return;
    if (!had_position || p.x!=previous.x || p.y!=previous.y) {
        if (move_layers(p)) {
            previous=p; had_position=TRUE; ++moves;
        } else { move_failed=TRUE; }
    }
}
static BOOL stop_mode(void) {
    KillTimer(panel,T_LEGACY);
    active=FALSE;
    if (status()!=0 && !stop()) {
        error_box(L"Worker did not stop. Do not unload the DLL; retry Stop/Exit.",(DWORD)last_error());
        return FALSE;
    }
    return TRUE;
}
static void apply(void) {
    LRESULT selection=SendMessageW(rate_box,CB_GETCURSEL,0,0);
    int diameter, thickness, ring_trans, gap, line, cross_trans;
    unsigned ring_rgb, cross_rgb;
    if(!read_number(diameter_edit,16,512,&diameter)||
       !read_number(thickness_edit,1,diameter/2,&thickness)||
       !read_number(ring_alpha_edit,0,100,&ring_trans)||
       !read_color(ring_color_edit,&ring_rgb)||
       !read_number(gap_edit,0,512,&gap)||
       !read_number(line_edit,1,64,&line)||
       !read_number(cross_alpha_edit,0,100,&cross_trans)||
       !read_color(cross_color_edit,&cross_rgb)) {
        MessageBoxW(panel,L"Check numeric ranges and six-digit RGB colors (no #). Ring thickness must be no more than half its diameter.",L"Invalid overlay settings",MB_OK|MB_ICONWARNING); return;
    }
    if (!stop_mode()) return;
    if (selection<0 || selection>=(LRESULT)(sizeof(rates)/sizeof(rates[0]))) return;
    cfg.ring=SendMessageW(ring_check,BM_GETCHECK,0,0)==BST_CHECKED;
    cfg.cross=SendMessageW(cross_check,BM_GETCHECK,0,0)==BST_CHECKED;
    cfg.diameter=diameter; cfg.thickness=thickness; cfg.gap=gap; cfg.line=line;
    cfg.ring_alpha=transparency_alpha((unsigned)ring_trans);
    cfg.cross_alpha=transparency_alpha((unsigned)cross_trans);
    cfg.ring_rgb=ring_rgb; cfg.cross_rgb=cross_rgb;
    if(!rebuild_layers()) { error_box(L"Could not create overlay surfaces",GetLastError()); return; }
    hz=rates[selection];
    modern=SendMessageW(mode_box,CB_GETCURSEL,0,0)==1;
    ticks=moves=0; worst_ms=0; move_failed=FALSE; had_position=FALSE;
    QueryPerformanceCounter(&epoch);
    if (modern) {
        if (!start(hz,tick)) {
            DWORD e=(DWORD)last_error();
            show_layers(FALSE);
            error_box(L"High-resolution scheduler failed. No silent fallback. Select Legacy to retry.",e);
            return;
        }
    } else if (!SetTimer(panel,T_LEGACY,(UINT)((1000+hz/2)/hz),NULL)) {
        DWORD e=GetLastError(); show_layers(FALSE);
        error_box(L"SetTimer failed",e); return;
    }
    active=TRUE;
}
static void display_status(void) {
    LARGE_INTEGER q;
    WCHAR text[512];
    if (modern && active && status()!=1) {
        active=FALSE; show_layers(FALSE);
        swprintf(text,512,L"Scheduler stopped with error %ld. Apply to retry.",last_error());
    } else if (!active) {
        swprintf(text,512,L"Stopped. Select a mode and Apply.");
    } else {
        QueryPerformanceCounter(&q);
        double secs=(double)(q.QuadPart-epoch.QuadPart)/(double)freq.QuadPart;
        if (secs<=0) return;
        swprintf(text,512,L"%ls | target %ld Hz\r\nCallbacks: %.1f/s   Overlay moves: %.1f/s\r\nWorst callback gap: %.2f ms   Skipped: %lu%ls\r\nRates since Apply; not display FPS. Move mouse continuously.",
            modern?L"High-resolution":L"Legacy",hz,(double)ticks/secs,(double)moves/secs,worst_ms,
            modern?(unsigned long)(DWORD)skipped():0UL,move_failed?L" | MOVE ERROR":L"");
    }
    SetWindowTextW(status_label,text);
}
static HWND control(const WCHAR *cl,const WCHAR *txt,DWORD style,int x,int y,int w,int h,int id) {
    HWND c=CreateWindowExW(0,cl,txt,WS_CHILD|WS_VISIBLE|style,x,y,w,h,panel,(HMENU)(INT_PTR)id,GetModuleHandleW(NULL),NULL);
    if(c) SendMessageW(c,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),TRUE);
    return c;
}
static LRESULT CALLBACK panel_proc(HWND w,UINT m,WPARAM a,LPARAM b) {
    switch(m) {
    case WM_COMMAND:
        if(LOWORD(a)==ID_APPLY) { apply(); return 0; }
        if(LOWORD(a)==ID_HIDE) {
            visible=!visible; had_position=FALSE;
            if(visible && configured && active) { POINT p; if(GetCursorPos(&p)) (void)move_layers(p); }
            show_layers(visible && active);
            SetWindowTextW(hide_button,visible?L"Hide overlay":L"Show overlay"); return 0;
        }
        if(LOWORD(a)==ID_EXIT) { SendMessageW(w,WM_CLOSE,0,0); return 0; }
        break;
    case WM_TIMER:
        if(a==T_LEGACY && !modern) tick();
        if(a==T_STATUS) display_status();
        return 0;
    case WM_DISPLAYCHANGE:
        /* Rebuild fixed-size strips if the virtual desktop dimensions changed. */
        if(active && configured && !rebuild_layers()) { move_failed=TRUE; show_layers(FALSE); }
        return 0;
    case WM_CLOSE:
        if(!stop_mode()) return 0;
        DestroyWindow(w); return 0;
    case WM_DESTROY:
        KillTimer(w,T_STATUS); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w,m,a,b);
}
static LRESULT CALLBACK halo_proc(HWND w,UINT m,WPARAM a,LPARAM b) {
    if(m==WM_NCHITTEST) return HTTRANSPARENT;
    if(m==WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(w,m,a,b);
}
/* memcpy avoids incompatible function-pointer cast diagnostics. Win32 FARPROC
   and typed function pointers have the same representation on this target. */
#define LOAD(fn,name) do { FARPROC p=GetProcAddress(dll,name); if(!p) goto bad_dll; \
    _Static_assert(sizeof(fn)==sizeof(p),"function pointer size"); memcpy(&(fn),&p,sizeof(p)); } while(0)
#include <string.h>
int WINAPI WinMain(HINSTANCE inst,HINSTANCE prev,LPSTR cmd,int show) {
    WNDCLASSW wc={0}; MSG msg; int rc=1;
    WCHAR path[MAX_PATH], *slash;
    (void)prev; (void)cmd; (void)show;
    /* System DPI awareness; mixed-DPI behavior requires real monitor testing. */
    SetProcessDPIAware();
    if (!QueryPerformanceFrequency(&freq) || freq.QuadPart<=0) return 1;
    DWORD len=GetModuleFileNameW(NULL,path,MAX_PATH);
    if (!len || len>=MAX_PATH || !(slash=wcsrchr(path,L'\\')) || (size_t)(slash-path)+17>=MAX_PATH) return 1;
    wcscpy(slash+1,L"highrefresh.dll");
    dll=LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!dll) goto bad_dll;
    LOAD(start,"HS_Start"); LOAD(stop,"HS_Stop"); LOAD(status,"HS_Status"); LOAD(last_error,"HS_LastError"); LOAD(skipped,"HS_Skipped");
    wc.hInstance=inst; wc.lpfnWndProc=panel_proc; wc.lpszClassName=L"CursorRiftPanel";
    wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));
    wc.hCursor=LoadCursorW(NULL,MAKEINTRESOURCEW(32512)); wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
    if(!RegisterClassW(&wc)) goto done;
    wc.lpfnWndProc=halo_proc; wc.lpszClassName=L"CursorRiftLayer"; wc.hbrBackground=NULL;
    if(!RegisterClassW(&wc)) goto done;
    panel=CreateWindowExW(0,L"CursorRiftPanel",L"CursorRift " CR_VERSION_WSTR,WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,
                          CW_USEDEFAULT,CW_USEDEFAULT,670,405,NULL,NULL,inst,NULL);
    if(!panel) goto done;
    for(int i=0;i<LAYER_COUNT;++i) {
        layers[i]=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,
                          L"CursorRiftLayer",L"",WS_POPUP,0,0,1,1,NULL,NULL,inst,NULL);
        if(!layers[i]) { error_box(L"Overlay window creation failed",GetLastError()); goto done; }
    }
    mode_box=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,12,12,240,200,ID_MODE);
    rate_box=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,265,12,115,250,ID_RATE);
    HWND apply_button=control(L"BUTTON",L"Apply / reset",BS_PUSHBUTTON,393,12,150,27,ID_APPLY);
    hide_button=control(L"BUTTON",L"Hide overlay",BS_PUSHBUTTON,12,53,115,27,ID_HIDE);
    HWND exit_button=control(L"BUTTON",L"Exit",BS_PUSHBUTTON,140,53,90,27,ID_EXIT);
    ring_check=control(L"BUTTON",L"Ring halo",BS_AUTOCHECKBOX|WS_TABSTOP,12,94,140,22,201);
    cross_check=control(L"BUTTON",L"Full-screen crosshair",BS_AUTOCHECKBOX|WS_TABSTOP,12,165,180,22,202);
    control(L"STATIC",L"Diameter 16-512 px",0,12,119,145,19,0);
    control(L"STATIC",L"Thickness px",0,167,119,105,19,0);
    control(L"STATIC",L"Transparency 0-100%",0,285,119,155,19,0);
    control(L"STATIC",L"Color (RRGGBB)",0,455,119,150,19,0);
    diameter_edit=control(L"EDIT",L"168",WS_BORDER|ES_NUMBER|WS_TABSTOP,12,138,100,24,203);
    thickness_edit=control(L"EDIT",L"40",WS_BORDER|ES_NUMBER|WS_TABSTOP,167,138,90,24,204);
    ring_alpha_edit=control(L"EDIT",L"33",WS_BORDER|ES_NUMBER|WS_TABSTOP,285,138,100,24,205);
    ring_color_edit=control(L"EDIT",L"00FF00",WS_BORDER|ES_UPPERCASE|WS_TABSTOP,455,138,100,24,206);
    control(L"STATIC",L"Gap radius 0-512 px",0,12,190,145,19,0);
    control(L"STATIC",L"Width 1-64 px",0,167,190,110,19,0);
    control(L"STATIC",L"Transparency 0-100%",0,285,190,155,19,0);
    control(L"STATIC",L"Color (RRGGBB)",0,455,190,150,19,0);
    gap_edit=control(L"EDIT",L"100",WS_BORDER|ES_NUMBER|WS_TABSTOP,12,209,100,24,207);
    line_edit=control(L"EDIT",L"5",WS_BORDER|ES_NUMBER|WS_TABSTOP,167,209,90,24,208);
    cross_alpha_edit=control(L"EDIT",L"0",WS_BORDER|ES_NUMBER|WS_TABSTOP,285,209,100,24,209);
    cross_color_edit=control(L"EDIT",L"00FFFF",WS_BORDER|ES_UPPERCASE|WS_TABSTOP,455,209,100,24,210);
    status_label=control(L"STATIC",L"Stopped",SS_LEFT,12,251,625,100,0);
    if(!mode_box||!rate_box||!apply_button||!hide_button||!exit_button||!status_label||
       !ring_check||!cross_check||!diameter_edit||!thickness_edit||!ring_alpha_edit||!ring_color_edit||
       !gap_edit||!line_edit||!cross_alpha_edit||!cross_color_edit) goto done;
    SendMessageW(ring_check,BM_SETCHECK,BST_CHECKED,0);
    SendMessageW(cross_check,BM_SETCHECK,BST_CHECKED,0);
    SendMessageW(mode_box,CB_ADDSTRING,0,(LPARAM)L"Legacy SetTimer");
    SendMessageW(mode_box,CB_ADDSTRING,0,(LPARAM)L"High-resolution waitable timer");
    SendMessageW(mode_box,CB_SETCURSEL,1,0);
    for(size_t i=0;i<sizeof(rates)/sizeof(rates[0]);++i) { WCHAR t[32]; swprintf(t,32,L"%ld Hz",rates[i]); SendMessageW(rate_box,CB_ADDSTRING,0,(LPARAM)t); }
    SendMessageW(rate_box,CB_SETCURSEL,4,0);
    if(!SetTimer(panel,T_STATUS,1000,NULL)) goto done;
    ShowWindow(panel,SW_SHOW); apply();
    while((rc=GetMessageW(&msg,NULL,0,0))>0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    rc=rc<0?1:0;
    goto done;
bad_dll:
    error_box(L"Could not load highrefresh.dll or its required exports",GetLastError());
done:
    /* Don't unload live callback code. Normal Close already joined worker. */
    if(dll && status && stop && status()!=0 && !stop()) return 1;
    for(int i=0;i<LAYER_COUNT;++i) if(layers[i] && IsWindow(layers[i])) DestroyWindow(layers[i]);
    if(panel && IsWindow(panel)) DestroyWindow(panel);
    if(dll) FreeLibrary(dll);
    return rc;
}
