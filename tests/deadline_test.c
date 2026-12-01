#include "../src/deadline.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    const uint64_t fs[]={1000000,3579545,10000000,24000000,1000000000};
    const uint32_t rates[]={1,10,60,64,100,120,144,165,240,360,500,1000};
    unsigned cases=0;
    assert(!hs_valid(10000000,0)); assert(!hs_valid(10000000,1001));
    assert(hs_due(70000,10000000)==-70000);
    assert(hs_due(1,24000000)==-1);
    for(unsigned i=0;i<sizeof(fs)/sizeof(fs[0]);++i) for(unsigned j=0;j<sizeof(rates)/sizeof(rates[0]);++j) {
        uint64_t f=fs[i], prev=0; uint32_t hz=rates[j];
        assert(hs_valid(f,hz));
        for(uint64_t n=1;n<=10000;++n) {
            uint64_t d;
            assert(hs_deadline(n,f,hz,&d));
            assert(d==(n*f+hz-1)/hz);
            assert(d>prev);
            assert(hs_next(d-1,f,hz)==n);
            assert(hs_next(d,f,hz)==n+1);
            assert(hs_due(d-prev,f)<0);
            prev=d; ++cases;
        }
        uint64_t d; assert(hs_deadline((uint64_t)hz*3600,f,hz,&d)); assert(d==3600*f);
        assert(hs_next(d+f/2,f,hz)==(uint64_t)hz*3600+((f/2)*hz)/f+1);
    }
    printf("PASS: %u deadline/index/conversion cases; one-hour phase checks\n",cases);
    return 0;
}
