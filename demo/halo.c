#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <shellapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <string.h>
#include "effects.h"
#include "settings.h"
#include "version.h"
#include "../src/highrefresh.h"

#define ID_MODE 101
#define ID_RATE 102
#define ID_RETRY 103
#define ID_HIDE 104
#define ID_EXIT 105
#define ID_DEFAULTS 106
#define ID_PAGE 120
#define ID_FIELD 200
#define ID_COLOR 300
#define ID_THICK 400
#define ID_SLIDER 600
#define ID_THICK_SLIDER 700
#define T_LEGACY 1
#define T_STATUS 2
#define T_EDIT 3
#define T_SAVE 4
#define WM_TRAY (WM_APP+17)
#define ID_TRAY_OPEN 501
#define TRAY_ICON_ID 1
#define MOD_COUNT 4
#define PAGE_COUNT 5
#define PAGE_CAP 80
static HWND panel,layers[LAYER_COUNT],badges[MOD_COUNT],trail_window,click_windows[CR_CLICK_CAP];
static HWND mode_box,rate_box,status_label,hide_button,thick_edit,field_controls[CR_FIELDS];
static HWND pages[PAGE_COUNT][PAGE_CAP],retry_button,field_sliders[CR_FIELDS],thick_slider;
static int page_counts[PAGE_COUNT],current_page;
static BOOL writing_controls,thickness_authoritative,settings_ready,applying;
static BOOL edit_pending,input_invalid,save_pending,save_failed;
static BOOL tray_added,tray_hidden,exiting;
static UINT taskbar_created;
static WCHAR runtime_error[192];
static CrSettings cfg;
static int vx,vy,vw,vh;
static int gap_pixel_range=512;
static BOOL configured,raw_registered;
static HMODULE dll;
static LONG (WINAPI *start)(LONG,HS_CALLBACK);
static LONG (WINAPI *stop)(void),(WINAPI *status)(void),(WINAPI *last_error)(void),(WINAPI *skipped)(void);
static BOOL modern,active,visible=TRUE,had_position,move_failed;
static POINT previous;
static LARGE_INTEGER freq,epoch,last_tick;
static uint64_t ticks,moves;
static double worst_ms;
static LONG hz=144;
static const WCHAR *const mod_text[]={L"Ctrl",L"Win",L"Shift",L"Alt"};
static BOOL mod_shown[MOD_COUNT];
static const WCHAR settings_key[]=L"Software\\CursorRift\\Settings";
static COLORREF custom_colors[16];

typedef struct { HDC dc; HBITMAP bitmap; HGDIOBJ old; uint32_t *pixels; int w,h; } Surface;
typedef struct { BOOL active; int side; POINT p; double birth; } Click;
static Surface trail_surface,click_surfaces[2],layer_surfaces[LAYER_COUNT],badge_surfaces[MOD_COUNT];
static unsigned overlay_alpha=255;
static double last_activity,last_raise;
static BOOL idle_reset=TRUE,static_dirty,stack_dirty=TRUE;
static CrTrail trail;
static Click clicks[CR_CLICK_CAP];
static BOOL trail_shown;
static void error_box(const WCHAR *msg,DWORD err) {
    WCHAR buf[384];
    swprintf(buf,384,L"%ls\nError code: %lu",msg,(unsigned long)err);
    MessageBoxW(panel,buf,L"CursorRift",MB_OK|MB_ICONERROR);
}
static double qpc_ms(LARGE_INTEGER q) {
    return 1000.0*(double)(q.QuadPart-epoch.QuadPart)/(double)freq.QuadPart;
}
static void surface_free(Surface *s) {
    if(s->old) SelectObject(s->dc,s->old);
    if(s->bitmap) DeleteObject(s->bitmap);
    if(s->dc) DeleteDC(s->dc);
    memset(s,0,sizeof(*s));
}
static BOOL surface_make(Surface *s,int w,int h) {
    BITMAPINFO bi={0};
    surface_free(s);
    if(w<=0||h<=0||w>32768||h>32768||(uint64_t)w*h>4194304u) return FALSE;
    HDC screen=GetDC(NULL);
    if(!screen) return FALSE;
    s->dc=CreateCompatibleDC(screen);
    bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth=w;
    bi.bmiHeader.biHeight=-h; bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32;
    bi.bmiHeader.biCompression=BI_RGB;
    if(s->dc) s->bitmap=CreateDIBSection(screen,&bi,DIB_RGB_COLORS,(void **)&s->pixels,NULL,0);
    ReleaseDC(NULL,screen);
    if(!s->dc||!s->bitmap||!s->pixels) { surface_free(s);return FALSE; }
    s->old=SelectObject(s->dc,s->bitmap);
    if(!s->old||s->old==HGDI_ERROR) { s->old=NULL;surface_free(s);return FALSE; }
    s->w=w;s->h=h;
    memset(s->pixels,0,(size_t)w*h*4);
    return TRUE;
}
static BOOL upload(HWND w,const Surface *s,OverlayRect r,unsigned alpha) {
    POINT p={r.x,r.y},src={0,0}; SIZE z={r.w,r.h};
    BLENDFUNCTION blend={AC_SRC_OVER,0,(BYTE)alpha,AC_SRC_ALPHA};
    if(!s->dc||r.w<1||r.h<1||r.w>s->w||r.h>s->h) return FALSE;
    /* NULL destination DC uses the default palette. Never mix this with
       SetLayeredWindowAttributes, which invalidates UpdateLayeredWindow. */
    return UpdateLayeredWindow(w,NULL,&p,&z,s->dc,&src,0,&blend,ULW_ALPHA);
}
static BOOL layer_enabled(int i) {
    if(i==RING) return (cfg.ring&&cfg.ring_trans<100)||
        (cfg.cross&&cfg.inside&&cfg.cross_trans<100&&cfg.inner>0);
    return cfg.cross&&(cfg.cross_trans<100||(cfg.arrows&&cfg.line>=5&&cfg.arrow_trans<100));
}
static void show_layers(BOOL show) {
    for(int i=0;i<LAYER_COUNT;++i) if(layers[i])
        ShowWindow(layers[i],show&&configured&&overlay_alpha&&layer_enabled(i)?SW_SHOWNOACTIVATE:SW_HIDE);
    if(!show) for(int i=0;i<MOD_COUNT;++i) {
        if(badges[i]) ShowWindow(badges[i],SW_HIDE);
        mod_shown[i]=FALSE;
    }
}
static void clear_effects(void) {
    trail.count=0;trail_shown=FALSE;
    if(trail_window) ShowWindow(trail_window,SW_HIDE);
    for(int i=0;i<CR_CLICK_CAP;++i) {
        clicks[i].active=FALSE;
        if(click_windows[i]) ShowWindow(click_windows[i],SW_HIDE);
    }
}
static void ring_pixels(Surface *s,double inner,unsigned rgb,unsigned alpha,BOOL interior) {
    double outer=s->w/2.0;
    unsigned ca=transparency_alpha((unsigned)cfg.cross_trans);
    for(int y=0;y<s->h;++y) for(int x=0;x<s->w;++x) {
        double dx=x-s->w/2,dy=y-s->h/2,d=sqrt(dx*dx+dy*dy);
        double cov=cr_ring_coverage(d,outer-0.5,inner);
        uint32_t px=overlay_pixel(rgb,(unsigned)(alpha*cov+0.5));
        /* The center cross is clipped inside the opening, including the
           antialiased ring boundary; no cross under translucent ring pixels. */
        if(interior&&cr_inside_cross(x,y,s->w,cfg.inner,cfg.line,d))
            px=overlay_pixel((unsigned)cfg.cross_rgb,ca);
        s->pixels[(size_t)y*s->w+x]=px;
    }
}
static BOOL make_layer(int i,OverlayRect r) {
    Surface s={0}; BOOL ok;
    if(!surface_make(&s,r.w,r.h)) return FALSE;
    if(i==RING) {
        ring_pixels(&s,cfg.inner/2.0,(unsigned)cfg.ring_rgb,
            cfg.ring?transparency_alpha((unsigned)cfg.ring_trans):0,
            cfg.cross&&cfg.inside&&cfg.cross_trans<100);
    } else {
        uint32_t color=overlay_pixel((unsigned)cfg.cross_rgb,transparency_alpha((unsigned)cfg.cross_trans));
        uint32_t chevron=overlay_pixel((unsigned)cfg.arrow_rgb,transparency_alpha((unsigned)cfg.arrow_trans));
        for(int y=0;y<r.h;++y) for(int x=0;x<r.w;++x) {
            int along=i==LEFT_ARM?x:i==RIGHT_ARM?r.w-1-x:i==TOP_ARM?y:r.h-1-y;
            int across=(i==LEFT_ARM||i==RIGHT_ARM)?y:x;
            s.pixels[(size_t)y*r.w+x]=cr_bar_pixel(along,across,cfg.line,cfg.arrows,cfg.arrow_width,color,chevron);
        }
    }
    ok=upload(layers[i],&s,r,255);
    if(ok) { surface_free(&layer_surfaces[i]);layer_surfaces[i]=s; }
    else surface_free(&s);
    return ok;
}
static BOOL move_layers(POINT p) {
    OverlayRect r[LAYER_COUNT];int count=0;
    for(int i=0;i<LAYER_COUNT;++i) if(layer_enabled(i)) ++count;
    if(!count) return TRUE;
    cr_gap_geometry(r,p.x,p.y,vx,vy,vw,vh,cfg.safe,cfg.safe_y,cfg.gap_percent,cfg.line,cfg.outer);
    HDWP batch=BeginDeferWindowPos(count);
    if(!batch) return FALSE;
    for(int i=0;i<LAYER_COUNT;++i) if(layer_enabled(i)) {
        batch=DeferWindowPos(batch,layers[i],NULL,r[i].x,r[i].y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        if(!batch) return FALSE;
    }
    return EndDeferWindowPos(batch);
}
static BOOL mod_enabled(int i) {
    int flags[]={cfg.ctrl,cfg.win,cfg.shift,cfg.alt};
    return cfg.mods&&flags[i];
}
static BOOL mod_pressed(int i) {
    if(i==1) return (GetAsyncKeyState(VK_LWIN)&0x8000)||(GetAsyncKeyState(VK_RWIN)&0x8000);
    int keys[]={VK_CONTROL,VK_LWIN,VK_SHIFT,VK_MENU};
    return (GetAsyncKeyState(keys[i])&0x8000)!=0;
}
static OverlayRect badge_rect(int i,POINT p) {
    int w=cfg.mod_size*4+12,h=cfg.mod_size+10,r=(cfg.outer+1)/2;
    int x=i<2?p.x-r-8-w:p.x+r+8;
    return (OverlayRect){x,p.y+r/2+(i%2)*(h+3),w,h};
}
static BOOL make_badge(int i,POINT p) {
    OverlayRect r=badge_rect(i,p);Surface s={0};BOOL ok=FALSE;
    if(!surface_make(&s,r.w,r.h)) return FALSE;
    HFONT font=CreateFontW(-cfg.mod_size,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    if(!font) goto done;
    HGDIOBJ old=SelectObject(s.dc,font);
    if(!old||old==HGDI_ERROR) { DeleteObject(font);goto done; }
    RECT rect={0,0,r.w,r.h};
    SetBkMode(s.dc,OPAQUE);SetBkColor(s.dc,RGB(25,30,32));SetTextColor(s.dc,RGB(255,255,255));
    ExtTextOutW(s.dc,0,0,ETO_OPAQUE,&rect,L"",0,NULL);
    DrawTextW(s.dc,mod_text[i],-1,&rect,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
    GdiFlush();
    SelectObject(s.dc,old);DeleteObject(font);
    for(size_t j=0;j<(size_t)s.w*s.h;++j) s.pixels[j]=overlay_pixel(s.pixels[j]&0xffffffu,235);
    ok=upload(badges[i],&s,r,255);
done:
    if(ok) { surface_free(&badge_surfaces[i]);badge_surfaces[i]=s; }
    else surface_free(&s);
    return ok;
}
static void update_badges(POINT p,BOOL moved,BOOL alpha_changed) {
    for(int i=0;i<MOD_COUNT;++i) {
        BOOL show=mod_enabled(i)&&mod_pressed(i);
        if(show) {
            if(moved||!mod_shown[i]||alpha_changed) {
                OverlayRect r=badge_rect(i,p);
                if(alpha_changed||!mod_shown[i]) {
                    if(!upload(badges[i],&badge_surfaces[i],r,overlay_alpha)) move_failed=TRUE;
                } else if(!SetWindowPos(badges[i],NULL,r.x,r.y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE)) move_failed=TRUE;
            }
            if(!mod_shown[i]) { ShowWindow(badges[i],SW_SHOWNOACTIVATE);stack_dirty=TRUE; }
        } else if(mod_shown[i]) ShowWindow(badges[i],SW_HIDE);
        mod_shown[i]=show;
    }
}
static BOOL rebuild_layers(void) {
    POINT p;OverlayRect r[LAYER_COUNT];
    show_layers(FALSE);clear_effects();configured=FALSE;
    overlay_alpha=255;idle_reset=TRUE;static_dirty=FALSE;stack_dirty=TRUE;
    for(int i=0;i<LAYER_COUNT;++i) surface_free(&layer_surfaces[i]);
    for(int i=0;i<MOD_COUNT;++i) surface_free(&badge_surfaces[i]);
    vx=GetSystemMetrics(SM_XVIRTUALSCREEN);vy=GetSystemMetrics(SM_YVIRTUALSCREEN);
    vw=GetSystemMetrics(SM_CXVIRTUALSCREEN);vh=GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if(vw<1||vh<1||vw>32768||vh>32768||!GetCursorPos(&p)) return FALSE;
    cr_gap_geometry(r,p.x,p.y,vx,vy,vw,vh,cfg.safe,cfg.safe_y,cfg.gap_percent,cfg.line,cfg.outer);
    for(int i=0;i<LAYER_COUNT;++i) if(layer_enabled(i)&&!make_layer(i,r[i])) return FALSE;
    for(int i=0;i<MOD_COUNT;++i) if(mod_enabled(i)&&!make_badge(i,p)) return FALSE;
    surface_free(&trail_surface);
    if(cfg.trail&&cfg.trail_trans<100&&!surface_make(&trail_surface,CR_TRAIL_EDGE,CR_TRAIL_EDGE)) return FALSE;
    for(int side=0;side<2;++side) {
        int enabled=side?cfg.right:cfg.left,size=side?cfg.right_size:cfg.left_size;
        surface_free(&click_surfaces[side]);
        if(enabled) {
            if(!surface_make(&click_surfaces[side],size,size)) return FALSE;
            double radius=size/2.0,thickness=size/8.0;
            if(thickness<2) thickness=2;
            ring_pixels(&click_surfaces[side],radius-thickness,(unsigned)(side?cfg.right_rgb:cfg.left_rgb),255,FALSE);
        }
    }
    configured=TRUE;previous=p;had_position=TRUE;return TRUE;
}
static void update_trail(POINT p,BOOL moved,double now) {
    if(!cfg.trail||cfg.trail_trans==100||!trail_surface.dc) return;
    cr_trail_prune(&trail,now-cfg.trail_hold,cfg.trail_fade);
    if(moved) {
        if(!trail.count&&had_position) cr_trail_add(&trail,previous.x,previous.y,now);
        cr_trail_add(&trail,p.x,p.y,now);
    }
    cr_trail_limit(&trail,cfg.trail_length);
    if(!trail.count) {
        if(trail_shown) ShowWindow(trail_window,SW_HIDE);
        trail_shown=FALSE;return;
    }
    OverlayRect r=cr_trail_bounds(&trail,cfg.trail_width);
    for(int y=0;y<r.h;++y) memset(trail_surface.pixels+(size_t)y*trail_surface.w,0,(size_t)r.w*4);
    unsigned alpha=transparency_alpha((unsigned)cfg.trail_trans);
    unsigned budget=CR_TRAIL_WORK;
    for(int i=trail.count-1;i>=0;--i) {
        CrSample b=trail.points[i],a=trail.points[i>0?i-1:i];
        a.x-=r.x;a.y-=r.y;b.x-=r.x;b.y-=r.y;
        unsigned cost=cr_capsule_cost(a,b,cfg.trail_width);
        if(cost>budget) break;
        budget-=cost;
        cr_capsule(trail_surface.pixels,trail_surface.w,r.w,r.h,a,b,now-cfg.trail_hold,cfg.trail_fade,cfg.trail_width,(unsigned)cfg.trail_rgb,alpha);
    }
    if(!upload(trail_window,&trail_surface,r,overlay_alpha)) { move_failed=TRUE;return; }
    if(!trail_shown) { ShowWindow(trail_window,SW_SHOWNOACTIVATE);trail_shown=TRUE;stack_dirty=TRUE; }
}
static BOOL draw_click(int i,unsigned alpha) {
    Click *c=&clicks[i];Surface *s=&click_surfaces[c->side];
    OverlayRect r={c->p.x-s->w/2,c->p.y-s->h/2,s->w,s->h};
    return upload(click_windows[i],s,r,alpha);
}
static void add_click(int side,POINT p,double now) {
    if(!(side?cfg.right:cfg.left)) return;
    int i=-1;
    for(int j=0;j<CR_CLICK_CAP;++j) if(!clicks[j].active) { i=j;break; }
    if(i<0) { i=0;for(int j=1;j<CR_CLICK_CAP;++j) if(clicks[j].birth<clicks[i].birth) i=j; }
    clicks[i]=(Click){TRUE,side,p,now};
    if(draw_click(i,255)) { ShowWindow(click_windows[i],SW_SHOWNOACTIVATE);stack_dirty=TRUE; }
    else { clicks[i].active=FALSE;ShowWindow(click_windows[i],SW_HIDE);move_failed=TRUE; }
}
static void update_clicks(double now) {
    for(int i=0;i<CR_CLICK_CAP;++i) if(clicks[i].active) {
        unsigned a=cr_fade(now-clicks[i].birth,clicks[i].side?cfg.right_fade:cfg.left_fade,255);
        if(!a) { clicks[i].active=FALSE;ShowWindow(click_windows[i],SW_HIDE); }
        else if(!draw_click(i,cr_scale_alpha(a,overlay_alpha))) { move_failed=TRUE;clicks[i].active=FALSE;ShowWindow(click_windows[i],SW_HIDE); }
    }
}
static BOOL raw_input(BOOL enable) {
    if(enable==raw_registered) return TRUE;
    RAWINPUTDEVICE dev={0x01,0x02,enable?RIDEV_INPUTSINK:RIDEV_REMOVE,enable?panel:NULL};
    if(!RegisterRawInputDevices(&dev,1,sizeof(dev))) return FALSE;
    raw_registered=enable;return TRUE;
}
static void handle_raw(LPARAM b) {
    if(!active||!configured||!visible||!raw_registered) return;
    RAWINPUT raw;UINT size=sizeof(raw);
    UINT got=GetRawInputData((HRAWINPUT)b,RID_INPUT,&raw,&size,sizeof(RAWINPUTHEADER));
    if(got==(UINT)-1||got<offsetof(RAWINPUT,data)+sizeof(RAWMOUSE)||raw.header.dwType!=RIM_TYPEMOUSE) return;
    USHORT flags=raw.data.mouse.usButtonFlags;
    if(!(flags&(RI_MOUSE_LEFT_BUTTON_DOWN|RI_MOUSE_RIGHT_BUTTON_DOWN))) return;
    POINT p;LARGE_INTEGER q;
    if(!GetCursorPos(&p)||!QueryPerformanceCounter(&q)) return;
    double now=qpc_ms(q);last_activity=now;
    if(flags&RI_MOUSE_LEFT_BUTTON_DOWN) add_click(0,p,now);
    if(flags&RI_MOUSE_RIGHT_BUTTON_DOWN) add_click(1,p,now);
}
/* Reassert the visible overlay stack without activating any window. Normal
   movement retains SWP_NOZORDER; the shell can otherwise get above us. */
static void raise_one(HWND w) {
    if(w&&IsWindowVisible(w)&&!SetWindowPos(w,HWND_TOPMOST,0,0,0,0,
        SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOOWNERZORDER)) move_failed=TRUE;
}
static void raise_overlay(void) {
    raise_one(trail_window);
    for(int i=0;i<LAYER_COUNT;++i) raise_one(layers[i]);
    for(int i=0;i<CR_CLICK_CAP;++i) raise_one(click_windows[i]);
    for(int i=0;i<MOD_COUNT;++i) raise_one(badges[i]);
}
/* Only reupload cached static bitmaps when the global alpha changes. */
static BOOL refresh_alpha(POINT p) {
    OverlayRect r[LAYER_COUNT];
    cr_gap_geometry(r,p.x,p.y,vx,vy,vw,vh,cfg.safe,cfg.safe_y,cfg.gap_percent,cfg.line,cfg.outer);
    for(int i=0;i<LAYER_COUNT;++i) if(layer_enabled(i))
        if(!upload(layers[i],&layer_surfaces[i],r[i],overlay_alpha)) return FALSE;
    return TRUE;
}
static void CALLBACK tick(void) {
    LARGE_INTEGER q;POINT p;
    if(!active||!QueryPerformanceCounter(&q)) return;
    if(ticks) {
        double ms=1000.0*(double)(q.QuadPart-last_tick.QuadPart)/(double)freq.QuadPart;
        if(ms>worst_ms) worst_ms=ms;
    }
    last_tick=q;++ticks;
    if(!visible||!configured||!GetCursorPos(&p)) return;
    double now=qpc_ms(q);
    BOOL moved=!had_position||p.x!=previous.x||p.y!=previous.y;
    if(moved||idle_reset) { last_activity=now;idle_reset=FALSE; }
    unsigned next=cr_idle_alpha(cfg.idle_fade,now-last_activity,cfg.idle_delay,cfg.idle_duration);
    BOOL alpha_changed=next!=overlay_alpha;
    BOOL woke=overlay_alpha==0&&next>0;
    overlay_alpha=next;
    if(!overlay_alpha) {
        if(alpha_changed) { show_layers(FALSE);clear_effects(); }
        previous=p;had_position=TRUE;return;
    }
    if(alpha_changed||static_dirty) {
        static_dirty=!refresh_alpha(p);
        if(static_dirty) move_failed=TRUE;
        else if(moved) ++moves;
        if(woke) show_layers(TRUE);
    } else if(moved) {
        if(move_layers(p)) ++moves;
        else { move_failed=TRUE;static_dirty=TRUE; }
    }
    update_trail(p,moved,now);update_clicks(now);update_badges(p,moved,alpha_changed);
    previous=p;had_position=TRUE;
    if(woke||stack_dirty||now-last_raise>=250.0) { raise_overlay();last_raise=now;stack_dirty=FALSE; }
}
static BOOL stop_mode(void) {
    KillTimer(panel,T_LEGACY);active=FALSE;show_layers(FALSE);clear_effects();
    if(status()!=0&&!stop()) { error_box(L"Worker did not stop. Retry Exit; do not unload DLL.",(DWORD)last_error());return FALSE; }
    if(!raw_input(FALSE)) move_failed=TRUE;
    return TRUE;
}
static void load_settings(void) {
    cfg=cr_defaults();HKEY key;
    if(RegOpenKeyExW(HKEY_CURRENT_USER,settings_key,0,KEY_QUERY_VALUE,&key)!=ERROR_SUCCESS) return;
    CrSettings saved=cfg;
    for(size_t i=0;i<CR_FIELDS;++i) {
        DWORD v=0,type=0,n=sizeof(v);
        if(RegQueryValueExW(key,cr_fields[i].key,NULL,&type,(BYTE *)&v,&n)==ERROR_SUCCESS&&type==REG_DWORD&&n==sizeof(v)&&v<=(DWORD)cr_fields[i].hi&&v>=(DWORD)cr_fields[i].lo)
            *cr_value(&saved,&cr_fields[i])=(int)v;
    }
    /* 0.3.x stored a combo index. Read it only if the new Hz key is absent
       or invalid; never interpret an old index using the expanded list. */
    DWORD value=0,type=0,n=sizeof(value);
    if(RegQueryValueExW(key,L"rate_hz",NULL,&type,(BYTE *)&value,&n)!=ERROR_SUCCESS||
       type!=REG_DWORD||n!=sizeof(value)||value>1000||cr_rate_index((int)value)<0) {
        value=0;type=0;n=sizeof(value);
        if(RegQueryValueExW(key,L"rate",NULL,&type,(BYTE *)&value,&n)==ERROR_SUCCESS&&type==REG_DWORD&&n==sizeof(value)&&value<=8)
            saved.rate_hz=cr_legacy_rate((int)value);
        else saved.rate_hz=144;
    }
    /* Older releases stored a single fixed-pixel safe zone. */
    value=0;type=0;n=sizeof(value);
    if(RegQueryValueExW(key,L"gap_percent",NULL,&type,(BYTE *)&value,&n)!=ERROR_SUCCESS||type!=REG_DWORD||n!=sizeof(value)||value>1) {
        saved.gap_percent=0;saved.safe_y=saved.safe;saved.gap_link=1;
    }
    if(saved.gap_percent) { if(saved.safe>50) saved.safe=50;if(saved.safe_y>50) saved.safe_y=50; }
    if(saved.gap_link) saved.safe_y=saved.safe;
    RegCloseKey(key);
    if(cr_valid_settings(saved)) cfg=saved;
}
static BOOL save_settings(void) {
    HKEY key;BOOL ok=TRUE;
    if(RegCreateKeyExW(HKEY_CURRENT_USER,settings_key,0,NULL,0,KEY_SET_VALUE,NULL,&key,NULL)!=ERROR_SUCCESS) return FALSE;
    for(size_t i=0;i<CR_FIELDS;++i) {
        DWORD v=(DWORD)*cr_value(&cfg,&cr_fields[i]);
        if(RegSetValueExW(key,cr_fields[i].key,0,REG_DWORD,(BYTE *)&v,sizeof(v))!=ERROR_SUCCESS) ok=FALSE;
    }
    RegCloseKey(key);return ok;
}
static BOOL read_number(HWND edit,int lo,int hi,int *out) {
    WCHAR text[32],*end;
    int n=GetWindowTextW(edit,text,32);
    if(n<=0||n>5) return FALSE;
    for(int i=0;i<n;++i) if(text[i]<L'0'||text[i]>L'9') return FALSE;
    long v=wcstol(text,&end,10);
    if(*end||v<lo||v>hi) return FALSE;
    *out=(int)v;return TRUE;
}
static BOOL read_color(HWND edit,int *out) {
    WCHAR text[16];unsigned v=0;
    if(GetWindowTextW(edit,text,16)!=6) return FALSE;
    for(int i=0;i<6;++i) {
        WCHAR c=text[i];unsigned d;
        if(c>=L'0'&&c<=L'9') d=(unsigned)(c-L'0');
        else if(c>=L'a'&&c<=L'f') d=(unsigned)(c-L'a'+10);
        else if(c>=L'A'&&c<=L'F') d=(unsigned)(c-L'A'+10);
        else return FALSE;
        v=v*16u+d;
    }
    *out=(int)v;return TRUE;
}
static size_t field_index(size_t offset) {
    for(size_t i=0;i<CR_FIELDS;++i) if(cr_fields[i].offset==offset) return i;
    return CR_FIELDS;
}
#define FIELD(k) field_controls[field_index(offsetof(CrSettings,k))]
static void update_thickness(void) {
    int outer,inner;WCHAR text[32];
    if(!thick_edit||!FIELD(outer)||!FIELD(inner)) return;
    if(!read_number(FIELD(outer),16,512,&outer)||!read_number(FIELD(inner),0,510,&inner)||inner>outer-2) return;
    swprintf(text,32,L"%.1f",(outer-inner)/2.0);
    BOOL old=writing_controls;writing_controls=TRUE;SetWindowTextW(thick_edit,text);
    SendMessageW(thick_slider,TBM_SETRANGE,TRUE,MAKELPARAM(2,outer));
    SendMessageW(thick_slider,TBM_SETPOS,TRUE,outer-inner);writing_controls=old;
}
static BOOL read_thickness(int outer,int *inner) {
    WCHAR text[32],*end;
    int n=GetWindowTextW(thick_edit,text,32);
    if(n<1||n>5) return FALSE;
    /* Integer or half-pixel only. No locale-dependent parsing. */
    int doubled=0,i=0;
    while(i<n&&text[i]>=L'0'&&text[i]<=L'9') { doubled=doubled*10+(text[i++]-L'0'); }
    if(!i) return FALSE;
    doubled*=2;
    end=text+i;
    if(*end) { if((end[0]!=L'.'&&end[0]!=L',')||(end[1]!=L'0'&&end[1]!=L'5')||end[2]) return FALSE; doubled+=end[1]==L'5'; }
    if(doubled<2||doubled>outer) return FALSE;
    *inner=outer-doubled;return TRUE;
}
static void set_number(HWND edit,int value) {
    WCHAR text[32];swprintf(text,32,L"%d",value);SetWindowTextW(edit,text);
}
static int is_gap(size_t i) {
    return i==field_index(offsetof(CrSettings,safe))||i==field_index(offsetof(CrSettings,safe_y));
}
static int field_max(size_t i) {
    if(is_gap(i)) {
        if(SendMessageW(FIELD(gap_percent),BM_GETCHECK,0,0)==BST_CHECKED) return 50;
        /* Use a practical pixel slider range, equal for both axes so linking
           cannot yield an out-of-range partner. Keep larger typed values. */
        int width=GetSystemMetrics(SM_CXVIRTUALSCREEN),height=GetSystemMetrics(SM_CYVIRTUALSCREEN);
        int hi=(width>height?width:height)/2,v;
        if(hi<512) hi=512;
        if(read_number(FIELD(safe),0,16384,&v)&&v>hi) hi=v;
        if(read_number(FIELD(safe_y),0,16384,&v)&&v>hi) hi=v;
        if(hi>16384) hi=16384;
        if(hi>gap_pixel_range) gap_pixel_range=hi;
        return gap_pixel_range;
    }
    if(i==field_index(offsetof(CrSettings,inner))) {
        int outer;if(read_number(FIELD(outer),16,512,&outer)) return outer-2;
    }
    return cr_fields[i].hi;
}
static void sync_sliders(void) {
    for(size_t i=0;i<CR_FIELDS;++i) if(field_sliders[i]) {
        int hi=field_max(i),v=*cr_value(&cfg,&cr_fields[i]);
        HWND slider=field_sliders[i];
        if(SendMessageW(slider,TBM_GETRANGEMAX,0,0)!=hi) {
            SendMessageW(slider,TBM_SETRANGE,TRUE,MAKELPARAM(cr_fields[i].lo,hi));
            SendMessageW(slider,TBM_SETPAGESIZE,0,(hi-cr_fields[i].lo)/10+1);
        }
        (void)read_number(field_controls[i],cr_fields[i].lo,hi,&v);
        if(v>hi) v=hi;
        if(SendMessageW(slider,TBM_GETPOS,0,0)!=v) SendMessageW(slider,TBM_SETPOS,TRUE,v);
    }
    int outer,inner;
    if(thickness_authoritative&&read_number(FIELD(outer),16,512,&outer)&&read_thickness(outer,&inner)) {
        SendMessageW(thick_slider,TBM_SETRANGE,TRUE,MAKELPARAM(2,outer));
        SendMessageW(thick_slider,TBM_SETPOS,TRUE,outer-inner);
    }
}
static void link_gap(size_t source) {
    if(!is_gap(source)||SendMessageW(FIELD(gap_link),BM_GETCHECK,0,0)!=BST_CHECKED) return;
    int v;if(!read_number(field_controls[source],0,field_max(source),&v)) return;
    HWND target=source==field_index(offsetof(CrSettings,safe))?FIELD(safe_y):FIELD(safe);
    BOOL old=writing_controls;writing_controls=TRUE;set_number(target,v);writing_controls=old;
}
static void change_gap_mode(void) {
    BOOL old=writing_controls;writing_controls=TRUE;
    size_t indices[]={field_index(offsetof(CrSettings,safe)),field_index(offsetof(CrSettings,safe_y))};
    for(size_t j=0;j<2;++j) {
        size_t i=indices[j];int v=*cr_value(&cfg,&cr_fields[i]),hi=field_max(i);
        (void)read_number(field_controls[i],0,16384,&v);
        set_number(field_controls[i],v>hi?hi:v);
    }
    writing_controls=old;link_gap(indices[0]);sync_sliders();
}
static void fill_controls(CrSettings s) {
    writing_controls=TRUE;
    for(size_t i=0;i<CR_FIELDS;++i) {
        const CrField *f=&cr_fields[i];int v=*cr_value(&s,f);WCHAR text[32];
        if(f->page==PAGE_COUNT) continue;
        if(f->type==CR_BOOL) SendMessageW(field_controls[i],BM_SETCHECK,v?BST_CHECKED:BST_UNCHECKED,0);
        else { if(f->type==CR_COLOR) swprintf(text,32,L"%06X",(unsigned)v);else swprintf(text,32,L"%d",v);SetWindowTextW(field_controls[i],text); }
    }
    SendMessageW(mode_box,CB_SETCURSEL,s.mode,0);SendMessageW(rate_box,CB_SETCURSEL,cr_rate_index(s.rate_hz),0);
    update_thickness();thickness_authoritative=FALSE;sync_sliders();writing_controls=FALSE;
}
static BOOL read_controls(CrSettings *s) {
    *s=cfg;
    for(size_t i=0;i<CR_FIELDS;++i) {
        const CrField *f=&cr_fields[i];int *v=cr_value(s,f);
        if(f->page==PAGE_COUNT) continue;
        if(f->type==CR_BOOL) *v=SendMessageW(field_controls[i],BM_GETCHECK,0,0)==BST_CHECKED;
        else if(f->type==CR_COLOR) { if(!read_color(field_controls[i],v)) return FALSE; }
        else if(f->offset==offsetof(CrSettings,inner)&&thickness_authoritative) continue;
        else if(!read_number(field_controls[i],f->lo,f->hi,v)) return FALSE;
    }
    if(thickness_authoritative&&!read_thickness(s->outer,&s->inner)) return FALSE;
    s->mode=(int)SendMessageW(mode_box,CB_GETCURSEL,0,0);
    int index=(int)SendMessageW(rate_box,CB_GETCURSEL,0,0);
    if(index<0||index>=(int)CR_RATE_COUNT) return FALSE;
    s->rate_hz=cr_rates[index];
    return cr_valid_settings(*s);
}
static void choose_color(size_t i) {
    if(i>=CR_FIELDS||cr_fields[i].type!=CR_COLOR) return;
    int v=0;(void)read_color(field_controls[i],&v);
    CHOOSECOLORW cc={0};cc.lStructSize=sizeof(cc);cc.hwndOwner=panel;cc.lpCustColors=custom_colors;
    cc.rgbResult=RGB((v>>16)&255,(v>>8)&255,v&255);cc.Flags=CC_RGBINIT|CC_FULLOPEN;
    if(ChooseColorW(&cc)) {
        unsigned rgb=((unsigned)GetRValue(cc.rgbResult)<<16)|((unsigned)GetGValue(cc.rgbResult)<<8)|GetBValue(cc.rgbResult);
        WCHAR text[16];swprintf(text,16,L"%06X",rgb);SetWindowTextW(field_controls[i],text);
    }
}
static void display_status(void);
static void report_runtime(const WCHAR *reason,DWORD err) {
    swprintf(runtime_error,192,L"%ls (error %lu). Retry or change settings.",reason,(unsigned long)err);
}
static void persist_now(void) {
    KillTimer(panel,T_SAVE);
    if(!save_pending&&!save_failed) return;
    save_pending=FALSE;save_failed=!save_settings();
}
static void queue_save(void) {
    save_pending=TRUE;
    if(!SetTimer(panel,T_SAVE,350,NULL)) persist_now();
}
static void sync_ring_fields(void) {
    /* Preserve the actively edited field and its caret. Only write the
       dependent diameter/thickness, with control notifications suppressed. */
    if(thickness_authoritative) {
        WCHAR text[16];swprintf(text,16,L"%d",cfg.inner);
        writing_controls=TRUE;SetWindowTextW(FIELD(inner),text);writing_controls=FALSE;
    } else update_thickness();
}
static BOOL start_mode(void) {
    modern=cfg.mode!=0;hz=cfg.rate_hz;
    ticks=moves=0;worst_ms=0;had_position=FALSE;idle_reset=TRUE;last_raise=-250;
    if(!QueryPerformanceCounter(&epoch)) { report_runtime(L"QPC unavailable",GetLastError());return FALSE; }
    if(modern) {
        if(!start(hz,tick)) { report_runtime(L"High-resolution scheduler failed (no silent fallback)",(DWORD)last_error());return FALSE; }
    } else if(!SetTimer(panel,T_LEGACY,(UINT)((1000+hz/2)/hz),NULL)) {
        report_runtime(L"SetTimer failed",GetLastError());return FALSE;
    }
    active=TRUE;return TRUE;
}
static BOOL commit_controls(BOOL force) {
    CrSettings next;
    if(!settings_ready||applying||writing_controls||exiting) return TRUE;
    KillTimer(panel,T_EDIT);edit_pending=FALSE;
    if(!read_controls(&next)) { input_invalid=TRUE;display_status();return FALSE; }
    input_invalid=FALSE;
    BOOL changed=!cr_settings_equal(cfg,next);
    if(!changed&&!force) { display_status();return TRUE; }
    applying=TRUE;
    BOOL restart=force||!active||cr_scheduler_changed(cfg,next);
    BOOL rebuild=force||!configured||cr_surfaces_changed(cfg,next);
    /* Stop/join only when changing scheduler or recovering from an error.
       Ordinary appearance changes leave the worker and its epoch intact. */
    if(restart&&!stop_mode()) {
        report_runtime(L"Worker did not stop",(DWORD)last_error());
        fill_controls(cfg);applying=FALSE;display_status();return TRUE;
    }
    BOOL gap_changed=cfg.safe!=next.safe||cfg.safe_y!=next.safe_y||cfg.gap_percent!=next.gap_percent;
    if(cfg.idle_fade!=next.idle_fade||cfg.idle_delay!=next.idle_delay||cfg.idle_duration!=next.idle_duration) idle_reset=TRUE;
    cfg=next;sync_ring_fields();sync_sliders();queue_save();
    runtime_error[0]=0;move_failed=FALSE;
    if(rebuild&&!rebuild_layers()) {
        report_runtime(L"Could not create overlay surfaces",GetLastError());
        (void)stop_mode();goto finish;
    }
    if(gap_changed&&!rebuild&&configured) { POINT p;if(GetCursorPos(&p)&&!move_layers(p)) move_failed=TRUE; }
    if(!raw_input(visible&&(cfg.left||cfg.right))) {
        report_runtime(L"Could not register mouse click input",GetLastError());
        (void)stop_mode();goto finish;
    }
    if(restart&&!start_mode()) { (void)raw_input(FALSE);goto finish; }
    if(cfg.trail_length) cr_trail_limit(&trail,cfg.trail_length);
finish:
    if(rebuild||restart||!active) { show_layers(visible&&active&&configured);if(visible&&active&&configured) raise_overlay(); }
    applying=FALSE;display_status();return TRUE;
}
static void queue_edit(void) {
    edit_pending=TRUE;
    if(!SetTimer(panel,T_EDIT,180,NULL)) (void)commit_controls(FALSE);
}
static void finish_edit(void) {
    if(!settings_ready||applying||writing_controls||exiting) return;
    if(edit_pending||input_invalid) {
        if(!commit_controls(FALSE)) {
            /* Incomplete or invalid text never becomes a saved setting.
               Restore last valid values on focus loss/close. */
            fill_controls(cfg);input_invalid=FALSE;display_status();
        }
    }
}
static void display_status(void) {
    LARGE_INTEGER q;WCHAR text[512];
    if(modern&&active&&status()!=1) {
        active=FALSE;show_layers(FALSE);clear_effects();(void)raw_input(FALSE);
        report_runtime(L"Scheduler stopped",(DWORD)last_error());
    }
    const WCHAR *note=input_invalid?L"Invalid or incomplete input; keeping last valid values.":
        save_failed?L"Could not save settings; retry on next change or Exit.":
        save_pending?L"Saving settings...":L"Changes saved automatically. Rates are not display FPS.";
    if(runtime_error[0]) swprintf(text,512,L"%ls\r\n%ls",runtime_error,note);
    else if(!active) swprintf(text,512,L"Stopped. Select a scheduler or Retry.\r\n%ls",note);
    else {
        if(!QueryPerformanceCounter(&q)) return;
        double secs=qpc_ms(q)/1000.0;if(secs<=0) secs=0.001;
        swprintf(text,512,L"%ls | target %ld Hz | callbacks %.1f/s | moves %.1f/s\r\nWorst gap %.2f ms | skipped %lu%ls\r\n%ls",
            modern?L"High-resolution":L"Legacy",hz,(double)ticks/secs,(double)moves/secs,worst_ms,
            modern?(unsigned long)(DWORD)skipped():0UL,move_failed?L" | RENDER ERROR":L"",note);
    }
    SetWindowTextW(status_label,text);
    EnableWindow(retry_button,!active||!configured||runtime_error[0]||move_failed);
}
static HWND control(const WCHAR *cl,const WCHAR *txt,DWORD style,int x,int y,int w,int h,int id) {
    HWND c=CreateWindowExW(0,cl,txt,WS_CHILD|WS_VISIBLE|style,x,y,w,h,panel,(HMENU)(INT_PTR)id,GetModuleHandleW(NULL),NULL);
    if(c) SendMessageW(c,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),TRUE);
    return c;
}
static HWND page_control(int page,const WCHAR *cl,const WCHAR *txt,DWORD style,int x,int y,int w,int h,int id) {
    if(page_counts[page]>=PAGE_CAP) return NULL;
    HWND c=control(cl,txt,style,x,y,w,h,id);
    if(c) pages[page][page_counts[page]++]=c;
    return c;
}
static void switch_page(int page) {
    current_page=page;
    for(int i=0;i<PAGE_COUNT;++i) for(int j=0;j<page_counts[i];++j) ShowWindow(pages[i][j],i==page?SW_SHOW:SW_HIDE);
}
static HWND make_slider(int page,int x,int y,int id,int lo,int hi) {
    HWND c=page_control(page,TRACKBAR_CLASSW,L"",TBS_HORZ|TBS_NOTICKS|WS_TABSTOP,x,y,194,30,id);
    if(c) { SendMessageW(c,TBM_SETRANGE,TRUE,MAKELPARAM(lo,hi));
        SendMessageW(c,TBM_SETLINESIZE,0,1);SendMessageW(c,TBM_SETPAGESIZE,0,(hi-lo)/10+1); }
    return c;
}
static BOOL create_fields(void) {
    int rows[PAGE_COUNT][2]={{0}};
    for(size_t i=0;i<CR_FIELDS;++i) {
        const CrField *f=&cr_fields[i];int page=f->page,col=0;
        if(page==PAGE_COUNT) continue;
        if((page==0&&i>=field_index(offsetof(CrSettings,cross)))||(page==1&&i>=field_index(offsetof(CrSettings,right)))) col=1;
        int x=12+col*480,y=102+rows[page][col]++*33;
        HWND c;
        if(f->type==CR_BOOL) c=page_control(page,L"BUTTON",f->label,BS_AUTOCHECKBOX|WS_TABSTOP,x,y,465,26,ID_FIELD+(int)i);
        else {
            if(!page_control(page,L"STATIC",f->label,0,x,y+3,205,24,0)) return FALSE;
            c=page_control(page,L"EDIT",L"",WS_BORDER|WS_TABSTOP|(f->type==CR_NUM?ES_NUMBER:ES_UPPERCASE),x+205,y,65,25,ID_FIELD+(int)i);
            if(c) SendMessageW(c,EM_SETLIMITTEXT,f->type==CR_NUM?5:6,0);
            if(f->type==CR_COLOR) {
                if(!page_control(page,L"BUTTON",L"...",BS_PUSHBUTTON|WS_TABSTOP,x+275,y,34,25,ID_COLOR+(int)i)) return FALSE;
            } else {
                field_sliders[i]=make_slider(page,x+275,y,ID_SLIDER+(int)i,f->lo,f->hi);
                if(!field_sliders[i]) return FALSE;
            }
        }
        if(!c) return FALSE;
        field_controls[i]=c;
    }
    int y=102+rows[0][0]*33;
    if(!page_control(0,L"STATIC",L"Ring thickness (px)",0,12,y+3,205,24,0)) return FALSE;
    thick_edit=page_control(0,L"EDIT",L"40.0",WS_BORDER|WS_TABSTOP,217,y,65,25,ID_THICK);
    thick_slider=make_slider(0,287,y,ID_THICK_SLIDER,2,512);
    if(!thick_edit||!thick_slider) return FALSE;
    SendMessageW(thick_edit,EM_SETLIMITTEXT,5,0);
    if(!page_control(0,L"STATIC",L"Thickness and diameters stay linked.\r\nGap uses pixels or % of remaining space per arm; capped at half.\r\nTransparency: 0 = opaque, 100 = invisible.",0,12,320,465,72,0)) return FALSE;
    if(!page_control(1,L"STATIC",L"Circles stay at the click location and fade linearly. Very short fades may not be visible.",0,12,250,940,40,0)) return FALSE;
    if(!page_control(2,L"STATIC",L"Hold keeps each segment visible before fading; max path caps distance (0 = Auto).\r\nPerformance limits can shorten the trail. It fades even when stopped.",0,12,360,940,50,0)) return FALSE;
    if(!page_control(3,L"STATIC",L"Only selected, currently held modifiers appear beside the ring.\r\nBadge scale changes text and badge dimensions. No keyboard hook or keystroke history.",0,12,310,940,50,0)) return FALSE;
    if(!page_control(4,L"STATIC",L"Tray icon: double-click to reopen settings; right-click for menu.\r\nIdle fade is optional. Mouse movement restores visibility; enabled click effects also wake it.\r\nExit always quits. Settings save automatically; no startup entry is created.",0,12,300,940,80,0)) return FALSE;
    return TRUE;
}
static void toggle_visible(void) {
    finish_edit();persist_now();
    visible=!visible;had_position=FALSE;idle_reset=TRUE;clear_effects();
    if(visible&&configured&&active) { POINT p;if(GetCursorPos(&p)) (void)move_layers(p); }
    show_layers(visible&&active);if(visible&&active) raise_overlay();SetWindowTextW(hide_button,visible?L"Hide overlay":L"Show overlay");
    if(!raw_input(visible&&active&&configured&&(cfg.left||cfg.right))) move_failed=TRUE;
}
static NOTIFYICONDATAW tray_data(HWND w) {
    NOTIFYICONDATAW n={0};n.cbSize=sizeof(n);n.hWnd=w;n.uID=TRAY_ICON_ID;
    n.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;n.uCallbackMessage=WM_TRAY;
    n.hIcon=LoadIconW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(1));
    wcscpy(n.szTip,L"CursorRift");return n;
}
static void tray_add(HWND w) {
    NOTIFYICONDATAW n=tray_data(w);
    tray_added=Shell_NotifyIconW(NIM_ADD,&n);
    /* Keep the legacy callback layout: lParam is the notification message. */
    if(tray_added) { n.uVersion=NOTIFYICON_VERSION; (void)Shell_NotifyIconW(NIM_SETVERSION,&n); }
}
static void tray_remove(HWND w) {
    if(tray_added) { NOTIFYICONDATAW n=tray_data(w);(void)Shell_NotifyIconW(NIM_DELETE,&n); }
    tray_added=FALSE;
}
static void open_panel(HWND w) {
    tray_hidden=FALSE;ShowWindow(w,SW_RESTORE);ShowWindow(w,SW_SHOW);(void)SetForegroundWindow(w);
}
static void hide_to_tray(HWND w) {
    finish_edit();persist_now();
    if(tray_added) { tray_hidden=TRUE;ShowWindow(w,SW_HIDE); }
    else { tray_hidden=FALSE;ShowWindow(w,SW_MINIMIZE); }
}
static void exit_app(HWND w) {
    if(exiting||applying) return;
    finish_edit();persist_now();exiting=TRUE;
    if(stop_mode()) DestroyWindow(w);
    else { exiting=FALSE;report_runtime(L"Worker did not stop",(DWORD)last_error());open_panel(w);display_status(); }
}
static void tray_menu(HWND w) {
    POINT p;HMENU menu=CreatePopupMenu();if(!menu) return;
    if(!GetCursorPos(&p)) { DestroyMenu(menu);return; }
    AppendMenuW(menu,MF_STRING,ID_TRAY_OPEN,L"Open settings");
    AppendMenuW(menu,MF_STRING,ID_HIDE,visible?L"Hide overlay":L"Show overlay");
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);AppendMenuW(menu,MF_STRING,ID_EXIT,L"Exit");
    SetMenuDefaultItem(menu,ID_TRAY_OPEN,FALSE);
    (void)SetForegroundWindow(w);
    UINT choice=(UINT)TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,p.x,p.y,0,w,NULL);
    DestroyMenu(menu);(void)PostMessageW(w,WM_NULL,0,0);
    if(choice==ID_TRAY_OPEN) open_panel(w);
    else if(choice==ID_HIDE) toggle_visible();
    else if(choice==ID_EXIT) exit_app(w);
}
static LRESULT CALLBACK panel_proc(HWND w,UINT m,WPARAM a,LPARAM b) {
    if(taskbar_created&&m==taskbar_created&&settings_ready&&!exiting) {
        tray_added=FALSE;tray_add(w);
        if(!tray_added&&tray_hidden) open_panel(w);
        if(visible&&active) raise_overlay();
        return 0;
    }
    switch(m) {
    case WM_COMMAND: {
        int id=LOWORD(a),code=HIWORD(a);
        if(!settings_ready||writing_controls||applying||exiting) break;
        if(id==ID_RETRY&&code==BN_CLICKED) { (void)commit_controls(TRUE);return 0; }
        if(id==ID_HIDE&&code==BN_CLICKED) { toggle_visible();return 0; }
        if(id==ID_DEFAULTS&&code==BN_CLICKED) { fill_controls(cr_defaults());(void)commit_controls(FALSE);return 0; }
        if(id==ID_EXIT&&code==BN_CLICKED) { exit_app(w);return 0; }
        if(id>=ID_PAGE&&id<ID_PAGE+PAGE_COUNT&&code==BN_CLICKED) { finish_edit();switch_page(id-ID_PAGE);return 0; }
        if(id>=ID_COLOR&&id<ID_COLOR+(int)CR_FIELDS&&code==BN_CLICKED) { choose_color((size_t)(id-ID_COLOR));(void)commit_controls(FALSE);return 0; }
        if((id==ID_MODE||id==ID_RATE)&&code==CBN_SELCHANGE) { (void)commit_controls(FALSE);return 0; }
        if(id==ID_THICK||(id>=ID_FIELD&&id<ID_FIELD+(int)CR_FIELDS)) {
            if(id!=ID_THICK&&cr_fields[id-ID_FIELD].type==CR_BOOL&&code==BN_CLICKED) {
                if((size_t)(id-ID_FIELD)==field_index(offsetof(CrSettings,gap_percent))) change_gap_mode();
                if((size_t)(id-ID_FIELD)==field_index(offsetof(CrSettings,gap_link))) link_gap(field_index(offsetof(CrSettings,safe)));
                sync_sliders();(void)commit_controls(FALSE);return 0;
            }
            if(code==EN_CHANGE) {
                if(id==ID_THICK) thickness_authoritative=TRUE;
                else if(id==ID_FIELD+(int)field_index(offsetof(CrSettings,outer))||id==ID_FIELD+(int)field_index(offsetof(CrSettings,inner))) {
                    thickness_authoritative=FALSE;update_thickness();
                }
                if(id!=ID_THICK) link_gap((size_t)(id-ID_FIELD));
                sync_sliders();queue_edit();return 0;
            }
            if(code==EN_KILLFOCUS) { finish_edit();return 0; }
        }
        break;
    }
    case WM_HSCROLL:
        if(settings_ready&&!writing_controls&&!applying&&!exiting&&b) {
            HWND slider=(HWND)b;BOOL handled=FALSE;
            writing_controls=TRUE;
            if(slider==thick_slider) {
                int v=(int)SendMessageW(slider,TBM_GETPOS,0,0);WCHAR text[32];
                swprintf(text,32,L"%.1f",v/2.0);SetWindowTextW(thick_edit,text);
                thickness_authoritative=TRUE;handled=TRUE;
            } else for(size_t i=0;i<CR_FIELDS;++i) if(slider==field_sliders[i]) {
                int v=(int)SendMessageW(slider,TBM_GETPOS,0,0);set_number(field_controls[i],v);
                if(i==field_index(offsetof(CrSettings,outer))) {
                    int inner;if(!read_number(FIELD(inner),0,510,&inner)) inner=cfg.inner;
                    if(inner>v-2) set_number(FIELD(inner),v-2);
                    thickness_authoritative=FALSE;update_thickness();
                } else if(i==field_index(offsetof(CrSettings,inner))) {
                    thickness_authoritative=FALSE;update_thickness();
                }
                link_gap(i);handled=TRUE;break;
            }
            writing_controls=FALSE;
            if(handled) {
                sync_sliders();
                if(LOWORD(a)==TB_THUMBTRACK) {
                    if(!edit_pending) { edit_pending=TRUE;if(!SetTimer(panel,T_EDIT,40,NULL)) (void)commit_controls(FALSE); }
                } else (void)commit_controls(FALSE);
                return 0;
            }
        }
        break;
    case WM_TRAY:
        if(!settings_ready||exiting||applying||(UINT)a!=TRAY_ICON_ID) return 0;
        if(b==WM_LBUTTONDBLCLK||b==NIN_SELECT||b==NIN_KEYSELECT) open_panel(w);
        else if(b==WM_RBUTTONUP||b==WM_CONTEXTMENU) tray_menu(w);
        return 0;
    case WM_SIZE:
        if(a==SIZE_MINIMIZED&&settings_ready&&!exiting&&!applying) {
            if(cfg.minimize_to_tray&&tray_added) hide_to_tray(w);
            else { finish_edit();persist_now(); }
        }
        break;
    case WM_INPUT: handle_raw(b);return DefWindowProcW(w,m,a,b);
    case WM_TIMER:
        if(a==T_LEGACY&&!modern) tick();
        if(a==T_STATUS) display_status();
        if(a==T_EDIT&&edit_pending) (void)commit_controls(FALSE);
        if(a==T_SAVE) { persist_now();display_status(); }
        return 0;
    case WM_DISPLAYCHANGE:
        if(active&&configured) { if(!rebuild_layers()) { move_failed=TRUE;show_layers(FALSE); } else { show_layers(visible);if(visible) raise_overlay(); } }
        return 0;
    case WM_CLOSE:
        if(exiting||applying) return 0;
        if(settings_ready&&cfg.close_to_tray&&tray_added) hide_to_tray(w);
        else exit_app(w);
        return 0;
    case WM_QUERYENDSESSION: finish_edit();persist_now();return TRUE;
    case WM_ENDSESSION: if(a) exit_app(w);return 0;
    case WM_DESTROY:
        tray_remove(w);KillTimer(w,T_STATUS);KillTimer(w,T_EDIT);KillTimer(w,T_SAVE);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,m,a,b);
}
static LRESULT CALLBACK halo_proc(HWND w,UINT m,WPARAM a,LPARAM b) {
    if(m==WM_NCHITTEST) return HTTRANSPARENT;
    if(m==WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(w,m,a,b);
}
static HWND create_layer(HINSTANCE inst) {
    return CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,
        L"CursorRiftLayer",L"",WS_POPUP,0,0,1,1,NULL,NULL,inst,NULL);
}
#define LOAD(fn,name) do { FARPROC p=GetProcAddress(dll,name);if(!p) goto bad_dll; \
    _Static_assert(sizeof(fn)==sizeof(p),"function pointer size");memcpy(&(fn),&p,sizeof(p)); } while(0)
int WINAPI WinMain(HINSTANCE inst,HINSTANCE prev,LPSTR cmd,int show) {
    WNDCLASSW wc={0};MSG msg;int rc=1;WCHAR path[MAX_PATH],*slash;
    (void)prev;(void)cmd;(void)show;
    SetProcessDPIAware();
    INITCOMMONCONTROLSEX icc={sizeof(icc),ICC_BAR_CLASSES};
    if(!InitCommonControlsEx(&icc)) return 1;
    taskbar_created=RegisterWindowMessageW(L"TaskbarCreated");
    if(!QueryPerformanceFrequency(&freq)||freq.QuadPart<=0) return 1;
    DWORD len=GetModuleFileNameW(NULL,path,MAX_PATH);
    if(!len||len>=MAX_PATH||!(slash=wcsrchr(path,L'\\'))||(size_t)(slash-path)+17>=MAX_PATH) return 1;
    wcscpy(slash+1,L"highrefresh.dll");
    dll=LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!dll) goto bad_dll;
    LOAD(start,"HS_Start");LOAD(stop,"HS_Stop");LOAD(status,"HS_Status");LOAD(last_error,"HS_LastError");LOAD(skipped,"HS_Skipped");
    wc.hInstance=inst;wc.lpfnWndProc=panel_proc;wc.lpszClassName=L"CursorRiftPanel";
    wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));wc.hCursor=LoadCursorW(NULL,MAKEINTRESOURCEW(32512));wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
    if(!RegisterClassW(&wc)) goto done;
    wc.lpfnWndProc=halo_proc;wc.lpszClassName=L"CursorRiftLayer";wc.hbrBackground=NULL;
    if(!RegisterClassW(&wc)) goto done;
    panel=CreateWindowExW(0,L"CursorRiftPanel",L"CursorRift " CR_VERSION_WSTR,WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,
        CW_USEDEFAULT,CW_USEDEFAULT,990,650,NULL,NULL,inst,NULL);
    if(!panel) goto done;
    if(!(trail_window=create_layer(inst))) goto done;
    for(int i=0;i<LAYER_COUNT;++i) if(!(layers[i]=create_layer(inst))) goto done;
    for(int i=0;i<MOD_COUNT;++i) if(!(badges[i]=create_layer(inst))) goto done;
    for(int i=0;i<CR_CLICK_CAP;++i) if(!(click_windows[i]=create_layer(inst))) goto done;
    mode_box=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,12,12,240,200,ID_MODE);
    rate_box=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,262,12,95,250,ID_RATE);
    retry_button=control(L"BUTTON",L"Retry",BS_PUSHBUTTON|WS_TABSTOP,367,10,100,27,ID_RETRY);
    hide_button=control(L"BUTTON",L"Hide overlay",BS_PUSHBUTTON|WS_TABSTOP,475,10,100,27,ID_HIDE);
    HWND defaults_button=control(L"BUTTON",L"Defaults",BS_PUSHBUTTON|WS_TABSTOP,583,10,70,27,ID_DEFAULTS);
    HWND exit_button=control(L"BUTTON",L"Exit",BS_PUSHBUTTON|WS_TABSTOP,661,10,65,27,ID_EXIT);
    const WCHAR *page_text[]={L"Ring & crosshair",L"Click circles",L"Mouse trail",L"Modifiers",L"Behavior"};
    for(int i=0;i<PAGE_COUNT;++i) if(!control(L"BUTTON",page_text[i],BS_PUSHBUTTON|WS_TABSTOP,12+i*143,55,135,30,ID_PAGE+i)) goto done;
    status_label=control(L"STATIC",L"Stopped",SS_LEFT,12,547,940,64,0);
    if(!mode_box||!rate_box||!retry_button||!hide_button||!defaults_button||!exit_button||!status_label||!create_fields()) goto done;
    SendMessageW(mode_box,CB_ADDSTRING,0,(LPARAM)L"Legacy SetTimer");SendMessageW(mode_box,CB_ADDSTRING,0,(LPARAM)L"High-resolution waitable timer");
    for(size_t i=0;i<CR_RATE_COUNT;++i) { WCHAR t[32];swprintf(t,32,L"%d Hz",cr_rates[i]);SendMessageW(rate_box,CB_ADDSTRING,0,(LPARAM)t); }
    load_settings();fill_controls(cfg);switch_page(0);
    if(!SetTimer(panel,T_STATUS,1000,NULL)) goto done;
    settings_ready=TRUE;tray_add(panel);
    ShowWindow(panel,SW_SHOW);(void)commit_controls(TRUE);
    while((rc=GetMessageW(&msg,NULL,0,0))>0) {
        if(!(msg.message>=WM_KEYFIRST&&msg.message<=WM_KEYLAST&&
            (msg.hwnd==panel||IsChild(panel,msg.hwnd))&&IsDialogMessageW(panel,&msg))) {
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
    }
    rc=rc<0?1:0;goto done;
bad_dll:
    error_box(L"Could not load highrefresh.dll or required exports",GetLastError());
done:
    if(dll&&status&&stop&&status()!=0&&!stop()) return 1;
    if(panel&&IsWindow(panel)) (void)raw_input(FALSE);
    surface_free(&trail_surface);for(int i=0;i<2;++i) surface_free(&click_surfaces[i]);
    for(int i=0;i<LAYER_COUNT;++i) surface_free(&layer_surfaces[i]);
    for(int i=0;i<MOD_COUNT;++i) surface_free(&badge_surfaces[i]);
    for(int i=0;i<CR_CLICK_CAP;++i) if(click_windows[i]) DestroyWindow(click_windows[i]);
    for(int i=0;i<MOD_COUNT;++i) if(badges[i]) DestroyWindow(badges[i]);
    for(int i=0;i<LAYER_COUNT;++i) if(layers[i]) DestroyWindow(layers[i]);
    if(trail_window) DestroyWindow(trail_window);
    if(panel&&IsWindow(panel)) DestroyWindow(panel);
    if(dll) FreeLibrary(dll);
    return rc;
}
