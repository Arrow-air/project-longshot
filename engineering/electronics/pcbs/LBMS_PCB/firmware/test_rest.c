/* Forgotten pack, closed loop: ls_rest_step and the button service exchange the
 * same values in the same order as in longshot_app/ls_app.c. Supervisor every
 * 50 ms, scan every 100 ms, button service every 2 ms. The cases of the
 * external review of Rev 44 are in here. */
#include "supervisor.h"
#include "button_app.h"
#include <assert.h>
#include <stdio.h>
enum what { NOTHING, LOAD, CHARGE, CELL, DATA, REF, PORT, WHATS };
struct event { enum what what; int from, to; };     /* ms after the 30 minutes */
struct seen { int off, refused, checks, warned; };
static struct seen trial(struct event e,float amps,int until,bool key)
{
    struct ls_app app={0}; struct ls_rest z={0}; struct ls_alarm a={0};
    struct ls_meas m={.fresh=true,.main_on=true}; struct ls_sample x={0};
    struct seen o={-1,-1,0,-1}; bool q=true, refused=false;
    for(int k=0;k<LS_CELLS;k++) m.cell[k]=3.15f;
    for(int k=0;k<LS_TEMPS;k++) m.temp[k]=25;
    m.fet.main=m.fet.charge=(struct ls_ntc){LS_NTC_OK,10000,25};
    for(int t=0;t<LS_REST_MS+until;t+=2){
        int d=t-LS_REST_MS; bool now=d>=e.from && d<e.to;
        if(t%50==0){
            m.ms=(uint32_t)t; m.main_on=q;
            if(t%100==0){                           /* new scan */
                m.cell[0]=now && e.what==CELL ? 3.10f : 3.09f;
                m.amps=now && e.what==LOAD ? 2.1f : now && e.what==CHARGE ? -2.1f : amps;
                m.fresh=!(now && e.what==DATA); m.rough=now && e.what==REF;
                x.scan=(uint32_t)t+1;
            }
            bool closed=now && e.what==PORT;
            ls_alarm_step(&a,&ls_default_limits,&m);
            if(refused){ z.on=false; refused=false; }
            uint32_t idle=ls_rest_step(&z,&m,closed); bool soon=idle>=LS_REST_MS-LS_REST_NOTICE_MS;
            if(ls_hold(&a,LS_A_OFF_SOON,soon,!soon,m.ms,0) && o.warned<0) o.warned=t;
            x.aux_open=!closed; x.aux_valid=m.fresh; x.amps=m.fresh && !m.rough ? m.amps : NAN;
            x.rest=idle>=LS_REST_MS;
        }
        /* deliberate key OFF in the middle of the check: tap and hold */
        bool down=key && ((d>-3000 && d<-2800) || (d>-2300 && d<-100));
        struct ls_output u=ls_step(&app,(uint32_t)t,down,q,x);
        if(u.action==LS_OFF_CHECK || (u.action==LS_OFF_REFUSED && !o.checks)) o.checks++;
        if(u.action==LS_OFF_REFUSED){ refused=true; if(o.refused<0) o.refused=d; }
        if(u.reset45){ if(o.off<0) o.off=d; q=false; }
    }
    return o;
}
int main(void)
{
    struct event none={NOTHING,0,0};
    struct seen o=trial(none,.3f,2500,false);
    assert(o.warned==LS_REST_MS-LS_REST_NOTICE_MS && o.off>=200 && o.off<=350 && o.refused<0);
    printf("PASS forgotten pack: notice after 25 min, off after 30 min + %d ms\n",o.off);
    /* One bad scan or one second of it, at any time around the check: no reset, and 30 more minutes. */
    unsigned n=0,cut=0;
    for(int w=LOAD;w<WHATS;w++) for(int from=-200;from<=o.off-50;from+=50) for(int len=100;len<=1000;len+=900){
        struct event e={(enum what)w,from,from+len};
        if(w!=PORT && (from+len-1)/100==(from-1)/100) continue;     /* no scan inside */
        struct seen r=trial(e,.3f,3000,false); int hit=w==PORT?from:(from+(from>0?99:0))/100*100;
        if(r.off>=0 && hit<=r.off){ printf("reset at %d ms, event %d from %d ms\n",r.off,w,from); assert(0); }
        n++; cut+=r.refused>=0;
    }
    printf("PASS %u interruptions around the 30 minutes (load, charge current, cell recovery, lost data, lost reference, port): no reset, %u of them ended a running check\n",n,cut);
    /* After an interruption the full time has to pass again, then it switches off. */
    for(int w=LOAD;w<WHATS;w++){
        struct seen r=trial((struct event){(enum what)w,100,200},.3f,LS_REST_MS+1500,false);
        assert(r.off>=LS_REST_MS+150 && r.off<LS_REST_MS+800);
    }
    puts("PASS after each of them the next reset comes 30 minutes later, not before");
    /* Load just at the limit, dead reference all the time. */
    assert(trial(none,2.0f,3000,false).off<0 && trial(none,1.9f,3000,false).off>0);
    assert(trial((struct event){REF,-LS_REST_MS,3000},.3f,3000,false).off<0);
    puts("PASS 2.0 A and a current without its reference never count");
    /* The key does not depend on any of this. */
    o=trial(none,.3f,1000,true); assert(o.off<200 && o.off!=-1);
    puts("PASS key OFF right before the 30 minutes works as usual");
}
