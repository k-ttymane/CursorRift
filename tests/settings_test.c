#include <assert.h>
#include <stdio.h>
#include "../demo/settings.h"
#include "../demo/effects.h"
static double length(const CrTrail *t) {
    double sum=0;
    for(int i=1;i<t->count;++i) {
        double dx=(double)t->points[i].x-t->points[i-1].x,dy=(double)t->points[i].y-t->points[i-1].y;
        sum+=sqrt(dx*dx+dy*dy);
    }
    return sum;
}
int main(void) {
    CrSettings d=cr_defaults(),s=d;
    assert(cr_valid_settings(d)&&d.rate_hz==144&&d.close_to_tray==1&&d.minimize_to_tray==0&&d.trail_length==0);
    int old[]={10,60,100,120,144,165,240,360,500};
    for(int i=0;i<9;++i) { assert(cr_legacy_rate(i)==old[i]);assert(cr_rate_index(old[i])>=0); }
    assert(cr_legacy_rate(-1)==144&&cr_legacy_rate(9)==144);
    for(size_t i=0;i<CR_RATE_COUNT;++i) {
        if(i) assert(cr_rates[i]>cr_rates[i-1]);
        s=d;s.rate_hz=cr_rates[i];assert(cr_valid_settings(s)&&cr_rate_index(s.rate_hz)==(int)i);
        assert(cr_scheduler_changed(d,s)==(s.rate_hz!=144));assert(!cr_surfaces_changed(d,s));
    }
    s=d;s.rate_hz=1001;assert(!cr_valid_settings(s));s.rate_hz=123;assert(!cr_valid_settings(s));
    s=d;s.close_to_tray=0;s.minimize_to_tray=1;s.trail_length=8000;
    assert(cr_valid_settings(s)&&!cr_settings_equal(d,s)&&!cr_scheduler_changed(d,s)&&!cr_surfaces_changed(d,s));
    s.trail_length=8001;assert(!cr_valid_settings(s));
    s=d;s.ring_rgb=0xabcdef;assert(cr_surfaces_changed(d,s)&&!cr_scheduler_changed(d,s));
    s=d;s.mode=0;assert(cr_scheduler_changed(d,s)&&!cr_surfaces_changed(d,s));
    s=d;s.trail_trans=100;assert(cr_surfaces_changed(d,s));s.trail_trans=50;assert(!cr_surfaces_changed(d,s));
    s=d;s.trail_width=64;s.trail_fade=1000;s.trail_rgb=1;s.left_fade=1;assert(!cr_surfaces_changed(d,s));
    s=d;s.trail=1;assert(cr_surfaces_changed(d,s));
    s=d;s.safe=50;s.safe_y=50;assert(cr_valid_settings(s)&&!cr_surfaces_changed(d,s)&&!cr_scheduler_changed(d,s));
    s.safe_y=25;assert(!cr_valid_settings(s));s.gap_link=0;assert(cr_valid_settings(s));
    s.safe=51;assert(!cr_valid_settings(s));s.gap_percent=0;assert(cr_valid_settings(s));
    s.safe=16384;assert(cr_valid_settings(s));s.safe=16385;assert(!cr_valid_settings(s));
    s=d;s.mod_size=96;assert(cr_valid_settings(s)&&cr_surfaces_changed(d,s));s.mod_size=97;assert(!cr_valid_settings(s));
    s=d;s.arrow_trans=0;s.arrow_rgb=0xff0000;assert(cr_valid_settings(s)&&cr_surfaces_changed(d,s)&&!cr_scheduler_changed(d,s));
    assert(d.idle_fade==0&&d.trail_hold==0&&d.arrow_width==0);
    s=d;s.idle_fade=1;s.idle_delay=30000;s.idle_duration=10000;s.trail_hold=5000;
    assert(cr_valid_settings(s)&&!cr_surfaces_changed(d,s)&&!cr_scheduler_changed(d,s));
    s.idle_duration=0;assert(!cr_valid_settings(s));s=d;s.trail_hold=5001;assert(!cr_valid_settings(s));
    s=d;s.arrow_width=32;assert(cr_valid_settings(s)&&cr_surfaces_changed(d,s));
    s.arrow_width=33;assert(!cr_valid_settings(s));
    unsigned arrow_checks=0;
    for(int width=1;width<=64;++width) for(int along=0;along<width*4;++along) for(int across=0;across<width;++across) {
        uint32_t bar=overlay_pixel(0x00ffff,123),chevron=overlay_pixel(0xff0000,255);
        assert(cr_bar_pixel(along,across,width,0,0,bar,chevron)==bar);
        assert(cr_bar_pixel(along,across,width,1,0,bar,chevron)==(cr_arrow_cut(along,across,width,0)?chevron:bar));
        assert(cr_bar_pixel(along,across,width,1,0,bar,0)==(cr_arrow_cut(along,across,width,0)?0:bar));
        ++arrow_checks;
    }
    printf("PASS: gap/link/scale bounds, %u chevron pixel cases.\n",arrow_checks);
    unsigned stroke_checks=0;
    for(int width=1;width<=64;++width) for(int across=0;across<width;++across) {
        int prev=0;
        for(int stroke=1;stroke<=32;++stroke) {
            int count=0;
            for(int along=0;along<width*4;++along) count+=cr_arrow_cut(along,across,width,stroke);
            assert(count== (width<5?0:stroke<width?stroke:width));
            assert(count>=prev);prev=count;++stroke_checks;
        }
    }
    printf("PASS: %u configurable chevron stroke cases.\n",stroke_checks);
    CrTrail t={0};cr_trail_limit(&t,10);assert(t.count==0);
    cr_trail_add(&t,0,0,0);cr_trail_limit(&t,10);assert(t.count==1);
    cr_trail_add(&t,100,0,100);cr_trail_limit(&t,0);assert(t.count==2&&length(&t)==100);
    cr_trail_limit(&t,25);assert(t.count==2&&t.points[0].x==75&&t.points[0].ms==75&&length(&t)==25);
    t=(CrTrail){0};cr_trail_add(&t,0,0,0);cr_trail_add(&t,100,0,100);cr_trail_add(&t,100,100,200);
    cr_trail_limit(&t,125);assert(t.count==3&&t.points[0].x==75&&length(&t)==125);
    cr_trail_limit(&t,100);assert(t.count==2&&t.points[0].x==100&&length(&t)==100);
    unsigned checks=0;
    for(int dx=-30;dx<=30;++dx) for(int dy=-30;dy<=30;++dy) for(int cap=1;cap<=50;++cap) {
        t=(CrTrail){0};cr_trail_add(&t,-100,100,0);cr_trail_add(&t,-100+dx,100+dy,50);
        double original=length(&t);cr_trail_limit(&t,cap);
        assert(t.count>=1&&length(&t)<=cap+1e-9&&length(&t)<=original+1e-9);
        assert(t.points[t.count-1].x==-100+dx&&t.points[t.count-1].y==100+dy);
        assert(t.points[0].ms>=0&&t.points[0].ms<=50);
        if(original>cap) assert(length(&t)>=cap-1.5);
        ++checks;
    }
    t=(CrTrail){0};for(int i=0;i<1000;++i) { cr_trail_add(&t,i,i%2,i);cr_trail_limit(&t,100);assert(length(&t)<=100+1e-9&&t.count<=CR_TRAIL_CAP); }
    cr_trail_prune(&t,2000,1000);assert(t.count==0);
    printf("PASS: %zu Hz presets, legacy rate migration, change classification, %u distance cap cases.\n",CR_RATE_COUNT,checks);
    return 0;
}
