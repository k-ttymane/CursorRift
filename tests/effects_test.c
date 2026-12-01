#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../demo/effects.h"
#include "../demo/settings.h"
static unsigned reference(CrSample a,CrSample b,int x,int y,double now,int fade,int width,unsigned alpha) {
    double dx=b.x-a.x,dy=b.y-a.y,len=dx*dx+dy*dy;
    double u=len?((x-a.x)*dx+(y-a.y)*dy)/len:1;
    if(u<0) u=0;
    if(u>1) u=1;
    double ex=x-a.x-u*dx,ey=y-a.y-u*dy;
    return (unsigned)(cr_fade(now-(a.ms+u*(b.ms-a.ms)),fade,alpha)*cr_coverage(width/2.0+0.5-sqrt(ex*ex+ey*ey))+0.5);
}
int main(void) {
    CrSettings s=cr_defaults();assert(cr_valid_settings(s));assert(s.left_rgb==0xff0000&&s.right_rgb==0x0000ff&&s.trail_rgb==0xff40b4);
    s.inner=s.outer;assert(!cr_valid_settings(s));s=cr_defaults();s.left_fade=1000;assert(cr_valid_settings(s));s.left_fade=1001;assert(!cr_valid_settings(s));
    s=cr_defaults();s.line=64;assert(cr_valid_settings(s));s.line=65;assert(!cr_valid_settings(s));
    unsigned idle_cases=0;
    for(int delay=0;delay<=30000;delay+=250) for(int duration=1;duration<=10000;duration+=101) {
        assert(cr_idle_alpha(0,100000,delay,duration)==255);
        assert(cr_idle_alpha(1,0,delay,duration)==255);
        assert(cr_idle_alpha(1,delay,delay,duration)==255);
        assert(cr_idle_alpha(1,delay+duration/2.0,delay,duration)==128);
        assert(cr_idle_alpha(1,delay+duration,delay,duration)==0);
        ++idle_cases;
    }
    for(unsigned a=0;a<=255;++a) for(unsigned b=0;b<=255;++b) {
        unsigned c=cr_scale_alpha(a,b);assert(c<=a&&c<=b);
        assert(cr_scale_alpha(a,255)==a&&cr_scale_alpha(a,0)==0);
    }
    CrTrail held={0};cr_trail_add(&held,0,0,0);cr_trail_add(&held,20,0,100);
    cr_trail_prune(&held,1000-1000,350);assert(held.count==2);
    cr_trail_prune(&held,1350-1000,350);assert(held.count==1);
    cr_trail_prune(&held,1450-1000,350);assert(held.count==0);
    uint32_t hold_pixels[32*32]={0};CrSample point={16,16,0};
    cr_capsule(hold_pixels,32,32,32,point,point,1000-1000,350,6,0xff40b4,255);
    assert(hold_pixels[16*32+16]>>24==255);
    memset(hold_pixels,0,sizeof(hold_pixels));
    cr_capsule(hold_pixels,32,32,32,point,point,1175-1000,350,6,0xff40b4,255);
    assert(hold_pixels[16*32+16]>>24==128);
    printf("PASS: %u idle fade cases, 65536 alpha combinations and trail hold boundaries.\n",idle_cases);
    for(int d=1;d<=1000;++d) {
        assert(cr_fade(-1,d,255)==255&&cr_fade(0,d,255)==255&&cr_fade(d,d,255)==0);
        unsigned prev=255;
        for(int i=0;i<=d;++i) { unsigned v=cr_fade(i,d,255);assert(v<=prev);prev=v; }
    }
    for(int d=16;d<=512;++d) for(int safe=0;safe<=512;++safe) assert(cr_gap(d,safe)>=d/2.0+safe);
    for(int width=1;width<=64;++width) {
        int count=0;for(int x=0;x<width*4;++x) for(int y=0;y<width;++y) count+=cr_arrow_cut(x,y,width,0);
        assert(width>=5?count>0&&count<width*width*4:count==0);
    }
    assert(cr_ring_coverage(0,84,44)==0);assert(cr_ring_coverage(60,84,44)==1);assert(cr_ring_coverage(90,84,44)==0);
    int sizes[]={16,63,168,511,512};
    for(size_t j=0;j<sizeof(sizes)/sizeof(sizes[0]);++j) {
        int diameter=sizes[j],inner=diameter-2;
        for(int y=0;y<diameter;++y) for(int x=0;x<diameter;++x) {
            double dx=x-diameter/2,dy=y-diameter/2,d=sqrt(dx*dx+dy*dy);
            if(cr_inside_cross(x,y,diameter,inner,64,d)) assert(cr_ring_coverage(d,diameter/2.0-0.5,inner/2.0)==0);
            assert(!cr_inside_cross(x,y,diameter,0,64,d));
        }
    }
    CrTrail t={0};for(int i=0;i<2000;++i) cr_trail_add(&t,i,0,i);
    assert(t.count==CR_TRAIL_CAP&&t.points[0].x==2000-CR_TRAIL_CAP);
    cr_trail_prune(&t,2000,100);assert(t.count==99);
    cr_trail_add(&t,5000,-1000,2000);OverlayRect r=cr_trail_bounds(&t,64);assert(t.count==1&&r.w<=CR_TRAIL_EDGE&&r.h<=CR_TRAIL_EDGE);
    cr_trail_prune(&t,3000,1000);assert(!t.count);
    /* Compare band rasterizer to a full brute-force reference for every pixel
       over all directions, widths, endpoint orders and degenerate segments. */
    enum {N=96};uint32_t pixels[N*N];unsigned long comparisons=0;
    int ends[][2]={{10,10},{10,80},{80,10},{80,80},{45,80},{80,45},{10,45},{45,10},{45,45},{70,53},{20,37}};
    int widths[]={1,2,3,5,8,16,31,64};
    for(size_t j=0;j<sizeof(ends)/sizeof(ends[0]);++j) for(size_t k=0;k<sizeof(widths)/sizeof(widths[0]);++k) for(int reverse=0;reverse<2;++reverse) {
        CrSample a={45,45,0},b={ends[j][0],ends[j][1],20};
        if(reverse) {CrSample swap=a;a=b;b=swap;}
        memset(pixels,0,sizeof(pixels));cr_capsule(pixels,N,N,N,a,b,30,100,widths[k],0xff40b4,255);
        for(int y=0;y<N;++y) for(int x=0;x<N;++x) {
            unsigned want=reference(a,b,x,y,30,100,widths[k],255);
            unsigned got=pixels[y*N+x]>>24;
            assert(abs((int)want-(int)got)<=1);++comparisons;
        }
    }
    printf("PASS: fade, ring, safe zone, arrows, bounded trail, defaults; %lu raster comparisons.\n",comparisons);
    return 0;
}
