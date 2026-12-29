/* Host-only reset campaign. These tests do not model boot ROM, supply rails or analog pins. */
#include "pc_esp32.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void step(struct pc *s,int t,int drop,bool valid,bool permit,bool start) {
    tick_us=1000LL*t;
    assert(longshot_precharge_tick(s,drop,1700,56100,valid,permit,start)==ESP_OK);
    assert(pin[45]==0);
}
static void quiet(void){ assert(!pin[6] && !pin[7] && !pin[18] && !pin[45]); }
int main(void){
    int kept=0,open=0;
    for(int t0=0;t0<=500;t0++){
        struct pc s={0};
        memset(pin,0,sizeof pin);
        for(int t=0;t<t0;t++){
            step(&s,t,t<175?1700:t<255?600:50,true,true,t>=5);
            if(pin[6])pin[3]=1;
        }
        int q=pin[3]; if(q) kept++; else open++;
        /* Emulate initialized GPIO outputs at boot and an already high command.
           The application is assumed to have read Q correctly through GPIO3. */
        s=(struct pc){0};
        pin[6]=pin[7]=pin[18]=0;
        for(int t=0;t<600;t++){
            step(&s,t,q?10:1700,t>5,true,true);
            quiet(); assert(s.stage==(q?RUN:IDLE));
        }
    }
    assert(kept>0 && open>0);
    printf("PASS 501 restart offsets with request high, Q=1 at %d, Q=0 at %d\n",kept,open);
    for(int bits=0;bits<16;bits++){
        struct pc s={0}; pin[3]=1;
        for(int t=0;t<15;t++){
            step(&s,t,(bits&1)?1700:0,bits&2,bits&4,bits&8);
            quiet(); assert(s.stage==RUN);
        }
        pin[3]=0; step(&s,15,1700,true,true,true); quiet(); assert(s.stage==LOCKED);
        pin[3]=1; step(&s,16,0,true,true,true); quiet(); assert(s.stage==LOCKED);
    }
    puts("PASS 16 restart combinations. RUN reflects Q only, even with full drain voltage or invalid ADC.");
    puts("PASS loss of Q blocks retry until reinitialization. LOCKED cannot prove gate state.");
    return 0;
}
