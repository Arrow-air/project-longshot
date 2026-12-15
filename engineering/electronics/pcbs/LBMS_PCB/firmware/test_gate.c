#include "gate_monitor.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    struct {float v_gpio[9]; uint32_t cycles, err_streak; int64_t t_last_ok_us;}
    s = {{4,4,2.2f},1,0,50000};
    int tests = 0;
#define CHECK(cond) do { assert(cond); ++tests; } while (0)
#define READ(level) LONGSHOT_GATE_SNAPSHOT(s,55000,10000,15000,level,20000)
    CHECK(READ(true).status == GATE_HIGH);
    CHECK(fabsf(READ(true).gate_v-11)<0.001f);
    CHECK(READ(false).status == GATE_DISAGREES);
    s.v_gpio[2]=0;
    CHECK(READ(false).status == GATE_LOW);
    CHECK(READ(true).status == GATE_DISAGREES);
    s.v_gpio[2]=1.1f;
    CHECK(READ(true).status == GATE_OUT_OF_BAND);
    s.v_gpio[2]=3;
    CHECK(READ(false).status == GATE_OUT_OF_BAND);
    float bad[]={NAN, INFINITY,-0.01f,5.01f,6.5535f};
    for(int j=0;j<5;j++) {
        s.v_gpio[2]=bad[j];
        CHECK(READ(true).status == GATE_NO_SAMPLE && isnan(READ(true).gate_v));
    }
    s.v_gpio[2]=2.2f;
    s.cycles=0; CHECK(READ(true).status == GATE_NO_SAMPLE);
    s.cycles=1; s.err_streak=1; CHECK(READ(true).status == GATE_NO_SAMPLE);
    s.err_streak=0; s.t_last_ok_us=49999; CHECK(READ(true).status == GATE_NO_SAMPLE);
    s.t_last_ok_us=55001; CHECK(READ(false).status == GATE_NO_SAMPLE);
    s.t_last_ok_us=50000;
    CHECK(LONGSHOT_GATE_SNAPSHOT(s,55000,10000,15000,true,20001).status == GATE_SETTLING);
    CHECK(LONGSHOT_GATE_SNAPSHOT(s,55000,10000,15000,true,54000).status == GATE_SETTLING);
    CHECK(LONGSHOT_GATE_SNAPSHOT(s,55000,0,15000,true,0).status == GATE_NO_SAMPLE);
    printf("PASS %d passive gate monitor checks (host)\n",tests);
}
