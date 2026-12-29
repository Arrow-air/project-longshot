/* Run the exact ESP-IDF callback with deterministic pins and monotonic time. */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "longshot_button/longshot_button.c"
#include "longshot_button/board_inputs.h"
static struct ls_sample m;
static unsigned starts,stops,status,acks,rejects,faults,pulses,sets,checks,refused,unlocks;
static bool follow;
/* The supervisor as the button service sees it: the auxiliary port follows the
 * request within 50 ms, the LTC6813 delivers a scan every 100 ms. "load" is the
 * pack current with the port open, "masked" with a generator behind it. */
static float load,masked; static bool port,paused,scans; static int64_t asked;
static void sample(struct ls_sample *out)
{
    if(paused && tick_us-asked>=50000) port=false;
    if(!paused && !port && masked<load) port=true;
    if(scans) m.scan=(uint32_t)(tick_us/100000);
    m.aux_open=!port; m.amps=port?masked:load;
    *out=m;
}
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
    if(o->action==LS_OFF_CHECK) checks++;
    if(o->action==LS_OFF_REFUSED) refused++;
    if(o->action==LS_UNLOCKED) unlocks++;
    if(o->pause_aux && !paused) asked=tick_us;
    paused=o->pause_aux;
    assert(!(pin[45] && (pin[6] || pin[7] || pin[18])));
    if(pin[6]){assert(pin[7] && pin[18]); sets++;if(follow)pin[3]=1;}
    if(pin[45]){pulses++;if(follow)pin[3]=0;}
}
static void reset(bool q)
{
    app=(struct ls_app){0};bad_pin=-1;
    memset(pin,0,sizeof(pin)); pin[3]=q;pin[5]=1;
    m=(struct ls_sample){.drop_pin_mv=1700,.gate_pin_mv=1700,.port_pin_mv=3090,.sum_mv=56100,
                         .valid=true,.permit=true,.aux_valid=true};
    tick_us=0; follow=true; load=masked=0.3f; port=paused=false; scans=true;
    checks=refused=unlocks=0;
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
    run(0,140,2); assert(pin[18] && !pin[7]);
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
    struct ls_adc_frame adc={1700,1700,3000,100000,true,true};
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
    assert(longshot_button_start(NULL,NULL,false)==ESP_FAIL);
    assert(longshot_button_start(sample,capture,false)==ESP_OK);
    assert(longshot_button_start(sample,capture,false)==ESP_FAIL);

    /* Each duration at its exact boundary and one sample either side. */
    const int taps[]={49,50,51,499,500,501};
    const int gaps[]={45,250,1999,2000,2001,2200};
    for(int q=0;q<2;q++)for(int i=0;i<6;i++)for(int j=0;j<6;j++){
        reset(q);run(0,40,1);run(1,taps[i],1);run(0,gaps[j],1);
        run(1,2000,1);assert(!starts && !stops && !pulses && !sets);
        run(1,1,1);
        unsigned ok=taps[i]>=50 && taps[i]<=500 && gaps[j]<=2000;
        assert(starts==ok*(!q) && checks==ok*q && !stops && !pin[45]);
        if(starts) assert(pin[18] && !pin[6] && !pin[7]);
        for(int k=0;k<400 && !stops;k++) run(1,1,1);
        assert(stops==ok*q && (!stops || pin[45]));
    }
    puts("PASS 72 ON/OFF combinations at tap, window and hold boundaries");

    reset(false);tap();assert(status==1);run(1,2002,2);
    assert(starts==1 && app.seq.stage==POWER);ramp();
    /* Deliberate local OFF remains available without telemetry or a link. */
    m.valid=m.permit=false;m.aux_valid=false;
    tap();run(1,6000,2);
    assert(stops==1 && checks==1 && pulses==10 && acks==1 && !pin[3] && !pin[45]);
    assert(app.seq.stage==IDLE && starts==1);
    m.drop_pin_mv=1700;m.valid=m.permit=m.aux_valid=true;sets=0;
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
        reset(q);tick_us=((int64_t)UINT32_MAX-400)*1000;tap();run(1,2002+400*q,2);
        assert(starts+stops==1);
    }
    puts("PASS bounce, stuck key at boot, double tap, long alone, early release, time gap, restart, latch changes and wrap");

    reset(true);follow=false;tap();run(1,2500,2);
    assert(faults==1 && app.seq.stage==LOCKED && !pin[45] && !acks && pulses==10);
    follow=true;tap();run(1,2300,2);assert(acks==1 && app.seq.stage==LOCKED);
    reset(true);tap();run(1,2002,2);while(!stops) run(1,2,2);
    tick_us+=20000;run(1,300,2);
    assert(app.seq.stage==LOCKED && !pin[45] && !acks && faults==1);
    reset(true);tap();run(1,1900,2);bad_pin=45;run(1,800,2);
    assert(app.write_fault && app.seq.stage==LOCKED && !pulses);
    reset(false);m.valid=false;tap();run(1,2300,2);m.valid=true;run(1,1000,2);
    assert(!starts && !sets && !pin[18] && rejects==1);
    reset(false);m.permit=false;tap();run(1,2500,2);
    assert(!starts && rejects==1);
    reset(false);tap();run(1,2002,2);run(0,168,2);
    m.valid=false;run(0,30,2);
    assert(app.seq.stage==IDLE && !sets && !pulses && !pin[18] && !pin[7]);
    m.valid=true;tap();run(1,2002,2);ramp();assert(starts==2);
    reset(false);tap();run(1,2002,2);run(0,168,2);tick_us+=20000;run(0,30,2);
    assert(app.seq.stage==IDLE && !sets && !pulses && !pin[18] && !pin[7]);
    reset(false);tap();run(1,2002,2);run(0,550,2);
    assert(app.seq.stage==LOCKED && !sets && !pulses && !pin[18] && !pin[7]);
    /* Trip: the first gesture only clears the lock, the second one starts. */
    reset(true);run(0,100,2);pin[3]=0;run(0,60000,2);
    assert(app.seq.stage==LOCKED && !starts && !sets && !pulses);
    tap();run(1,2500,2);
    assert(unlocks==1 && app.seq.stage==IDLE && !starts && !sets && !pulses && !pin[18]);
    run(1,3000,2);assert(!starts);
    tap();run(1,2002,2);ramp();assert(starts==1 && unlocks==1);
    /* The same after a failed start. A new failure locks again. */
    reset(false);tap();run(1,2002,2);run(0,550,2);assert(app.seq.stage==LOCKED);
    m.auto_start=m.docked=true;run(0,500,2);assert(!sets && app.seq.stage==LOCKED);m.auto_start=m.docked=false;
    tap();run(1,2002,2);assert(unlocks==1 && app.seq.stage==IDLE);
    tap();run(1,2002,2);run(0,550,2);assert(starts==2 && !sets && app.seq.stage==LOCKED);
    puts("PASS lock: acknowledged by the first gesture without a start, second gesture starts with all checks");
    /* Output still charged from the last run: refused, and the next try works. */
    reset(false);m.drop_pin_mv=0;tap();run(1,2002,2);run(0,300,2);
    assert(starts==1 && rejects==1 && app.seq.stage==IDLE && !sets && !pin[18]);
    m.drop_pin_mv=1700;tap();run(1,2002,2);ramp();
    /* A voltage channel stuck at zero looks the same: no start for a charger either, no lock. */
    for(int mv=0;mv<=120;mv+=30){ reset(false);m.drop_pin_mv=mv;m.auto_start=m.docked=m.proof=true;run(0,5000,2);m.auto_start=m.docked=m.proof=false;assert(!sets && !pin[3] && !pin[7] && app.seq.stage!=LOCKED); }
    /* A charger waits at the port of an empty output: a full precharge follows. */
    for(int k=0;k<5;k++){
        reset(false);m.auto_start=m.docked=k!=1;m.permit=k!=2;m.proof=k!=3;
        if(k==4) m.port_pin_mv=2770;    /* 53.1 V in the same tick, the supervisor has not seen it yet */
        run(0,10,2);m.auto_start=m.docked=false;
        if(k==0){ ramp(); assert(app.dock && sets==1 && pin[3] && !starts); }
        else if(k>=3){                  /* the source does not fit: no main switch, no lock */
            run(0,160,2);assert(pin[7]);m.drop_pin_mv=550;run(0,40,2);m.drop_pin_mv=40;run(0,240,2);assert(pin[7]);
            run(0,100,2);assert(!sets && !pin[3] && !pin[7] && !pin[18] && app.seq.stage==IDLE);
        }
        else { run(0,600,2); assert(!sets && !pin[3] && !pin[18] && app.seq.stage==IDLE); }
    }
    tap();run(1,2600,2);m.drop_pin_mv=1700;run(0,200,2);tap();run(1,2002,2);assert(!app.dock);
    reset(true);m.auto_start=m.docked=true;run(0,500,2);assert(!sets && !pulses && pin[3]);
    m.auto_start=m.docked=false;run(0,60000,2);assert(!pulses && pin[3]);
    /* A forgotten pack: same way as the key, but only below 2 A and with a valid
     * current. The key works as before. */
    const float idle[]={.3f,1.9f,-1.9f,2.1f,-2.1f,40};
    for(int k=0;k<8;k++){
        bool off=k<3;
        reset(true);load=masked=k<6?idle[k]:k==7?NAN:.3f;
        if(k==6) m.aux_valid=false;
        run(0,100,2);assert(!checks && !pulses);
        m.rest=true;run(0,2200,2);          /* the supervisor never answers: one try only */
        assert(!starts && stops==off && pin[3]==!off && (off ? checks==1 && pulses==10 && !refused : !pulses && refused==1));
        m.rest=false;run(0,1500,2);assert(refused==!off && stops==off);
        if(!off){ load=masked=.3f;m.aux_valid=true;m.rest=true;run(0,400,2);m.rest=false;assert(stops==1 && !pin[3]);run(0,100,2);continue; }
        assert(app.seq.stage==(off?IDLE:RUN) && !paused);
    }
    /* Review of Rev 44: the request is withdrawn, or one reading is bad, while the check runs. */
    for(int k=0;k<5;k++) for(int at=2;at<200;at+=14){
        reset(true);run(0,100,2);m.rest=true;run(0,at,2);assert(!stops);
        if(k==0) m.rest=false;
        if(k==1) load=masked=2.1f;
        if(k==2) load=masked=-2.1f;
        if(k==3) m.aux_valid=false;
        if(k==4) load=masked=NAN;
        run(0,2,2);load=masked=.3f;m.aux_valid=true;run(0,3000,2);
        assert(!stops && !pulses && pin[3] && refused==1 && !paused);
    }
    reset(false);m.rest=true;run(0,3000,2);assert(!checks && !pulses);m.rest=false;     /* already off */
    puts("PASS forgotten pack: off below 2 A, never above, never without a valid current. One bad reading or a withdrawn request ends the check, no second try before the supervisor answered");
    /* OFF under load. 4.9 A switches off, 5.1 A does not, in both directions. */
    const float amps[]={4.9f,5.1f,-4.9f,-5.1f,80,-60}; 
    for(int k=0;k<6;k++){
        bool off=fabsf(amps[k])<5;
        reset(true);load=masked=amps[k];tap();run(1,2600,2);
        assert(checks==1 && stops==off && refused==!off && pin[3]==!off && pulses==(off?10u:0u));
        assert(app.seq.stage==(off?IDLE:RUN) && !paused);
        run(0,300,2);if(!off){load=masked=0.3f;tap();run(1,2600,2);assert(stops==1 && !pin[3]);}
    }
    /* A generator carries the load: the pack reads 0.2 A until the port opens. */
    reset(true);load=40;masked=0.2f;port=true;tap();run(1,2600,2);
    assert(checks==1 && refused==1 && !stops && !pulses && pin[3]);
    run(0,200,2);assert(port);                      /* and gets the port back */
    /* The scan that runs while the port opens does not count. */
    reset(true);load=40;masked=0.2f;port=true;scans=false;m.scan=1;tap();run(1,2002,2);
    run(1,60,2);assert(!port);m.scan=2;run(1,20,2);assert(!stops && !refused);
    m.scan=3;run(1,4,2);assert(refused==1 && !stops);
    /* Port stuck with a hidden load, no valid scan, broken sensor: the key decides after 1 s. */
    for(int k=0;k<3;k++){
        reset(true);load=masked=60;m.aux_valid=k!=1;
        if(k==0){port=true;masked=0.2f;}
        if(k==2) load=masked=-655;
        tap();run(1,2002,2);
        for(int t=0;t<940;t+=2){ if(k==0) asked=tick_us; run(1,2,2); }
        assert(checks==1 && !stops && !refused && pin[3]);
        for(int t=0;t<120;t+=2){ if(k==0 && paused) asked=tick_us; run(1,2,2); }
        assert(stops==1 && acks==1 && !refused && !pin[3]);
    }
    /* Port never seen open, or the scan counter stands still, but a valid reading
     * of 5.1 A or more: refused after 1 s. 4.9 A switches off. Both directions. */
    const float stuck[]={80,5.1f,-60,4.9f,-4.9f};
    for(int k=0;k<5;k++)for(int frozen=0;frozen<2;frozen++){
        bool off=fabsf(stuck[k])<5;
        reset(true);load=masked=stuck[k];scans=!frozen;port=!frozen;
        if(!frozen) load=stuck[k]+.001f;
        tap();run(1,2002,2);
        for(int t=0;t<940;t+=2){ if(!frozen) asked=tick_us; run(1,2,2); }
        assert(checks==1 && !stops && !refused && pin[3]);
        for(int t=0;t<120;t+=2){ if(!frozen && paused) asked=tick_us; run(1,2,2); }
        assert(stops==off && refused==!off && pin[3]==!off && !paused);
    }
    /* The output drops during the check: no reset pulse, nothing switched. */
    reset(true);tap();run(1,2002,2);assert(checks==1);pin[3]=0;run(1,1500,2);
    assert(!stops && !pulses && !paused && app.seq.stage==LOCKED);
    puts("PASS key OFF: 4.9 A yes, 5.1 A no, both directions, generator unmasked, fresh scans only, key decides without a reading, a valid 5 A reading refuses even if the port was not seen open");
    puts("PASS automatic start with charger proof or for a waiting charger that fits, eight refusals, no automatic OFF");
    puts("PASS charged output is refused without lockout, start during auxiliary charging");
    puts("PASS denied ON, stale data, ramp timeout, OFF feedback failure, GPIO errors, missed reset deadline and no trip retry");
}
