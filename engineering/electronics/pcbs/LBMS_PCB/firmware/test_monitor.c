/* LS_POWER=0: whatever the logic decides, no power output leaves low. */
#define LS_POWER 0
#include <assert.h>
#include <stdio.h>
#include "longshot_button/longshot_button.c"
static struct ls_sample m={.drop_pin_mv=1700,.gate_pin_mv=1700,.sum_mv=56100,.valid=true,.permit=true,.aux_valid=true,.aux_open=true};
static unsigned starts,offs;
static void sample(struct ls_sample *out){ m.scan=(uint32_t)(tick_us/100000); *out=m; }
static void seen(const struct ls_output *o,enum pc_stage s,enum ls_key_state k,bool stop)
{
    (void)s; (void)k; (void)stop;
    if(o->action==LS_START) starts++;
    if(o->action==LS_OFF) offs++;
    assert(!pin[6] && !pin[7] && !pin[18] && !pin[45]);
}
static void run(int down,int ms){ for(int i=0;i<ms;i+=2){ pin[5]=!down; sim_timer.callback(sim_timer.arg); tick_us+=2000; } }
int main(void)
{
    pin[5]=1; assert(longshot_button_start(sample,seen,false)==ESP_OK);
    run(0,100); run(1,150); run(0,150); run(1,2100); run(0,1000);
    pin[3]=1; run(0,100); run(1,150); run(0,150); run(1,3000); run(0,1000);
    assert(starts==1 && offs==1);
    puts("PASS monitor build: start and OFF gestures move no power output");
}
