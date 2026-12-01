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
    int mode,rate;
} CrSettings;
static inline CrSettings cr_defaults(void) {
    return (CrSettings){1,168,88,33,0x00FF00,1,16,5,0,0x00FFFF,0,0,
        1,64,350,0xFF0000,1,64,350,0x0000FF,
        0,6,250,20,0xFF40B4,0,1,1,1,1,14,1,4};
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
 F(cross,"Enable full-screen crosshair",0,1,CR_BOOL,0),F(safe,"Safe zone beyond ring (px)",0,512,CR_NUM,0),
 F(line,"Bar thickness (1-64 px)",1,64,CR_NUM,0),F(cross_trans,"Crosshair transparency (%)",0,100,CR_NUM,0),
 F(cross_rgb,"Crosshair RGB",0,0xFFFFFF,CR_COLOR,0),F(arrows,"Inward chevrons (5+ px bars)",0,1,CR_BOOL,0),F(inside,"Crosshair inside ring opening",0,1,CR_BOOL,0),
 F(left,"Left click circles",0,1,CR_BOOL,1),F(left_size,"Left diameter (8-512 px)",8,512,CR_NUM,1),
 F(left_fade,"Left fade (1-1000 ms)",1,1000,CR_NUM,1),F(left_rgb,"Left click RGB",0,0xFFFFFF,CR_COLOR,1),
 F(right,"Right click circles",0,1,CR_BOOL,1),F(right_size,"Right diameter (8-512 px)",8,512,CR_NUM,1),
 F(right_fade,"Right fade (1-1000 ms)",1,1000,CR_NUM,1),F(right_rgb,"Right click RGB",0,0xFFFFFF,CR_COLOR,1),
 F(trail,"Enable cursor trail",0,1,CR_BOOL,2),F(trail_width,"Trail thickness (1-64 px)",1,64,CR_NUM,2),
 F(trail_fade,"Trail fade (1-1000 ms)",1,1000,CR_NUM,2),F(trail_trans,"Trail transparency (%)",0,100,CR_NUM,2),F(trail_rgb,"Trail RGB",0,0xFFFFFF,CR_COLOR,2),
 F(mods,"Enable modifier indicators",0,1,CR_BOOL,3),F(ctrl,"Ctrl",0,1,CR_BOOL,3),F(win,"Win",0,1,CR_BOOL,3),
 F(shift,"Shift",0,1,CR_BOOL,3),F(alt,"Alt",0,1,CR_BOOL,3),F(mod_size,"Text size (8-48 px)",8,48,CR_NUM,3),
 F(mode,"Scheduler",0,1,CR_NUM,4),F(rate,"Rate index",0,8,CR_NUM,4)
};
#undef F
#define CR_FIELDS (sizeof(cr_fields)/sizeof(cr_fields[0]))
static inline int *cr_value(CrSettings *s,const CrField *f) { return (int *)((char *)s+f->offset); }
static inline int cr_valid_settings(CrSettings s) {
    for(size_t i=0;i<CR_FIELDS;++i) {
        int v=*cr_value(&s,&cr_fields[i]);
        if(v<cr_fields[i].lo || v>cr_fields[i].hi) return 0;
    }
    return s.inner<=s.outer-2;
}
#endif
