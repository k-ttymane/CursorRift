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
