/* Single translation unit so the test can reset the private mock chip. */
#include <stdlib.h>
#define SYSTEM_TEST
#include "../demo/demo.c"
typedef struct {
    int sample[3], count, pos, sum, on;
} Controller;
static int update(Controller *c, int raw, int lo, int hi) {
    /* Artificial calibration: 3000 dry, 1000 wet. Fault outside test envelope. */
    if (raw < 1000 || raw > 3000) {
        memset(c, 0, sizeof *c);
        return -1;
    }
    int value = (3000 - raw) / 20;
    c->sum += value - c->sample[c->pos];
    c->sample[c->pos] = value;
    c->pos = (c->pos + 1) % 3;
    if (c->count < 3) ++c->count;
    int avg = c->sum / c->count;
    c->on = pump_step(avg, c->on, lo, hi);
    return avg;
}
static void verify(int condition) {
    if (!condition) {
#ifdef ARM_SELFTEST
        extern volatile unsigned test_state;
        test_state = 0xdead;
        for (;;) {}
#else
        fprintf(stderr, "FAIL\n");
        exit(1);
#endif
    }
}
#ifdef ARM_SELFTEST
volatile unsigned test_state;
#else
#define REPORT(...) printf(__VA_ARGS__)
#endif
int main(void) {
    const int raw[] = {2000,2400,2440,2420,2380,2420,2380,2420,2100,2000,1900,2500,2500,2500,4095,2200};
    const int expected[] = {0,0,0,1,1,1,1,1,1,1,0,0,0,1,0,0};
    Controller c = {0};
    uint8_t lo=0, hi=0, h=0, on=0;
    uint32_t sec=0;
    int edges=0, naive=0, prev=0, sent=0;
    memset(mem,255,sizeof mem);
    verify(save_limits(30,45) && load_limits(&lo,&hi) && lo==30 && hi==45);
#ifndef ARM_SELFTEST
    REPORT("tick,adc,relative_pct,mean_pct,link_input,pump,naive_pump,log_count\n");
#endif
    for (int i=0; i<16; ++i) {
        int connected = i<3 || i>=11; /* simulated availability, no network I/O */
        int old=c.on, avg=update(&c,raw[i],lo,hi);
        int pct=avg<0 ? -1 : (3000-raw[i])/20;
        int simple=pct>=0 && pct<=lo;
        naive += simple!=prev; prev=simple;
        verify(c.on==expected[i]);
        if (old!=c.on) {
            /* A failed sample has no valid humidity. Skip its Flash record. */
            if (avg>=0) {
                verify(add_log((uint32_t)i,(uint8_t)avg,(uint8_t)c.on));
                verify(get_log((unsigned)edges,&sec,&h,&on) && sec==(unsigned)i && h==avg && on==c.on);
                ++edges;
            }
        }
        if (connected && avg>=0) ++sent;
#ifndef ARM_SELFTEST
        REPORT("%d,%d,%d,%d,%d,%d,%d,%d\n",i,raw[i],pct,avg,connected,c.on,simple,edges);
#endif
    }
    verify(edges==3 && sent==7 && naive==8);
    for (int h0=0; h0<=100; ++h0)
        for (int p=0; p<=1; ++p)
            verify(pump_step(h0,p,30,45)==(h0<=30 ? 1 : h0>=45 ? 0 : p));
#ifdef ARM_SELFTEST
    test_state=0x600d;
    for (;;) {}
#else
    fprintf(stderr,"PASS: 16 samples, 202 threshold cases, 3 log readbacks, 7 eligible reports\n");
    return 0;
#endif
}


