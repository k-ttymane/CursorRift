#ifndef OVERLAY_GEOMETRY_H
#define OVERLAY_GEOMETRY_H
/* Constant-size strips reach beyond the virtual desktop. No bitmap rebuild
 * on pointer movement. Gap is the distance from cursor center to each arm. */
typedef struct { int x,y,w,h; } OverlayRect;
enum { LEFT_ARM, RIGHT_ARM, TOP_ARM, BOTTOM_ARM, RING, LAYER_COUNT };
static inline void overlay_geometry(OverlayRect r[LAYER_COUNT], int x, int y,
                                    int vw, int vh, int gap, int line, int diameter) {
    r[LEFT_ARM] = (OverlayRect){x-gap-vw,y-line/2,vw,line};
    r[RIGHT_ARM] = (OverlayRect){x+gap+1,y-line/2,vw,line};
    r[TOP_ARM] = (OverlayRect){x-line/2,y-gap-vh,line,vh};
    r[BOTTOM_ARM] = (OverlayRect){x-line/2,y+gap+1,line,vh};
    r[RING] = (OverlayRect){x-diameter/2,y-diameter/2,diameter,diameter};
}
/* Independent per-arm gaps, with a shared setting for each axis. Percent
 * mode uses remaining space after the ring. Pixel mode is capped at half
 * that same space. All strips retain constant bitmap sizes. */
static inline int cr_edge_gap(int distance,int radius,int value,int percent) {
    int space=distance>radius?distance-radius:0;
    int extra=percent?(int)((long long)space*value/100):value;
    if(extra>space/2) extra=space/2;
    return radius+extra;
}
static inline void cr_gap_geometry(OverlayRect r[LAYER_COUNT],int x,int y,
        int left,int top,int vw,int vh,int horizontal,int vertical,int percent,int line,int diameter) {
    int radius=(diameter+1)/2;
    int l=cr_edge_gap(x-left,radius,horizontal,percent);
    int rr=cr_edge_gap(left+vw-1-x,radius,horizontal,percent);
    int t=cr_edge_gap(y-top,radius,vertical,percent);
    int b=cr_edge_gap(top+vh-1-y,radius,vertical,percent);
    overlay_geometry(r,x,y,vw,vh,0,line,diameter);
    r[LEFT_ARM].x=x-l-vw;r[RIGHT_ARM].x=x+rr+1;
    r[TOP_ARM].y=y-t-vh;r[BOTTOM_ARM].y=y+b+1;
}
/* BGRA DWORD with premultiplied color channels. rgb = 0xRRGGBB. */
static inline unsigned overlay_pixel(unsigned rgb, unsigned alpha) {
    unsigned r=((rgb>>16)&255u)*alpha/255u;
    unsigned g=((rgb>>8)&255u)*alpha/255u;
    unsigned b=(rgb&255u)*alpha/255u;
    return (alpha<<24)|(r<<16)|(g<<8)|b;
}
static inline unsigned transparency_alpha(unsigned transparency) {
    return ((100u-transparency)*255u+50u)/100u;
}
#endif
