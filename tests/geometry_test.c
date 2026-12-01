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
    assert(overlay_pixel(0x00ff00u,171)==0xab00ab00u);
    assert(overlay_pixel(0x00ffffu,255)==0xff00ffffu);
    assert(overlay_pixel(0xffffffu,0)==0);
    assert(transparency_alpha(0)==255 && transparency_alpha(100)==0);
    assert(transparency_alpha(33)==171);
    printf("Overlay geometry: %u cases passed; alpha checks passed.\n",cases);
    return 0;
}
