/* Run the exact ESP-IDF callback with deterministic pins and monotonic time. */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "longshot_button/longshot_button.c"
#include "longshot_button/board_inputs.h"
static struct ls_sample m;
static unsigned starts,stops,status,acks,rejects,faults,pulses,sets;
static bool follow;
static void sample(struct ls_sample *out){ *out=m; }
static void capture(const struct ls_output *o,enum pc_stage state,
                    enum ls_key_state gesture,bool stopping)
{
    (void)state; (void)gesture; (void)stopping;
    if(o->action==LS_START) starts++;
    if(o->action==LS_OFF) stops++;
    if(o->action==LS_STATUS) status++;
    if(o->action==LS_OFF_ACK) acks++;
    if(o->action==LS_INHIBITED) rejects++;
    if(o->action==LS_OFF_FAULT) faults++;
    assert(!(pin[45] && (pin[6] || pin[7] || pin[18])));
    if(pin[6]){assert(pin[7] && pin[18]); sets++;if(follow)pin[3]=1;}
    if(pin[45]){pulses++;if(follow)pin[3]=0;}
}
static void reset(bool q)
{
    app=(struct ls_app){0};bad_pin=-1;
    memset(pin,0,sizeof(pin)); pin[3]=q;pin[5]=1;
    m=(struct ls_sample){.drop_pin_mv=1700,.gate_pin_mv=1700,.sum_mv=56100,
                         .valid=true,.permit=true};
    tick_us=0; follow=true;
    starts=stops=status=acks=rejects=faults=pulses=sets=0;
}
static void run(int down,int count,int dt)
{
    for(int i=0;i<count;i+=dt){
        pin[5]=!down;
        sim_timer.callback(sim_timer.arg);
        tick_us+=dt*1000;
    }
}
static void tap(void){run(0,60,2);run(1,150,2);run(0,150,2);}
static void ramp(void)
{
    run(0,30,2); assert(pin[18] && pin[7]);
    m.drop_pin_mv=550;run(0,40,2);
    m.drop_pin_mv=40;run(0,40,2);
    assert(app.seq.stage==RUN && pin[3] && sets==1);
}
int main(void)
{
    struct {float v_cell[18],v_gpio[9],v_ref2; uint32_t cycles,err_streak;
            int64_t t_last_ok_us;} data={.v_ref2=3,.cycles=8,.t_last_ok_us=100000};
    for(int i=0;i<14;i++)data.v_cell[i]=4.0f;
    data.v_gpio[3]=30.0f/43.0f;data.v_gpio[4]=0.15f;
    struct ls_adc_frame adc={1700,1700,100000,true,true};
    m=LS_BOARD_INPUTS(102000,adc,data,50000,100000);
    assert(m.valid && m.permit && m.sum_mv==56000 && m.aux_valid);
    struct ls_app example={0};
    struct ls_output result=ls_step(&example,0,false,false,m);
    assert(fabsf(result.temperatures.main.board_c-25)<.01f);
    assert(result.temperatures.charge.board_c>70);
    assert(!LS_BOARD_INPUTS(105001,adc,data,50000,100000).valid);
    assert(!LS_BOARD_INPUTS(102000,adc,data,50000,51000).aux_valid);
    data.err_streak=1;
    assert(!LS_BOARD_INPUTS(102000,adc,data,50000,100000).valid);
    data.err_streak=0;data.v_cell[13]=NAN;
    assert(!LS_BOARD_INPUTS(102000,adc,data,50000,100000).valid);
    puts("PASS calibrated ADC and LTC6813 snapshot bridge, 14-cell sum, both NTC readings and stale/error rejection");
    reset(false);
    assert(longshot_button_start(NULL,NULL)==ESP_FAIL);
    assert(longshot_button_start(sample,capture)==ESP_OK);
    assert(longshot_button_start(sample,capture)==ESP_FAIL);

    /* Each duration at its exact boundary and one sample either side. */
    const int taps[]={49,50,51,499,500,501};
    const int gaps[]={45,250,1999,2000,2001,2200};
    for(int q=0;q<2;q++)for(int i=0;i<6;i++)for(int j=0;j<6;j++){
        reset(q);run(0,40,1);run(1,taps[i],1);run(0,gaps[j],1);
        run(1,2000,1);assert(!starts && !stops && !pulses && !sets);
        run(1,1,1);
        unsigned ok=taps[i]>=50 && taps[i]<=500 && gaps[j]<=2000;
        assert(starts==ok*(!q) && stops==ok*q);
        if(starts) assert(pin[18] && !pin[6] && !pin[7]);
        if(stops) assert(pin[45]);
    }
    puts("PASS 72 ON/OFF combinations at tap, window and hold boundaries");

    reset(false);tap();assert(status==1);run(1,2002,2);
    assert(starts==1 && app.seq.stage==POWER);ramp();
    /* Deliberate local OFF remains available without telemetry or a link. */
    m.valid=m.permit=false;
    tap();run(1,6000,2);
    assert(stops==1 && pulses==10 && acks==1 && !pin[3] && !pin[45]);
    assert(app.seq.stage==IDLE && starts==1);
    m.drop_pin_mv=1700;m.valid=m.permit=true;sets=0;
    tap();run(1,2002,2);ramp();assert(starts==2 && stops==1);
    puts("PASS tap and hold launches precharge, confirms RUN, resets locally, verifies low and restarts");

    for(int q=0;q<2;q++){
        reset(q);run(1,6000,2);assert(!starts && !stops);
        run(0,200,2);run(1,3000,2);run(0,100,2);assert(!starts && !stops);
        tap();run(1,150,2);run(0,3000,2);assert(!starts && !stops);
        tap();run(1,1998,2);run(0,250,2);assert(!starts && !stops);
        tap();run(1,1500,2);tick_us+=12000;run(1,1000,2);assert(!starts && !stops);
        tap();run(1,1500,2);app=(struct ls_app){0};run(1,4000,2);
        assert(!starts && !stops && pin[3]==q);
        tap();run(1,1500,2);pin[3]=!q;run(1,2000,2);
        assert(!starts && !stops && !pulses && !sets);
        reset(q);run(0,50,1);
        for(int i=0;i<15;i++){run(1,4,1);run(0,4,1);}
        run(1,3000,1);assert(!starts && !stops && !status);
        reset(q);tick_us=((int64_t)UINT32_MAX-400)*1000;tap();run(1,2002,2);
        assert(starts+stops==1);
    }
    puts("PASS bounce, stuck key at boot, double tap, long alone, early release, time gap, restart, latch changes and wrap");

    reset(true);follow=false;tap();run(1,2500,2);
    assert(faults==1 && app.seq.stage==LOCKED && !pin[45] && !acks && pulses==10);
    follow=true;tap();run(1,2300,2);assert(acks==1 && app.seq.stage==LOCKED);
    reset(true);tap();run(1,2002,2);tick_us+=20000;run(1,300,2);
    assert(app.seq.stage==LOCKED && !pin[45] && !acks && faults==1);
    reset(true);tap();run(1,1900,2);bad_pin=45;run(1,400,2);
    assert(app.write_fault && app.seq.stage==LOCKED && !pulses);
    reset(false);m.valid=false;tap();run(1,2300,2);m.valid=true;run(1,1000,2);
    assert(!starts && !sets && !pin[18] && rejects==1);
    reset(false);m.permit=false;tap();run(1,2500,2);
    assert(!starts && rejects==1);
    reset(false);tap();run(1,2002,2);run(0,28,2);
    m.valid=false;run(0,30,2);
    assert(app.seq.stage==LOCKED && !sets && !pulses && !pin[18] && !pin[7]);
    reset(false);tap();run(1,2002,2);run(0,550,2);
    assert(app.seq.stage==LOCKED && !sets && !pulses && !pin[18] && !pin[7]);
    reset(true);run(0,100,2);pin[3]=0;run(0,100,2);tap();run(1,2500,2);
    assert(app.seq.stage==LOCKED && !starts && !sets && !pulses);
    puts("PASS denied ON, stale data, ramp timeout, OFF feedback failure, GPIO errors, missed reset deadline and no trip retry");
}
