/* Closed loop: supervisor, button service and precharge core against a board
 * model with output capacitor, avionics load, main latch and a source at P08.
 * The model checks the voltage across the charge switch whenever it closes.
 * main is the latch. The main switch carries only if its gate driver works. */
#include "supervisor.h"
#include "button_app.h"
#include <assert.h>
#include <stdio.h>
struct bench {
    double cell, cap, load, bleed, src, limit;  /* V, F, W, ohm, V, A */
    double port_err, drop_err, end;             /* gain errors of the two dividers, end of the ADC range in V */
    bool plug, allow, key, shorted, no_latch;
    bool dead_gate, stuck;                      /* main switch never closes, SW_STATE always high */
    double fixed;                               /* voltage channel stuck, ADC pin in V, 0 = healthy, negative = 0 V */
};
struct result { double worst_up, worst_down, closed_at, main_at, off_closed; int closings, starts, sets; bool main, aux, locked; };
struct rig { struct ls_aux aux; struct ls_app app; double link; uint32_t t, gate_since; bool main, gate, port; bool key_off, pause, proof, ran, low; };
static struct result go(struct rig *r,const struct bench *b,double seconds)
{
    struct result o={.closed_at=-1,.main_at=-1};
    double pack=14*b->cell; uint32_t t0=r->t;
    struct ls_meas m={.fresh=true};
    for(int k=0;k<LS_CELLS;k++) m.cell[k]=(float)b->cell;
    m.fet.main=m.fet.charge=(struct ls_ntc){LS_NTC_OK,10000,30};
    static struct ls_sample s; bool was_main=r->main;
    for(;r->t-t0<seconds*1000;r->t+=2){
        bool carries=r->main && !b->dead_gate, state=r->main || b->stuck;
        double dt=.002, drop=carries?0:pack-r->link, in=0;
        bool feeds=r->port && b->plug;
        /* output: precharge path, source, load, body diodes of the main switch */
        double i=0, gate=r->gate?fmin(1,(r->t-r->gate_since)/60.0):0;
        if(carries) r->link=pack;
        else for(int n=0;n<20;n++){             /* 0.1 ms, implicit */
            double c=fmax(b->cap,2e-6)/(dt/20), g=c+1/b->bleed; i=c*r->link;
            if(r->link>18) i-=b->load/r->link;
            if(r->app.seq.stage>=RAMP && r->app.seq.stage<=CONFIRM && gate>=1){ g+=1/7.87; i+=pack/7.87; }
            if(feeds && b->src>r->link){
                if((b->src-r->link)/.05>b->limit) i+=b->limit; else { g+=1/.05; i+=b->src/.05; }
            }
            r->link=b->shorted ? 0 : fmin(pack+.7,fmax(0,i/g));
        }
        if(feeds) in=carries || r->link>=pack ? b->limit : 0;
        double read=b->fixed ? 33*fmax(0,b->fixed) : drop*b->drop_err;       /* what the ADC says */
        double seen=r->port ? pack : b->plug ? b->src+drop : 0;
        if(r->t%50==0){
            m.ms=r->t; m.main_on=state; m.amps=(float)((carries?b->load/pack:0)-in);
            if(r->t%100==0) r->low=!carries;            /* the gate is measured with the cell scan */
            m.gate_low=r->low; m.drop=(float)read; m.tripped=r->app.seq.stage==LOCKED && r->ran && !r->app.stopping;
            bool on=ls_aux_step(&r->aux,(struct ls_aux_in){.ms=r->t,.port_v=(float)fmin(b->end,seen*b->port_err),
                .drop_v=(float)read,.locked=r->app.seq.stage==LOCKED,.allow=b->allow,.key_off=r->key_off,.pause=r->pause,.m=&m});
            r->key_off=false;
            if(on && !r->port){
                o.closings++; if(o.closed_at<0) o.closed_at=(r->t-t0)/1000.0;
                double over=(b->plug?b->src:0)-r->link;
                o.worst_up=fmax(o.worst_up,over); o.worst_down=fmin(o.worst_down,over);
                if(!carries) o.off_closed++;
                assert(carries);                /* the rule, in every case of this file */
            }
            r->port=on;
            s.docked=r->aux.waiting; r->proof=r->aux.proof;
            s.auto_start=ls_aux_docked(&r->aux,&m,50);
            s.scan=r->t+1; s.amps=m.amps; s.aux_valid=true; s.permit=ls_start_permit(&m);
        }
        s.proof=r->proof && b->allow;           /* both are read again in every tick */
        s.port_pin_mv=(int)(fmin(b->end,seen*b->port_err)*1000/LS_PORT_SCALE);
        s.valid=true; s.sum_mv=(uint32_t)(pack*1000); s.aux_open=!r->port;
        s.drop_pin_mv=(int)(read*1000/33); s.gate_pin_mv=(int)((r->gate||state?fmax(gate,state):0)*pack*1000/33);
        struct ls_output u=ls_step(&r->app,r->t,b->key,state,s);
        if(r->app.seq.stage==RUN) r->ran=true;
        if(r->app.seq.stage==IDLE || u.action==LS_OFF) r->ran=false;
        if(u.drive.gate18 && !r->gate) r->gate_since=r->t;
        r->gate=u.drive.gate18; r->pause=u.pause_aux;
        if(u.action==LS_AUTO_START || u.action==LS_START) o.starts++;
        if(u.action==LS_OFF || u.action==LS_UNLOCKED) r->key_off=true;
        if(u.drive.set6){ assert(fabs(pack-r->link)<=4.6); o.sets++; if(!b->no_latch) r->main=true; }
        if(u.reset45) r->main=false;
        if(r->main && !was_main && o.main_at<0) o.main_at=(r->t-t0)/1000.0;
        was_main=r->main;
    }
    o.main=r->main; o.aux=r->port; o.locked=r->app.seq.stage==LOCKED;
    return o;
}
static struct rig fresh(double link,const struct bench *b)
{
    struct rig r={.link=link,.t=1000}; struct bench idle=*b; idle.plug=false; idle.load=0; idle.bleed=1e12;
    struct result o=go(&r,&idle,.2); assert(!o.closings && !o.starts); return r;    /* the key is seen released */
}
static void gesture(struct rig *r,struct bench *b)
{ b->key=true; go(r,b,.2); b->key=false; go(r,b,.5); b->key=true; go(r,b,2.2); b->key=false; go(r,b,.3); }
int main(void)
{
    const struct bench base={.cell=3.8,.cap=4.7e-3,.load=15,.bleed=10e3,.src=58.8,.limit=20,.port_err=1,.drop_err=1,.end=59.5,.plug=true,.allow=true};
    unsigned n=0; double slow=0, most=0;
    /* Aircraft on the dock, output empty: precharge, main switch, then P08. */
    for(double c=3.0;c<=4.16;c+=.05) for(double cap=0;cap<=4.7e-3;cap+=.94e-3) for(int e=0;e<12;e++){
        struct bench b=base; b.cell=c; b.cap=cap; b.port_err=e&1?1.01:.99; b.drop_err=e&2?1.01:.99; b.end=(double[]){58.5,59.5,61}[e/4];
        struct rig r=fresh(0,&b); struct result o=go(&r,&b,5);
        assert(o.main && o.aux && !o.locked && o.starts==1 && !o.off_closed && o.closed_at>o.main_at);
        slow=fmax(slow,o.closed_at); most=fmax(most,o.worst_up); n++;
    }
    printf("PASS %u docks with an empty output, 0 to 4.7 mF, 3.00 to 4.15 V per cell: main switch first, P08 after %.2f s at most, up to %.1f V across the port\n",n,slow,most);
    /* Output still charged: wait until it is empty, then the usual start. */
    n=0; most=0; double wait=0;
    for(double c=3.2;c<=4.01;c+=.1) for(double part=0;part<=1;part+=.05){
        struct bench b=base; b.cell=c; struct rig r=fresh(14*c*part,&b); struct result o=go(&r,&b,120);
        assert(o.main && o.aux && !o.locked && o.worst_up<=58.8-14*c+4.5);
        most=fmax(most,o.worst_up); wait=fmax(wait,o.closed_at); n++;
    }
    printf("PASS %u docks with a partly charged output: never more than %.1f V across the port, at most %.0f s of waiting with 10 kohm\n",n,most,wait);
    /* A dead charger does not start the aircraft, 1.5 % error in both dividers. */
    n=0; unsigned once=0;
    for(double c=2.9;c<=4.16;c+=.05) for(double part=0;part<=1;part+=.2) for(int e=0;e<4;e++){
        struct bench b=base; b.cell=c; b.src=0; b.limit=0; b.port_err=e&1?1.015:.985; b.drop_err=e&2?1.015:.985;
        struct rig r=fresh(14*c*part,&b); struct result o=go(&r,&b,20);
        assert(!o.main && !o.aux && !o.locked && o.starts<=1); n++; once+=o.starts;
    }
    printf("PASS %u dead chargers: main switch off, port open, %u of them measured once with the output up\n",n,once);
    /* Review of Rev 42: 51 V at a 56 V pack, whatever the output holds. */
    n=0;
    for(double link=0;link<=56;link+=.5) for(int e=0;e<9;e++){
        struct bench b=base; b.cell=4; b.src=51; b.port_err=.99+.01*(e%3); b.drop_err=.99+.01*(e/3);
        struct rig r=fresh(link,&b); struct result o=go(&r,&b,20);
        assert(!o.main && !o.closings && !o.locked && o.starts<=1); n++;
    }
    struct bench b=base; b.cell=4; b.src=51;
    struct rig r=fresh(0,&b); go(&r,&b,40); gesture(&r,&b); struct result o=go(&r,&b,60); assert(o.main && !o.closings && !o.aux);
    printf("PASS %u cases with a 51 V source at a 56 V pack: port open with the main switch off and on\n",n);
    /* Any source: connected only if it is at most 3 V below the pack, 1 % error in both dividers. */
    n=0; unsigned joined=0;
    for(double c=3.0;c<=4.201;c+=.1) for(double v=0;v<=58.8;v+=v<40?5.6:.4) for(int e=0;e<8;e++){
        b=base; b.cell=c; b.src=v; b.port_err=e&1?1.01:.99; b.drop_err=e&2?1.01:.99;
        double below=14*c-v;            /* empty, or still 3.5 V below the pack without a load */
        if(e&4) b.load=0;
        r=fresh(e&4?14*c-3.5:0,&b); o=go(&r,&b,e&4?3:8);
        if(e&4){ assert(!o.closings && !o.starts); n++; continue; }
        assert(o.main==o.aux && !o.locked && (o.main || o.starts<=1));
        if(below>3.8) assert(!o.main);
        if(below<1.8 && v>46) assert(o.main);
        n++; joined+=o.main;
    }
    printf("PASS %u sources from 0 to 58.8 V, 3.00 to 4.20 V per cell, output empty or nearly full: %u fit, the others and every one at a charged output leave main switch and port open\n",n,joined);
    /* Shorted output: lock, the source is never connected. */
    b=base; b.shorted=true; r=fresh(0,&b); o=go(&r,&b,60); assert(o.locked && !o.main && !o.closings && o.starts==1);
    /* Full or forbidden: nothing starts. */
    b=base; b.allow=false; r=fresh(0,&b); o=go(&r,&b,60); assert(!o.main && !o.starts && !o.closings);
    puts("PASS shorted output locks before the source is connected, no start without charge permission");
    /* Key OFF on the dock keeps it off until the plug was pulled. */
    b=base; b.limit=3; r=fresh(0,&b); o=go(&r,&b,5); assert(o.main && o.aux);
    gesture(&r,&b); o=go(&r,&b,120); assert(!o.main && !o.aux && !o.starts);
    b.plug=false; go(&r,&b,1); b.plug=true; o=go(&r,&b,5); assert(o.main && o.aux);
    /* Almost full pack started by key: charging works with the main switch on. */
    { struct bench f=base; f.cell=4.15; f.plug=false; struct rig k=fresh(0,&f); gesture(&k,&f); f.plug=true; o=go(&k,&f,5); assert(o.main && o.aux); }
    /* Unplugged: the main switch stays on. */
    b.plug=false; o=go(&r,&b,30); assert(o.main && !o.aux);
    puts("PASS key OFF on the dock holds until the plug was pulled, unplugging leaves the output on");

    /* ---- External review of Rev 43 ---- */
    static const struct { double pack,src,link,load,port,drop; bool fits; } low[]={
        {58.8,54.8,55.5,0,1,1,false},{58.8,54.8,0,15,1,1,false},
        {58.8,53.8,55.2,0,1.019129,1,false},{58.8,53.8,0,15,1.01,1,false},
        {58.1,54.6,54.65,0,1,1,false},{58.1,53.1,54.65,0,1.03,1,false},
        {58.23,53.23,54.51,0,1.019129,.980787,false},
        {58.8,58.8,55.5,0,1,1,true},{58.8,58.8,0,15,1,1,true},{58.8,58.8,0,15,.99,1.01,true}};
    for(unsigned k=0;k<sizeof low/sizeof *low;k++){
        b=base; b.cell=low[k].pack/14; b.src=low[k].src; b.load=low[k].load; b.port_err=low[k].port; b.drop_err=low[k].drop;
        r=fresh(low[k].link,&b); o=go(&r,&b,120);   /* the output has to discharge first in one case */
        assert(low[k].fits ? o.main && o.aux : !o.sets && !o.closings && !o.locked);
    }
    puts("PASS 7 low sources at 58.1 to 58.8 V pack voltage stay off, 3 good ones at the same voltage charge");
    /* Source, voltage or permission lost at any 2 ms step before SET: no SET. */
    n=0; int last=0;
    for(int mode=0;mode<4;mode++) for(int ms=300;;ms+=2){
        b=base; b.cell=4; r=fresh(0,&b);
        o=go(&r,&b,ms/1000.0); if(o.sets){ last=ms; break; }
        if(mode==0 || mode==3) b.plug=false;
        if(mode==1) b.src=51;
        if(mode==2) b.allow=false;
        if(mode==3){ o=go(&r,&b,.1); assert(!o.sets); b.plug=true; b.src=51; }
        o=go(&r,&b,5); assert(!o.sets && !o.closings && !o.locked); n++;
    }
    printf("PASS %u changes of the source up to the last tick before SET (%d ms): main switch stays off\n",n,last-2);
    /* The latch does not answer. Source attached before or after the fault. */
    for(int after=0;after<2;after++) for(int load=0;load<=15;load+=15){
        b=base; b.cell=4; b.no_latch=true; b.load=load; r=fresh(0,&b);
        if(after){ b.plug=false; gesture(&r,&b); go(&r,&b,1); assert(r.app.seq.stage==LOCKED); b.plug=true; }
        o=go(&r,&b,60); assert(o.locked && !o.closings && !o.main && o.starts==!after);
    }
    /* Failed by the energy limit, output nearly up. */
    b=base; b.cell=4; b.cap=8.11e-3; b.load=0; r=fresh(0,&b); o=go(&r,&b,60); assert(o.locked && !o.closings && !o.main);
    /* The latch is lost while running, then a source is plugged in. */
    b=base; b.cell=4; b.load=0; b.plug=false; r=fresh(0,&b); gesture(&r,&b); assert(r.main); r.main=false;
    go(&r,&b,.1); b.plug=true; o=go(&r,&b,60); assert(o.locked && !o.closings);
    puts("PASS locked controller: no new connection of the source, five ways into the lock");
    /* Lost with a generator connected: stays while the output stands, off at once if it breaks down. */
    b=base; b.cell=4; b.limit=1.5; r=fresh(0,&b); o=go(&r,&b,3); assert(o.main && o.aux);
    r.main=false; o=go(&r,&b,60); assert(o.locked && o.aux && !o.closings);
    b.plug=false; o=go(&r,&b,5); assert(!o.aux); b.plug=true; o=go(&r,&b,60); assert(!o.closings);
    b=base; b.cell=4; b.limit=1.5; r=fresh(0,&b); o=go(&r,&b,3); assert(o.main && o.aux);
    r.main=false; b.shorted=true; o=go(&r,&b,.1); assert(!o.aux); o=go(&r,&b,60); assert(!o.closings);
    puts("PASS latch lost with a generator connected: it carries a sound output, a shorted one is cut off within 0.1 s");
    /* Restart of the controller after a key OFF, charger still attached. */
    for(int link=0;link<=56;link+=14){
        b=base; b.cell=4; b.load=link==56?0:15; r=fresh(link,&b); r.aux=ls_aux_boot(false);
        o=go(&r,&b,120); assert(!o.starts && !o.closings);
        b.plug=false; go(&r,&b,40); b.plug=true; o=go(&r,&b,5); assert(o.main && o.aux);
    }
    b=base; b.cell=4; r=fresh(0,&b); r.aux=ls_aux_boot(false); go(&r,&b,5); gesture(&r,&b); o=go(&r,&b,3); assert(o.main && o.aux);
    /* Restart in flight: the port closes again by itself. */
    b=base; b.cell=4; r=fresh(0,&b); r.main=true; r.aux=ls_aux_boot(false); o=go(&r,&b,2); assert(o.main && o.aux && !o.starts);
    /* Woken from deep sleep by the plug. */
    b=base; b.cell=4; r=fresh(0,&b); o=go(&r,&b,3); assert(o.main && o.aux);
    /* The same with a lock that survived the sleep: first gesture clears it, then plug again or start by key. */
    r=fresh(0,&b); r.app.seq.stage=LOCKED; o=go(&r,&b,60); assert(o.locked && !o.starts && !o.closings);
    gesture(&r,&b); o=go(&r,&b,60); assert(!o.locked && !o.starts && !o.closings);
    b.plug=false; go(&r,&b,1); b.plug=true; o=go(&r,&b,3); assert(o.main && o.aux);
    puts("PASS restart: an attached charger waits for the key or a new plug, port back at once in flight, lock kept through deep sleep");
    /* A source that can never be judged is given up after three attempts. */
    b=base; b.cell=4.2; b.end=58.01; b.src=58.8; b.load=15; r=fresh(0,&b); o=go(&r,&b,300);
    assert(!o.main && !o.closings && o.starts==3); printf("PASS source without a clear result: %d attempts, then off\n",o.starts);

    /* ---- External review of Rev 44 ---- */
    /* The gate driver is dead: the latch goes on, the main switch does not carry. By key and by the charger. */
    n=0;
    for(int key=0;key<2;key++) for(int load=0;load<=15;load+=5) for(double c=3.2;c<=4.2;c+=.2){
        b=base; b.cell=c; b.dead_gate=true; b.load=load; b.plug=!key; r=fresh(0,&b);
        if(key){ gesture(&r,&b); go(&r,&b,60); b.plug=true; }
        o=go(&r,&b,300); assert(o.main);
        assert(!o.closings); n++;
    }
    printf("PASS %u starts with a dead gate driver: the port never closes\n",n);
    /* SW_STATE stuck high from the start, or 40 ms after a SET without effect. */
    for(int late=0;late<2;late++) for(int e=0;e<4;e++){
        b=base; b.cell=4; b.no_latch=true; b.stuck=!late; b.port_err=e&1?1.01:.99; b.drop_err=e&2?1.01:.99;
        r=fresh(0,&b); r.aux=ls_aux_boot(false); if(late){ r.aux=ls_aux_boot(true); while(!go(&r,&b,.002).sets); go(&r,&b,.04); b.stuck=true; }
        o=go(&r,&b,120); assert(!o.closings && !o.main);
    }
    puts("PASS SW_STATE high without a closed main switch, 8 cases: port stays open");
    /* The latch comes on late and the main switch really carries: harmless, the port may close. */
    b=base; b.cell=4; b.load=0; b.no_latch=true; r=fresh(0,&b); while(!go(&r,&b,.002).sets); go(&r,&b,.04); r.main=true;
    o=go(&r,&b,4); assert(o.locked && o.aux && o.worst_up<=2.9 && !o.off_closed);
    /* SW_STATE drops out for one tick in flight: locked for the rest of the flight, the generator still comes back. */
    b=base; b.cell=4; r=fresh(0,&b); go(&r,&b,3); r.main=false; go(&r,&b,.002); r.main=true; go(&r,&b,1);
    assert(r.app.seq.stage==LOCKED && r.port); b.allow=false; go(&r,&b,1); assert(!r.port); b.allow=true; o=go(&r,&b,70); assert(o.aux && !o.off_closed);
    puts("PASS locked with the main switch carrying: the generator comes back after an interruption");
    /* Overcurrent trip in flight, generator at any current. It stays, the output stays up. */
    for(double a=.5;a<=20;a+=1.5){
        b=base; b.cell=4; b.limit=a; r=fresh(0,&b); o=go(&r,&b,3); assert(o.main && o.aux);
        r.main=false; double low=99; for(int k=0;k<600;k++){ o=go(&r,&b,1); assert(o.aux && !o.closings); low=fmin(low,r.link); } assert(low>=52);
    }
    puts("PASS trip in flight with 0.5 to 20 A from the generator: avionics supplied for 10 minutes, RT101 cool");
    /* Restart on the dock: contact bounce, one low reading, readings missing at the start. */
    n=0;
    for(int ms=50;ms<=250;ms+=2) for(int phase=0;phase<50;phase+=10){
        b=base; b.cell=4; r=fresh(0,&b); r.aux=ls_aux_boot(false); go(&r,&b,1+phase/1000.); b.plug=false; go(&r,&b,ms/1000.); b.plug=true;
        o=go(&r,&b,5); assert(!o.starts && !o.closings); n++;
    }
    for(int phase=0;phase<50;phase+=10){
        b=base; b.cell=4; r=fresh(0,&b); r.aux=ls_aux_boot(false); go(&r,&b,1+phase/1000.); b.plug=false; go(&r,&b,.36); b.plug=true;
        o=go(&r,&b,5); assert(o.main && o.aux);
    }
    r=(struct rig){.t=1000}; r.aux=ls_aux_boot(false); b.plug=false; go(&r,&b,.05); b.plug=true; o=go(&r,&b,20); assert(!o.starts && !o.closings);
    printf("PASS restart on the dock: %u interruptions up to 250 ms and one low first reading do not count as unplugged, 360 ms do\n",n);

    /* ---- External review of Rev 45 ---- */
    /* Voltage channel at the main switch stuck near zero, output empty or charged. No port, no main switch, no lock. */
    n=0;
    for(int mv=0;mv<=130;mv+=10) for(int link=0;link<=56;link+=14) for(int src=0;src<3;src++){
        b=base; b.cell=4; b.src=(double[]){51,56,58.8}[src]; b.fixed=mv?mv*.001:-1; b.load=link==56?0:15;
        r=fresh(link,&b); o=go(&r,&b,30); assert(!o.closings && !o.sets && !o.locked); n++;
    }
    printf("PASS %u cases with a stuck voltage channel: a charged looking output does not connect the port\n",n);
    /* Dead gate driver with a light load, the output stays up for a while. Source low or good, plugged in at any time. */
    n=0;
    for(double load=0;load<=1.5;load+=.1) for(int delay=0;delay<1000;delay+=100) for(int src=0;src<2;src++){
        b=base; b.cell=4; b.dead_gate=true; b.load=load; b.plug=false; b.src=src?58.8:51; r=fresh(0,&b); gesture(&r,&b);
        go(&r,&b,delay/1000.); b.plug=true; o=go(&r,&b,12); assert(o.main && !o.closings); n++;
    }
    printf("PASS %u cases with a dead gate driver and 0 to 1.5 W: port stays open\n",n);
    /* The plug bounces while the key switches off, the charger was seen for less than 0.3 s. It stays off. */
    n=0;
    for(int before=0;before<=400;before+=50) for(int gone=0;gone<=250;gone+=50){
        b=base; b.cell=4; b.plug=false; r=fresh(0,&b); gesture(&r,&b); assert(r.main); go(&r,&b,2);
        b.key=true; go(&r,&b,.2); b.key=false; go(&r,&b,.5); b.key=true;        /* the hold of 2 s starts here */
        go(&r,&b,2.2-before/1000.); b.plug=true; go(&r,&b,before/1000.);
        for(int k=0;k<1000 && r.main;k++) go(&r,&b,.002);
        b.plug=!gone; b.key=false; go(&r,&b,gone/1000.); b.plug=true; assert(!r.main);
        o=go(&r,&b,60); assert(!o.starts && !o.closings && !o.main); n++;
    }
    printf("PASS %u key OFFs with a bouncing plug: the aircraft stays off\n",n);
}
