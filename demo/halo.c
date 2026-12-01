#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <commdlg.h>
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
#define ID_APPLY 103
#define ID_HIDE 104
#define ID_EXIT 105
#define ID_DEFAULTS 106
#define ID_PAGE 120
#define ID_FIELD 200
#define ID_COLOR 300
#define ID_THICK 400
#define T_LEGACY 1
#define T_STATUS 2
#define MOD_COUNT 4
#define PAGE_COUNT 4
#define PAGE_CAP 48
static HWND panel,layers[LAYER_COUNT],badges[MOD_COUNT],trail_window,click_windows[CR_CLICK_CAP];
static HWND mode_box,rate_box,status_label,hide_button,thick_edit,field_controls[CR_FIELDS];
static HWND pages[PAGE_COUNT][PAGE_CAP];
static int page_counts[PAGE_COUNT],current_page;
static BOOL writing_controls,thickness_authoritative;
static CrSettings cfg;
static int vw,vh;
static BOOL configured,raw_registered;
static HMODULE dll;
static LONG (WINAPI *start)(LONG,HS_CALLBACK);
static LONG (WINAPI *stop)(void),(WINAPI *status)(void),(WINAPI *last_error)(void),(WINAPI *skipped)(void);
static BOOL modern,active,visible=TRUE,had_position,move_failed;
static POINT previous;
static LARGE_INTEGER freq,epoch,last_tick;
static uint64_t ticks,moves;
static double worst_ms;
static const LONG rates[]={10,60,100,120,144,165,240,360,500};
static LONG hz=144;
static const WCHAR *const mod_text[]={L"Ctrl",L"Win",L"Shift",L"Alt"};
static BOOL mod_shown[MOD_COUNT];
static const WCHAR settings_key[]=L"Software\\CursorRift\\Settings";
static COLORREF custom_colors[16];

typedef struct { HDC dc; HBITMAP bitmap; HGDIOBJ old; uint32_t *pixels; int w,h; } Surface;
typedef struct { BOOL active; int side; POINT p; double birth; } Click;
static Surface trail_surface,click_surfaces[2];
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
    return cfg.cross&&cfg.cross_trans<100;
}
static void show_layers(BOOL show) {
    for(int i=0;i<LAYER_COUNT;++i) if(layers[i])
        ShowWindow(layers[i],show&&configured&&layer_enabled(i)?SW_SHOWNOACTIVATE:SW_HIDE);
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
        for(int y=0;y<r.h;++y) for(int x=0;x<r.w;++x) {
            int along=i==LEFT_ARM?x:i==RIGHT_ARM?r.w-1-x:i==TOP_ARM?y:r.h-1-y;
            int across=(i==LEFT_ARM||i==RIGHT_ARM)?y:x;
            s.pixels[(size_t)y*r.w+x]=cfg.arrows&&cr_arrow_cut(along,across,cfg.line)?0:color;
        }
    }
    ok=upload(layers[i],&s,r,255);surface_free(&s);return ok;
}
static BOOL move_layers(POINT p) {
    OverlayRect r[LAYER_COUNT];int count=0;
    for(int i=0;i<LAYER_COUNT;++i) if(layer_enabled(i)) ++count;
    if(!count) return TRUE;
    overlay_geometry(r,p.x,p.y,vw,vh,cr_gap(cfg.outer,cfg.safe),cfg.line,cfg.outer);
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
    surface_free(&s);return ok;
}
static void update_badges(POINT p,BOOL moved) {
    for(int i=0;i<MOD_COUNT;++i) {
        BOOL show=mod_enabled(i)&&mod_pressed(i);
        if(show) {
            if(moved||!mod_shown[i]) {
                OverlayRect r=badge_rect(i,p);
                if(!SetWindowPos(badges[i],NULL,r.x,r.y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE)) move_failed=TRUE;
            }
            if(!mod_shown[i]) ShowWindow(badges[i],SW_SHOWNOACTIVATE);
        } else if(mod_shown[i]) ShowWindow(badges[i],SW_HIDE);
        mod_shown[i]=show;
    }
}
static BOOL rebuild_layers(void) {
    POINT p;OverlayRect r[LAYER_COUNT];
    show_layers(FALSE);clear_effects();configured=FALSE;
    vw=GetSystemMetrics(SM_CXVIRTUALSCREEN);vh=GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if(vw<1||vh<1||vw>32768||vh>32768||!GetCursorPos(&p)) return FALSE;
    overlay_geometry(r,p.x,p.y,vw,vh,cr_gap(cfg.outer,cfg.safe),cfg.line,cfg.outer);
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
    cr_trail_prune(&trail,now,cfg.trail_fade);
    if(moved) {
        if(!trail.count&&had_position) cr_trail_add(&trail,previous.x,previous.y,now);
        cr_trail_add(&trail,p.x,p.y,now);
    }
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
        cr_capsule(trail_surface.pixels,trail_surface.w,r.w,r.h,a,b,now,cfg.trail_fade,cfg.trail_width,(unsigned)cfg.trail_rgb,alpha);
    }
    if(!upload(trail_window,&trail_surface,r,255)) { move_failed=TRUE;return; }
    if(!trail_shown) { ShowWindow(trail_window,SW_SHOWNOACTIVATE);trail_shown=TRUE;
        if(layer_enabled(RING)) (void)SetWindowPos(trail_window,layers[RING],0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE); }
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
    if(draw_click(i,255)) ShowWindow(click_windows[i],SW_SHOWNOACTIVATE);
    else { clicks[i].active=FALSE;ShowWindow(click_windows[i],SW_HIDE);move_failed=TRUE; }
}
static void update_clicks(double now) {
    for(int i=0;i<CR_CLICK_CAP;++i) if(clicks[i].active) {
        unsigned a=cr_fade(now-clicks[i].birth,clicks[i].side?cfg.right_fade:cfg.left_fade,255);
        if(!a) { clicks[i].active=FALSE;ShowWindow(click_windows[i],SW_HIDE); }
        else if(!draw_click(i,a)) { move_failed=TRUE;clicks[i].active=FALSE;ShowWindow(click_windows[i],SW_HIDE); }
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
    double now=qpc_ms(q);
    if(flags&RI_MOUSE_LEFT_BUTTON_DOWN) add_click(0,p,now);
    if(flags&RI_MOUSE_RIGHT_BUTTON_DOWN) add_click(1,p,now);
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
    update_trail(p,moved,now);update_clicks(now);update_badges(p,moved);
    if(moved) {
        if(move_layers(p)) { previous=p;had_position=TRUE;++moves; }
        else move_failed=TRUE;
    }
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
    if(n<=0||n>4) return FALSE;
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
    BOOL old=writing_controls;writing_controls=TRUE;SetWindowTextW(thick_edit,text);writing_controls=old;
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
static void fill_controls(CrSettings s) {
    writing_controls=TRUE;
    for(size_t i=0;i<CR_FIELDS;++i) {
        const CrField *f=&cr_fields[i];int v=*cr_value(&s,f);WCHAR text[32];
        if(f->page==4) continue;
        if(f->type==CR_BOOL) SendMessageW(field_controls[i],BM_SETCHECK,v?BST_CHECKED:BST_UNCHECKED,0);
        else { if(f->type==CR_COLOR) swprintf(text,32,L"%06X",(unsigned)v);else swprintf(text,32,L"%d",v);SetWindowTextW(field_controls[i],text); }
    }
    SendMessageW(mode_box,CB_SETCURSEL,s.mode,0);SendMessageW(rate_box,CB_SETCURSEL,s.rate,0);
    update_thickness();thickness_authoritative=FALSE;writing_controls=FALSE;
}
static BOOL read_controls(CrSettings *s) {
    *s=cfg;
    for(size_t i=0;i<CR_FIELDS;++i) {
        const CrField *f=&cr_fields[i];int *v=cr_value(s,f);
        if(f->page==4) continue;
        if(f->type==CR_BOOL) *v=SendMessageW(field_controls[i],BM_GETCHECK,0,0)==BST_CHECKED;
        else if(f->type==CR_COLOR) { if(!read_color(field_controls[i],v)) return FALSE; }
        else if(f->offset==offsetof(CrSettings,inner)&&thickness_authoritative) continue;
        else if(!read_number(field_controls[i],f->lo,f->hi,v)) return FALSE;
    }
    if(thickness_authoritative&&!read_thickness(s->outer,&s->inner)) return FALSE;
    s->mode=(int)SendMessageW(mode_box,CB_GETCURSEL,0,0);s->rate=(int)SendMessageW(rate_box,CB_GETCURSEL,0,0);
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
static void apply(void) {
    CrSettings next;
    if(!read_controls(&next)) { MessageBoxW(panel,L"Check ranges, six-digit RGB values, and ring diameters. Inner diameter must be at least 2 px smaller than outer. Thickness accepts whole or half pixels.",L"CursorRift settings",MB_OK|MB_ICONWARNING);return; }
    if(!stop_mode()) return;
    cfg=next;fill_controls(cfg);modern=cfg.mode!=0;hz=rates[cfg.rate];
    if(!rebuild_layers()) { error_box(L"Could not create overlay surfaces",GetLastError());return; }
    if(!raw_input(cfg.left||cfg.right)) { error_box(L"Could not register mouse click input. Disable click circles and retry.",GetLastError());return; }
    ticks=moves=0;worst_ms=0;move_failed=FALSE;had_position=FALSE;
    if(!QueryPerformanceCounter(&epoch)) { (void)raw_input(FALSE);return; }
    if(modern) {
        if(!start(hz,tick)) { DWORD e=(DWORD)last_error();(void)raw_input(FALSE);error_box(L"High-resolution scheduler failed. Select Legacy to retry; no silent fallback.",e);return; }
    } else if(!SetTimer(panel,T_LEGACY,(UINT)((1000+hz/2)/hz),NULL)) {
        DWORD e=GetLastError();(void)raw_input(FALSE);error_box(L"SetTimer failed",e);return;
    }
    active=TRUE;show_layers(visible);
    if(!save_settings()) MessageBoxW(panel,L"Settings are active, but could not be saved.",L"CursorRift",MB_OK|MB_ICONWARNING);
}
static void display_status(void) {
    LARGE_INTEGER q;WCHAR text[512];
    if(modern&&active&&status()!=1) {
        active=FALSE;show_layers(FALSE);clear_effects();(void)raw_input(FALSE);
        swprintf(text,512,L"Scheduler stopped with error %ld. Apply to retry.",last_error());
    } else if(!active) swprintf(text,512,L"Stopped. Select a mode and Apply.");
    else {
        if(!QueryPerformanceCounter(&q)) return;
        double secs=qpc_ms(q)/1000.0;if(secs<=0) return;
        swprintf(text,512,L"%ls | target %ld Hz | callbacks %.1f/s | moves %.1f/s\r\nWorst gap %.2f ms | skipped %lu%ls\r\nSince Apply; not display FPS. Move the cursor to test.",modern?L"High-resolution":L"Legacy",hz,(double)ticks/secs,(double)moves/secs,worst_ms,modern?(unsigned long)(DWORD)skipped():0UL,move_failed?L" | RENDER ERROR":L"");
    }
    SetWindowTextW(status_label,text);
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
static BOOL create_fields(void) {
    int rows[PAGE_COUNT][2]={{0}};
    for(size_t i=0;i<CR_FIELDS;++i) {
        const CrField *f=&cr_fields[i];int page=f->page,col=0;
        if(page==4) continue;
        if((page==0&&i>=field_index(offsetof(CrSettings,cross)))||(page==1&&i>=field_index(offsetof(CrSettings,right)))) col=1;
        int x=12+col*357,y=102+rows[page][col]++*33;
        HWND c;
        if(f->type==CR_BOOL) c=page_control(page,L"BUTTON",f->label,BS_AUTOCHECKBOX|WS_TABSTOP,x,y,340,26,ID_FIELD+(int)i);
        else {
            if(!page_control(page,L"STATIC",f->label,0,x,y+3,215,24,0)) return FALSE;
            c=page_control(page,L"EDIT",L"",WS_BORDER|WS_TABSTOP|(f->type==CR_NUM?ES_NUMBER:ES_UPPERCASE),x+215,y,83,25,ID_FIELD+(int)i);
            if(c) SendMessageW(c,EM_SETLIMITTEXT,f->type==CR_NUM?4:6,0);
            if(f->type==CR_COLOR&&!page_control(page,L"BUTTON",L"...",BS_PUSHBUTTON|WS_TABSTOP,x+303,y,34,25,ID_COLOR+(int)i)) return FALSE;
        }
        if(!c) return FALSE;
        field_controls[i]=c;
    }
    int y=102+rows[0][0]*33;
    if(!page_control(0,L"STATIC",L"Ring thickness (px)",0,12,y+3,215,24,0)) return FALSE;
    thick_edit=page_control(0,L"EDIT",L"40.0",WS_BORDER|WS_TABSTOP,227,y,83,25,ID_THICK);
    if(!thick_edit) return FALSE;
    SendMessageW(thick_edit,EM_SETLIMITTEXT,5,0);
    if(!page_control(0,L"STATIC",L"Edit inner diameter or thickness; the last edited value wins.",0,12,335,690,22,0)) return FALSE;
    if(!page_control(0,L"STATIC",L"Transparency: 0 = opaque, 100 = invisible. Arrows are cutouts inside bars.",0,12,360,690,22,0)) return FALSE;
    if(!page_control(1,L"STATIC",L"Circles stay at the click location and fade linearly. Very short fades may not be visible.",0,12,250,690,40,0)) return FALSE;
    if(!page_control(2,L"STATIC",L"Pink by default. Fades by elapsed time, even if the mouse stops.\r\nTrail length is bounded for performance; extreme jumps cut old segments.",0,12,285,690,50,0)) return FALSE;
    if(!page_control(3,L"STATIC",L"Only selected, currently held modifiers appear beside the ring.\r\nNo keyboard hook or keystroke history.",0,12,310,690,50,0)) return FALSE;
    return TRUE;
}
static void toggle_visible(void) {
    visible=!visible;had_position=FALSE;clear_effects();
    if(visible&&configured&&active) { POINT p;if(GetCursorPos(&p)) (void)move_layers(p); }
    show_layers(visible&&active);SetWindowTextW(hide_button,visible?L"Hide overlay":L"Show overlay");
}
static LRESULT CALLBACK panel_proc(HWND w,UINT m,WPARAM a,LPARAM b) {
    switch(m) {
    case WM_COMMAND: {
        int id=LOWORD(a);
        if(id==ID_APPLY) { apply();return 0; }
        if(id==ID_HIDE) { toggle_visible();return 0; }
        if(id==ID_DEFAULTS) { fill_controls(cr_defaults());return 0; }
        if(id==ID_EXIT) { SendMessageW(w,WM_CLOSE,0,0);return 0; }
        if(id>=ID_PAGE&&id<ID_PAGE+PAGE_COUNT) { switch_page(id-ID_PAGE);return 0; }
        if(id>=ID_COLOR&&id<ID_COLOR+(int)CR_FIELDS) { choose_color((size_t)(id-ID_COLOR));return 0; }
        if(!writing_controls&&HIWORD(a)==EN_CHANGE) {
            if(id==ID_THICK) thickness_authoritative=TRUE;
            else if(id==ID_FIELD+(int)field_index(offsetof(CrSettings,outer))||id==ID_FIELD+(int)field_index(offsetof(CrSettings,inner))) {
                thickness_authoritative=FALSE;update_thickness();
            }
        }
        break;
    }
    case WM_INPUT: handle_raw(b);return DefWindowProcW(w,m,a,b);
    case WM_TIMER:
        if(a==T_LEGACY&&!modern) tick();
        if(a==T_STATUS) display_status();
        return 0;
    case WM_DISPLAYCHANGE:
        if(active&&configured) { if(!rebuild_layers()) { move_failed=TRUE;show_layers(FALSE); } else show_layers(visible); }
        return 0;
    case WM_CLOSE: if(stop_mode()) DestroyWindow(w);return 0;
    case WM_DESTROY: KillTimer(w,T_STATUS);PostQuitMessage(0);return 0;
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
        CW_USEDEFAULT,CW_USEDEFAULT,755,526,NULL,NULL,inst,NULL);
    if(!panel) goto done;
    if(!(trail_window=create_layer(inst))) goto done;
    for(int i=0;i<LAYER_COUNT;++i) if(!(layers[i]=create_layer(inst))) goto done;
    for(int i=0;i<MOD_COUNT;++i) if(!(badges[i]=create_layer(inst))) goto done;
    for(int i=0;i<CR_CLICK_CAP;++i) if(!(click_windows[i]=create_layer(inst))) goto done;
    mode_box=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,12,12,240,200,ID_MODE);
    rate_box=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,262,12,95,250,ID_RATE);
    HWND apply_button=control(L"BUTTON",L"Apply / save",BS_PUSHBUTTON|WS_TABSTOP,367,10,100,27,ID_APPLY);
    hide_button=control(L"BUTTON",L"Hide overlay",BS_PUSHBUTTON|WS_TABSTOP,475,10,100,27,ID_HIDE);
    HWND defaults_button=control(L"BUTTON",L"Defaults",BS_PUSHBUTTON|WS_TABSTOP,583,10,70,27,ID_DEFAULTS);
    HWND exit_button=control(L"BUTTON",L"Exit",BS_PUSHBUTTON|WS_TABSTOP,661,10,65,27,ID_EXIT);
    const WCHAR *page_text[]={L"Ring & crosshair",L"Click circles",L"Mouse trail",L"Modifiers"};
    for(int i=0;i<PAGE_COUNT;++i) if(!control(L"BUTTON",page_text[i],BS_PUSHBUTTON|WS_TABSTOP,12+i*179,55,171,30,ID_PAGE+i)) goto done;
    status_label=control(L"STATIC",L"Stopped",SS_LEFT,12,400,715,76,0);
    if(!mode_box||!rate_box||!apply_button||!hide_button||!defaults_button||!exit_button||!status_label||!create_fields()) goto done;
    SendMessageW(mode_box,CB_ADDSTRING,0,(LPARAM)L"Legacy SetTimer");SendMessageW(mode_box,CB_ADDSTRING,0,(LPARAM)L"High-resolution waitable timer");
    for(size_t i=0;i<sizeof(rates)/sizeof(rates[0]);++i) { WCHAR t[32];swprintf(t,32,L"%ld Hz",rates[i]);SendMessageW(rate_box,CB_ADDSTRING,0,(LPARAM)t); }
    load_settings();fill_controls(cfg);switch_page(0);
    if(!SetTimer(panel,T_STATUS,1000,NULL)) goto done;
    ShowWindow(panel,SW_SHOW);apply();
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
    for(int i=0;i<CR_CLICK_CAP;++i) if(click_windows[i]) DestroyWindow(click_windows[i]);
    for(int i=0;i<MOD_COUNT;++i) if(badges[i]) DestroyWindow(badges[i]);
    for(int i=0;i<LAYER_COUNT;++i) if(layers[i]) DestroyWindow(layers[i]);
    if(trail_window) DestroyWindow(trail_window);
    if(panel&&IsWindow(panel)) DestroyWindow(panel);
    if(dll) FreeLibrary(dll);
    return rc;
}
