#include <assert.h>
#include <stdio.h>
#include "../demo/geometry.h"
int main(void) {
    unsigned cases=0;
    const int widths[]={1920,2560,3840,7680};
    const int heights[]={1080,1440,2160};
    for(unsigned w=0;w<sizeof(widths)/sizeof(widths[0]);++w)
      for(unsigned h=0;h<sizeof(heights)/sizeof(heights[0]);++h)
        for(int x=-1920;x<widths[w]-1920;x+=41)
          for(int y=-1080;y<heights[h]-1080;y+=53)
            for(int gap=0;gap<=512;gap+=64) {
                OverlayRect r[LAYER_COUNT];
                overlay_geometry(r,x,y,widths[w],heights[h],gap,5,168);
                assert(r[LEFT_ARM].x<=-1920);
                assert(r[LEFT_ARM].x+r[LEFT_ARM].w==x-gap);
                assert(r[RIGHT_ARM].x==x+gap+1);
                assert(r[RIGHT_ARM].x+r[RIGHT_ARM].w>=widths[w]-1920);
                assert(r[TOP_ARM].y<=-1080);
                assert(r[TOP_ARM].y+r[TOP_ARM].h==y-gap);
                assert(r[BOTTOM_ARM].y==y+gap+1);
                assert(r[BOTTOM_ARM].y+r[BOTTOM_ARM].h>=heights[h]-1080);
                assert(r[RING].x+84==x && r[RING].y+84==y);
                assert(r[LEFT_ARM].h==5 && r[TOP_ARM].w==5);
                ++cases;
            }
    unsigned adaptive=0;
    for(int w=640;w<=7680;w+=640) for(int h=480;h<=2160;h+=240)
      for(int x=-1920;x<-1920+w;x+=67) for(int y=-480;y<-480+h;y+=71)
        for(int pct=0;pct<=50;pct+=10) {
            OverlayRect r[LAYER_COUNT];int rad=84;
            cr_gap_geometry(r,x,y,-1920,-480,w,h,pct,50-pct,1,5,168);
            int distances[]={x+1920,-1920+w-1-x,y+480,-480+h-1-y};
            int gaps[]={x-r[LEFT_ARM].x-r[LEFT_ARM].w,r[RIGHT_ARM].x-x-1,
                y-r[TOP_ARM].y-r[TOP_ARM].h,r[BOTTOM_ARM].y-y-1};
            for(int i=0;i<4;++i) {
                int remaining=distances[i]>rad?distances[i]-rad:0;
                assert(gaps[i]==rad+remaining*(i<2?pct:50-pct)/100);
                assert(cr_edge_gap(distances[i],rad,16384,0)==rad+remaining/2);
                assert(cr_edge_gap(distances[i],rad,0,0)==rad);
            }
            assert(r[LEFT_ARM].w==w&&r[RIGHT_ARM].w==w&&r[TOP_ARM].h==h&&r[BOTTOM_ARM].h==h);
            assert(r[RING].x+rad==x&&r[RING].y+rad==y);
            ++adaptive;
        }
    printf("Adaptive independent gap geometry: %u cases passed.\n",adaptive);
    assert(overlay_pixel(0x00ff00u,171)==0xab00ab00u);
    assert(overlay_pixel(0x00ffffu,255)==0xff00ffffu);
    assert(overlay_pixel(0xffffffu,0)==0);
    assert(transparency_alpha(0)==255 && transparency_alpha(100)==0);
    assert(transparency_alpha(33)==171);
    printf("Overlay geometry: %u cases passed; alpha checks passed.\n",cases);
    return 0;
}
