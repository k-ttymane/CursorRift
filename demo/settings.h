#ifndef CR_SETTINGS_H
#define CR_SETTINGS_H
#include <stddef.h>
#include <wchar.h>
/* All values are integer pixels, milliseconds, percentages, RGB or booleans.
 * Thickness is derived from outer/inner diameter, not a third independent size. */
typedef struct {
    int ring,outer,inner,ring_trans,ring_rgb;
    int cross,safe,line,cross_trans,cross_rgb,arrows,inside;
    int left,left_size,left_fade,left_rgb,right,right_size,right_fade,right_rgb;
    int trail,trail_width,trail_fade,trail_trans,trail_rgb;
    int mods,ctrl,win,shift,alt,mod_size;
    int mode,rate_hz;
    int trail_length,close_to_tray,minimize_to_tray;
    int safe_y,gap_percent,gap_link,arrow_rgb,arrow_trans;
    int arrow_width,trail_hold,idle_fade,idle_delay,idle_duration;
} CrSettings;
static inline CrSettings cr_defaults(void) {
    return (CrSettings){1,168,88,33,0x00FF00,1,2,5,0,0x00FFFF,0,0,
        1,64,350,0xFF0000,1,64,350,0x0000FF,
        0,6,250,20,0xFF40B4,0,1,1,1,1,14,1,144,0,1,0,2,1,1,0xFFFFFF,100,0,0,0,1500,300};
}
/* Store actual Hz, not a combo index: inserting new rates must not shift old preferences. */
static const int cr_rates[]={10,24,25,30,48,50,60,70,72,75,85,90,100,120,144,160,165,170,175,180,200,240,250,280,300,320,360,380,390,400,480,500,540,600,720,750,800,1000};
#define CR_RATE_COUNT (sizeof(cr_rates)/sizeof(cr_rates[0]))
static inline int cr_rate_index(int hz) {
    for(size_t i=0;i<CR_RATE_COUNT;++i) if(cr_rates[i]==hz) return (int)i;
    return -1;
}
static inline int cr_legacy_rate(int index) {
    static const int old[]={10,60,100,120,144,165,240,360,500};
    return index>=0 && index<(int)(sizeof(old)/sizeof(old[0])) ? old[index] : 144;
}
enum { CR_NUM,CR_BOOL,CR_COLOR };
typedef struct { const wchar_t *key,*label; size_t offset; int lo,hi,type,page; } CrField;
/* Two-stage widening for the member name. */
#define CR_WIDE2(x) L##x
#define CR_WIDE(x) CR_WIDE2(x)
#define F(k,l,lo,hi,t,p) {CR_WIDE(#k),CR_WIDE(l),offsetof(CrSettings,k),lo,hi,t,p}
static const CrField cr_fields[]={
 F(ring,"Enable ring halo",0,1,CR_BOOL,0), F(outer,"Outer diameter (16-512 px)",16,512,CR_NUM,0),
 F(inner,"Inner diameter (0-510 px)",0,510,CR_NUM,0), F(ring_trans,"Ring transparency (%)",0,100,CR_NUM,0),
 F(ring_rgb,"Ring RGB",0,0xFFFFFF,CR_COLOR,0),
 F(cross,"Enable full-screen crosshair",0,1,CR_BOOL,0),F(safe,"Horizontal gap (px / %)",0,16384,CR_NUM,0),
 F(safe_y,"Vertical gap (px / %)",0,16384,CR_NUM,0),F(gap_percent,"Gap as percent (0-50%)",0,1,CR_BOOL,0),F(gap_link,"Link horizontal and vertical",0,1,CR_BOOL,0),
 F(line,"Bar thickness (1-64 px)",1,64,CR_NUM,0),F(cross_trans,"Crosshair transparency (%)",0,100,CR_NUM,0),
 F(cross_rgb,"Crosshair RGB",0,0xFFFFFF,CR_COLOR,0),F(arrows,"Inward chevrons (5+ px bars)",0,1,CR_BOOL,0),F(arrow_rgb,"Chevron RGB",0,0xFFFFFF,CR_COLOR,0),F(arrow_trans,"Chevron transparency (%)",0,100,CR_NUM,0),F(arrow_width,"Chevron width (0 = Auto)",0,32,CR_NUM,0),F(inside,"Crosshair inside ring opening",0,1,CR_BOOL,0),
 F(left,"Left click circles",0,1,CR_BOOL,1),F(left_size,"Left diameter (8-512 px)",8,512,CR_NUM,1),
 F(left_fade,"Left fade (1-1000 ms)",1,1000,CR_NUM,1),F(left_rgb,"Left click RGB",0,0xFFFFFF,CR_COLOR,1),
 F(right,"Right click circles",0,1,CR_BOOL,1),F(right_size,"Right diameter (8-512 px)",8,512,CR_NUM,1),
 F(right_fade,"Right fade (1-1000 ms)",1,1000,CR_NUM,1),F(right_rgb,"Right click RGB",0,0xFFFFFF,CR_COLOR,1),
 F(trail,"Enable cursor trail",0,1,CR_BOOL,2),F(trail_width,"Trail thickness (1-64 px)",1,64,CR_NUM,2),
 F(trail_fade,"Trail fade (1-1000 ms)",1,1000,CR_NUM,2),F(trail_trans,"Trail transparency (%)",0,100,CR_NUM,2),F(trail_rgb,"Trail RGB",0,0xFFFFFF,CR_COLOR,2),
 F(trail_length,"Max path (0 = Auto)",0,8000,CR_NUM,2),
 F(trail_hold,"Hold before fade (ms)",0,5000,CR_NUM,2),
 F(mods,"Enable modifier indicators",0,1,CR_BOOL,3),F(ctrl,"Ctrl",0,1,CR_BOOL,3),F(win,"Win",0,1,CR_BOOL,3),
 F(shift,"Shift",0,1,CR_BOOL,3),F(alt,"Alt",0,1,CR_BOOL,3),F(mod_size,"Badge scale (text px)",8,96,CR_NUM,3),
 F(close_to_tray,"Close button hides to tray",0,1,CR_BOOL,4),
 F(minimize_to_tray,"Minimize button hides to tray",0,1,CR_BOOL,4),
 F(idle_fade,"Fade entire overlay while idle",0,1,CR_BOOL,4),
 F(idle_delay,"Idle delay (ms)",0,30000,CR_NUM,4),F(idle_duration,"Idle fade duration (ms)",1,10000,CR_NUM,4),
 F(mode,"Scheduler",0,1,CR_NUM,5),F(rate_hz,"Target Hz",10,1000,CR_NUM,5)
};
#undef F
#define CR_FIELDS (sizeof(cr_fields)/sizeof(cr_fields[0]))
static inline int *cr_value(CrSettings *s,const CrField *f) { return (int *)((char *)s+f->offset); }
static inline int cr_valid_settings(CrSettings s) {
    for(size_t i=0;i<CR_FIELDS;++i) {
        int v=*cr_value(&s,&cr_fields[i]);
        if(v<cr_fields[i].lo || v>cr_fields[i].hi) return 0;
    }
    return s.inner<=s.outer-2 && cr_rate_index(s.rate_hz)>=0 &&
        (!s.gap_percent || (s.safe<=50 && s.safe_y<=50)) && (!s.gap_link || s.safe==s.safe_y);
}
static inline int cr_settings_equal(CrSettings a,CrSettings b) {
    for(size_t i=0;i<CR_FIELDS;++i) if(*cr_value(&a,&cr_fields[i])!=*cr_value(&b,&cr_fields[i])) return 0;
    return 1;
}
static inline int cr_scheduler_changed(CrSettings a,CrSettings b) {
    return a.mode!=b.mode || a.rate_hz!=b.rate_hz;
}
/* These changes only affect behavior or dynamic rendering; no bitmap rebuild. */
static inline int cr_surfaces_changed(CrSettings a,CrSettings b) {
    for(size_t i=0;i<CR_FIELDS;++i) {
        const CrField *f=&cr_fields[i];size_t o=f->offset;
        if(*cr_value(&a,f)==*cr_value(&b,f)) continue;
        if(f->page>=4 || o==offsetof(CrSettings,trail_length) || o==offsetof(CrSettings,trail_fade) || o==offsetof(CrSettings,trail_hold) ||
           o==offsetof(CrSettings,trail_rgb) || o==offsetof(CrSettings,trail_width) ||
           o==offsetof(CrSettings,safe) || o==offsetof(CrSettings,safe_y) ||
           o==offsetof(CrSettings,gap_percent) || o==offsetof(CrSettings,gap_link) ||
           o==offsetof(CrSettings,left_fade) || o==offsetof(CrSettings,right_fade)) continue;
        if(o==offsetof(CrSettings,trail_trans) && a.trail_trans<100 && b.trail_trans<100) continue;
        return 1;
    }
    return 0;
}
#endif
