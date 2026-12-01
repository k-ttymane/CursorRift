#ifndef CR_EFFECTS_H
#define CR_EFFECTS_H
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include "geometry.h"
#define CR_TRAIL_EDGE 2048
#define CR_TRAIL_CAP 1024
#define CR_CLICK_CAP 16
#define CR_TRAIL_WORK 150000

typedef struct { int x,y; double ms; } CrSample;
typedef struct { CrSample points[CR_TRAIL_CAP]; int count; } CrTrail;
static inline unsigned cr_fade(double age, double duration, unsigned alpha) {
    if (duration <= 0 || age >= duration) return 0;
    if (age <= 0) return alpha;
    return (unsigned)(alpha * (1.0-age/duration)+0.5);
}
static inline unsigned cr_idle_alpha(int enabled,double age,int delay,int duration) {
    return enabled?cr_fade(age-delay,duration,255):255;
}
static inline unsigned cr_scale_alpha(unsigned a,unsigned b) { return (a*b+127u)/255u; }
static inline double cr_coverage(double x) { return x<0?0:x>1?1:x; }
static inline double cr_ring_coverage(double distance, double outer, double inner) {
    double c=outer+0.5-distance;
    if(inner>0 && distance-inner+0.5<c) c=distance-inner+0.5;
    return cr_coverage(c);
}
static inline int cr_inside_cross(int x,int y,int diameter,int inner_diameter,int width,double distance) {
    int center=diameter/2;
    return distance+0.5<=inner_diameter/2.0 &&
        ((x>=center-width/2&&x<center-width/2+width)||
         (y>=center-width/2&&y<center-width/2+width));
}
static inline int cr_gap(int outer, int safe) { return (outer+1)/2+safe; }
/* Chevron mask, contained entirely inside a bar. */
static inline int cr_arrow_cut(int along, int across, int thickness,int stroke) {
    if(thickness<5) return 0;
    int half=thickness/2, period=thickness*4;
    int d=across-half; if(d<0) d=-d;
    int phase=along%period;
    int tip=thickness*2-d;
    int span=stroke?stroke:((thickness>=16)?3:2);
    if(span>thickness) span=thickness;
    return phase>=tip-span+1 && phase<=tip;
}
/* Chevron pixels replace (rather than alpha-compose over) bar pixels,
 * preserving the old transparent cutout behavior at 100% transparency. */
static inline uint32_t cr_bar_pixel(int along,int across,int thickness,int arrows,int stroke,
        uint32_t bar,uint32_t chevron) {
    return arrows&&cr_arrow_cut(along,across,thickness,stroke)?chevron:bar;
}
static inline void cr_trail_prune(CrTrail *t,double now,int fade) {
    int n=0;
    while(n<t->count && now-t->points[n].ms>=fade) ++n;
    if(n) { for(int i=n;i<t->count;++i) t->points[i-n]=t->points[i]; t->count-=n; }
}
static inline void cr_trail_add(CrTrail *t,int x,int y,double now) {
    if(t->count && t->points[t->count-1].x==x && t->points[t->count-1].y==y) return;
    if(t->count==CR_TRAIL_CAP) {
        for(int i=1;i<t->count;++i) t->points[i-1]=t->points[i];
        --t->count;
    }
    t->points[t->count++]=(CrSample){x,y,now};
}
/* Trim the oldest part of the polyline to a cumulative distance budget.
 * Zero means no extra distance limit. Round the clipped endpoint toward the
 * newer point so integer screen coordinates cannot overshoot the budget. */
static inline void cr_trail_limit(CrTrail *t,int length) {
    if(length<=0 || t->count<2) return;
    double remaining=length;
    int i=t->count-1;
    for(;i>0;--i) {
        CrSample a=t->points[i-1],b=t->points[i];
        double dx=(double)a.x-b.x,dy=(double)a.y-b.y;
        double d=sqrt(dx*dx+dy*dy);
        if(d<=remaining) { remaining-=d;continue; }
        if(remaining>0) {
            double u=remaining/d;
            int x=b.x+(int)(dx*u),y=b.y+(int)(dy*u);
            if(x!=b.x||y!=b.y) {
                t->points[i-1]=(CrSample){x,y,b.ms+(a.ms-b.ms)*u};
                --i;
            }
        }
        break;
    }
    if(i>0) { for(int j=i;j<t->count;++j) t->points[j-i]=t->points[j]; t->count-=i; }
}
/* Keep newest connected suffix whose bounding surface fits. Large jumps never
 * allocate a desktop-sized bitmap or draw a line across distant monitors. */
static inline OverlayRect cr_trail_bounds(CrTrail *t,int width) {
    if(!t->count) return (OverlayRect){0,0,0,0};
    int pad=(width+1)/2+2;
    int i=t->count-1, l=t->points[i].x, r=l, top=t->points[i].y, b=top;
    for(--i;i>=0;--i) {
        int x=t->points[i].x,y=t->points[i].y;
        int nl=x<l?x:l,nr=x>r?x:r,nt=y<top?y:top,nb=y>b?y:b;
        if((int64_t)nr-nl+2*pad+1>CR_TRAIL_EDGE || (int64_t)nb-nt+2*pad+1>CR_TRAIL_EDGE) break;
        l=nl;r=nr;top=nt;b=nb;
    }
    ++i;
    if(i) { for(int j=i;j<t->count;++j) t->points[j-i]=t->points[j]; t->count-=i; }
    return (OverlayRect){l-pad,top-pad,r-l+2*pad+1,b-top+2*pad+1};
}
/* Bound the candidate pixels using a narrow band around the dominant axis.
 * Return the conservative cost; skip whole older segments when out of budget. */
static inline unsigned cr_capsule_cost(CrSample a,CrSample b,int width) {
    int dx=b.x-a.x,dy=b.y-a.y;
    if(dx<0) dx=-dx;
    if(dy<0) dy=-dy;
    int major=dx>dy?dx:dy,pad=(width+1)/2+1,band=2*pad+1;
    return (unsigned)(major+2*pad+1)*(unsigned)(2*band+2);
}
static inline void cr_capsule(uint32_t *pixels,int stride,int w,int h,
        CrSample a,CrSample b,double now,int fade,int width,unsigned rgb,unsigned alpha) {
    double radius=width/2.0, dx=(double)b.x-a.x,dy=(double)b.y-a.y, len=dx*dx+dy*dy;
    int pad=(width+1)/2+1,band=2*pad;
    int horizontal=fabs(dx)>=fabs(dy);
    int a_major=horizontal?a.x:a.y,b_major=horizontal?b.x:b.y;
    int a_minor=horizontal?a.y:a.x,b_minor=horizontal?b.y:b.x;
    int major_limit=horizontal?w:h,minor_limit=horizontal?h:w;
    int lo=(a_major<b_major?a_major:b_major)-pad,hi=(a_major>b_major?a_major:b_major)+pad;
    if(lo<0) lo=0;
    if(hi>=major_limit) hi=major_limit-1;
    for(int major=lo;major<=hi;++major) {
        double at=b_major!=a_major?(double)(major-a_major)/(b_major-a_major):0.0;
        if(at<0) at=0;
        if(at>1) at=1;
        int center=(int)floor(a_minor+at*(b_minor-a_minor));
        int lower=center-band,upper=center+band+1;
        if(lower<0) lower=0;
        if(upper>=minor_limit) upper=minor_limit-1;
        for(int minor=lower;minor<=upper;++minor) {
            int x=horizontal?major:minor,y=horizontal?minor:major;
            double u=len>0?((x-a.x)*dx+(y-a.y)*dy)/len:1.0;
            if(u<0) u=0;
            if(u>1) u=1;
            double ex=x-(a.x+u*dx),ey=y-(a.y+u*dy),d2=ex*ex+ey*ey;
            if(d2>=(radius+0.5)*(radius+0.5)) continue;
            double c=cr_coverage(radius+0.5-sqrt(d2));
            unsigned v=(unsigned)(cr_fade(now-(a.ms+u*(b.ms-a.ms)),fade,alpha)*c+0.5);
            uint32_t *p=pixels+(size_t)y*stride+x;
            if(v>(*p>>24)) *p=overlay_pixel(rgb,v);
        }
    }
}
#endif
