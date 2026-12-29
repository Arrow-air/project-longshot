/* Longshot Rev 46. Alarm evaluation and auxiliary charge supervision.
 *
 * Flight rule of this project: the BMS never opens the main switch because of
 * cell voltage or temperature. The aircraft has to stay powered as long as
 * possible. ls_alarm therefore only reports. LS_LAND tells the flight
 * controller to land now. The hardware overcurrent trip acts as the pack fuse
 * and is separate. This file does not touch GPIO45, GPIO6 or GPIO7. ls_rest may
 * ask the button service for an OFF, on the ground only (see there).
 *
 * ls_aux controls the auxiliary charge switch (GPIO46, P08) only. Opening it
 * stops the charge current from that port and leaves the output untouched.
 *
 * Pure C11, no ESP-IDF calls. Times are milliseconds modulo 2^32.
 * The limits are starting values for the bench. Tune them on the first pack. */
#ifndef LONGSHOT_SUPERVISOR_H
#define LONGSHOT_SUPERVISOR_H
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "mosfet_ntc.h"
#include "port_rule.h"

#define LS_REV "46"          /* start-up message and log header */
enum { LS_CELLS=14, LS_TEMPS=4 };
enum ls_level { LS_OK, LS_WARN, LS_LAND };
/* Alarm bits, also bytes 1..2 of the CAN frame. */
enum ls_alarm_bit {
    LS_A_CELL_LOW     = 1<<0,   /* WARN */
    LS_A_CELL_EMPTY   = 1<<1,   /* LAND */
    LS_A_CELL_HIGH    = 1<<2,   /* LAND */
    LS_A_CELL_HOT     = 1<<3,   /* WARN */
    LS_A_CELL_TOO_HOT = 1<<4,   /* LAND */
    LS_A_FET_HOT      = 1<<5,   /* WARN */
    LS_A_FET_TOO_HOT  = 1<<6,   /* LAND */
    LS_A_CURRENT      = 1<<7,   /* WARN, above the 150 A pack rating */
    LS_A_IMBALANCE    = 1<<8,   /* WARN */
    LS_A_SENSOR       = 1<<9,   /* WARN, an NTC is open or shorted */
    LS_A_NO_DATA      = 1<<10,  /* WARN, no valid cell readings */
    LS_A_TRIPPED      = 1<<11,  /* LAND, output dropped without an OFF command */
    LS_A_CELL_COLD    = 1<<12,  /* WARN */
    LS_A_OFF_SOON     = 1<<13,  /* ls_rest switches off within 5 minutes, always with LAND */
    LS_A_SWITCH       = 1<<14   /* WARN, the latch is on but the main switch does not carry */
};
enum { LS_LAND_MASK = LS_A_CELL_EMPTY|LS_A_CELL_HIGH|LS_A_CELL_TOO_HOT|
                      LS_A_FET_TOO_HOT|LS_A_TRIPPED };

struct ls_limits {
    float cell_low, cell_empty, cell_high;      /* V */
    float hot, too_hot, cold;                   /* deg C, cells */
    float fet_hot, fet_too_hot;                 /* deg C, RT101 */
    float amps, imbalance;                      /* A, V */
    float drop;                                 /* V across a main switch that is on */
    uint32_t warn_ms, land_ms, amps_ms, blind_ms, drop_ms;
};
static const struct ls_limits ls_default_limits = {
    .cell_low=3.30f, .cell_empty=3.10f, .cell_high=4.25f,
    .hot=60, .too_hot=70, .cold=-10,
    .fet_hot=90, .fet_too_hot=105,
    .amps=150, .imbalance=0.15f, .drop=4,
    .warn_ms=3000, .land_ms=1000, .amps_ms=3000, .blind_ms=1000, .drop_ms=500
};
/* GATE_FB, U101 GPIO3 behind 5:1. The gate stands at 0 or at 11 to 12 V. */
static const float LS_GATE_ON=6.0f, LS_GATE_SCALE=5.0f;
struct ls_meas {
    uint32_t ms;
    bool fresh;                 /* cells and current below come from a valid scan */
    float cell[LS_CELLS];       /* V, muted readings */
    float amps;                 /* A, discharge positive */
    bool rough;                 /* reference broken, amps may be off by several ampere */
    float drop;                 /* V across the main switch, NAN if unknown */
    float temp[LS_TEMPS];       /* deg C, NAN when open or shorted */
    struct ls_fet_pair fet;     /* RT101 main bank, RT102 charge pair */
    bool main_on;               /* SW_STATE, output of the latch: on was asked for */
    bool gate_low;              /* gate of Q501 measured below LS_GATE_ON, false if unknown */
    bool tripped;               /* sequencer LOCKED after RUN */
};
struct ls_alarm {
    uint32_t since[15];
    uint16_t pending, active;   /* pending: condition true, delay running */
    enum ls_level level;
    float vmin, vmax, tmax;     /* summary for CAN, display and log */
};
static inline bool ls_hold(struct ls_alarm *a,unsigned bit,bool set,bool clear,
                           uint32_t now,uint32_t delay)
{
    unsigned i=0;
    while(!(bit>>i & 1u)) i++;
    if(set){
        if(!(a->pending & bit)){ a->pending|=(uint16_t)bit; a->since[i]=now; }
        if(now-a->since[i]>=delay) a->active|=(uint16_t)bit;
    } else {
        a->pending&=(uint16_t)~bit;
        if(clear) a->active&=(uint16_t)~bit;
    }
    return a->active & bit;
}
/* Call every 50..200 ms. LAND conditions stay latched while the main switch is
 * on, so the flight controller never sees the request disappear again. */
static inline enum ls_level ls_alarm_step(struct ls_alarm *a,
    const struct ls_limits *l,const struct ls_meas *m)
{
    bool keep=m->main_on;
    ls_hold(a,LS_A_NO_DATA,!m->fresh,m->fresh,m->ms,l->blind_ms);
    ls_hold(a,LS_A_TRIPPED,m->tripped,!m->tripped,m->ms,0);
    /* The latch only says that the main switch should be on. A dead gate driver
     * or gate supply leaves it open. The voltage across it shows that, or the
     * gate itself while a charger holds the output up. A warning and not LAND: a
     * broken divider looks the same and the aircraft flies on. */
    ls_hold(a,LS_A_SWITCH,m->main_on && (m->drop>l->drop || m->gate_low),
            !m->main_on || (m->drop<l->drop-.5f && !m->gate_low),m->ms,l->drop_ms);
    if(m->fresh){
        float lo=m->cell[0],hi=lo;
        for(int i=1;i<LS_CELLS;i++){
            if(m->cell[i]<lo) lo=m->cell[i];
            if(m->cell[i]>hi) hi=m->cell[i];
        }
        a->vmin=lo; a->vmax=hi;
        float t=NAN,tl=NAN; bool lost=false;
        for(int i=0;i<LS_TEMPS;i++){
            if(!isfinite(m->temp[i])){ lost=true; continue; }
            if(!(t>=m->temp[i])) t=m->temp[i];
            if(!(tl<=m->temp[i])) tl=m->temp[i];
        }
        a->tmax=t;
        if(m->fet.main.status!=LS_NTC_OK) lost=true;
        float f=m->fet.main.status==LS_NTC_OK ? m->fet.main.board_c : NAN;
        uint32_t w=l->warn_ms,c=l->land_ms;
        ls_hold(a,LS_A_CELL_LOW,lo<l->cell_low,lo>l->cell_low+.05f,m->ms,w);
        ls_hold(a,LS_A_CELL_EMPTY,lo<l->cell_empty,!keep && lo>l->cell_empty+.1f,m->ms,c);
        ls_hold(a,LS_A_CELL_HIGH,hi>l->cell_high,!keep && hi<l->cell_high-.05f,m->ms,c);
        /* A comparison with NAN is false: a dead sensor cannot raise or clear
         * a temperature alarm. It raises LS_A_SENSOR instead. */
        ls_hold(a,LS_A_CELL_HOT,t>l->hot,t<l->hot-5,m->ms,w);
        ls_hold(a,LS_A_CELL_TOO_HOT,t>l->too_hot,!keep && t<l->too_hot-10,m->ms,c);
        ls_hold(a,LS_A_CELL_COLD,tl<l->cold,tl>l->cold+3,m->ms,w);
        ls_hold(a,LS_A_FET_HOT,f>l->fet_hot,f<l->fet_hot-10,m->ms,w);
        ls_hold(a,LS_A_FET_TOO_HOT,f>l->fet_too_hot,!keep && f<l->fet_too_hot-15,m->ms,c);
        ls_hold(a,LS_A_CURRENT,m->amps>l->amps,m->amps<l->amps-10,m->ms,l->amps_ms);
        /* Load spreads the cells. Judge the balance near rest only. */
        bool rest=fabsf(m->amps)<20;
        ls_hold(a,LS_A_IMBALANCE,rest && hi-lo>l->imbalance,
                rest && hi-lo<l->imbalance-.03f,m->ms,w);
        ls_hold(a,LS_A_SENSOR,lost,!lost,m->ms,w);
    }
    a->level=a->active & LS_LAND_MASK ? LS_LAND : a->active ? LS_WARN : LS_OK;
    return a->level;
}

/* ---- Forgotten pack -----------------------------------------------------
 * An aircraft that was left switched on would drain the pack far below its
 * limit. The output is switched off after LS_REST_MS without a break in which a
 * cell was below LS_REST_CELL, the pack current below LS_REST_A in both
 * directions and the auxiliary port open.
 *
 * This cannot happen in flight: "land now" is active from the same voltage on,
 * and no flight lasts half an hour below it. The voltage is what protects a
 * flight with a current sensor that reads zero. The open port excludes a
 * generator that carries the load. Any missing reading starts the time again,
 * also a current that was measured without its reference (rough).
 *
 * Returns the time in this state, 0 if it does not apply. */
struct ls_rest { uint32_t since; bool on; };
enum { LS_REST_MS=1800000, LS_REST_NOTICE_MS=300000 };
static const float LS_REST_CELL=3.10f, LS_REST_A=2.0f;
static inline uint32_t ls_rest_step(struct ls_rest *s,const struct ls_meas *m,bool port_closed)
{
    bool rest=m->main_on && m->fresh && !m->rough && !port_closed && fabsf(m->amps)<LS_REST_A, low=false;
    for(int i=0;i<LS_CELLS;i++){
        if(!(m->cell[i]>1)) rest=false;
        if(m->cell[i]<LS_REST_CELL) low=true;
    }
    if(!rest || !low){ s->on=false; return 0; }
    if(!s->on){ s->on=true; s->since=m->ms; }
    return m->ms-s->since;
}

/* ---- CAN alarm frame ----------------------------------------------------
 * Standard 11-bit identifier. The VESC protocol and DroneCAN use extended
 * identifiers only, so it cannot collide with either. Sent every 200 ms in
 * every state. The receiver should treat a missing frame as a lost BMS.
 *   0    level: 0 ok, 1 warning, 2 land now
 *   1,2  alarm bits, little endian
 *   3,4  lowest cell in mV, little endian
 *   5    hottest cell sensor in deg C + 40, 255 unknown
 *   6    state of charge in %, 255 unknown
 *   7    bit 7 main switch on, bit 6 auxiliary charge switch on,
 *        bits 5..0 counter */
enum { LS_CAN_ALARM_ID=0x0B5, LS_CAN_ALARM_MS=200 };
static inline void ls_alarm_frame(uint8_t d[8],const struct ls_alarm *a,
                                  float soc,bool main_on,bool charge_on,unsigned n)
{
    float mv=a->vmin*1000; if(!(mv>0)) mv=0; if(mv>65535) mv=65535;
    uint16_t v=(uint16_t)(mv+.5f);
    d[0]=(uint8_t)a->level;
    d[1]=(uint8_t)a->active; d[2]=(uint8_t)(a->active>>8);
    d[3]=(uint8_t)v; d[4]=(uint8_t)(v>>8);
    d[5]=isfinite(a->tmax) && a->tmax>-40 && a->tmax<214 ? (uint8_t)(a->tmax+40.5f) : 255;
    d[6]=soc>=0 && soc<=1 ? (uint8_t)(soc*100+.5f) : 255;
    d[7]=(uint8_t)((main_on?0x80:0)|(charge_on?0x40:0)|(n&0x3F));
}

/* ---- Permission to switch the output on ---------------------------------
 * Checked at the button press and during the short precharge ramp only. Once
 * the latch is set this result has no effect. */
static inline bool ls_start_permit(const struct ls_meas *m)
{
    if(!m->fresh) return false;
    for(int i=0;i<LS_CELLS;i++)
        if(!(m->cell[i]>=2.8f && m->cell[i]<=4.28f)) return false;
    return true;
}

/* ---- Auxiliary charge port ----------------------------------------------
 * One rule: the port connects only while the main switch really conducts. The
 * latch is on, the gate of Q501 has voltage and at most LS_AUX_NEAR stands
 * across the switch (carries). There is no connection with the main switch off,
 * not even onto an output that looks charged: the driver of the port needs
 * milliseconds to turn its MOSFET on, into the empty capacitors of an aircraft
 * that is several times beyond the safe operating area, and a voltage channel
 * stuck at zero looks like a charged output.
 *
 * Dock. If a source waits at the port of an empty output, ls_aux_docked asks for
 * a start: precharge, then the source is measured (proof), then the main switch,
 * then the port. While the output still holds charge from the last run it waits,
 * the precharge core refuses that too. On an empty output the reading exceeds
 * the ADC range (port_rule.h) and only says that something may be there. Once the
 * precharge has brought the output up, the source can be judged. One that is dead
 * or more than LS_AUX_BELOW under the pack ends the attempt before the main switch
 * and is not tried again until it was unplugged or the output was started by key
 * (poor). The same after three attempts without a result.
 *
 * Blocked. After a key OFF, an acknowledged lock or a restart of the controller
 * the source has to be gone for LS_AUX_SEEN without a break, counted from the
 * first valid reading without it, or the output has to be started by key. A deep
 * sleep is only entered with nothing attached, so a source found after it is a
 * new one (ls_aux_boot).
 *
 * An existing connection depends on less, because a generator must not be cut off
 * in flight by a broken divider. It stays while the latch is on. If the latch goes
 * off it stays only after a trip (m->tripped) and while the output stands: the
 * motors are off then, the generator pushes its current into the pack through the
 * body diodes of the main switch and is the only supply of the avionics. RT101
 * ends that. A measured drop above LS_AUX_NEAR ends it at once, a missing reading
 * after LS_AUX_SEEN.
 *
 * locked: a failed start or a lost latch. No new connection, unless the main
 * switch carries: one short dropout of SW_STATE in flight locks the sequencer for
 * the rest of the flight, and the generator has to come back after a look.
 *
 * Look. The port reads pack voltage whenever its switch is closed, so the source
 * can only be seen with the switch open. It opens once for LS_AUX_LOOK, 10 s after
 * the last charge current. A generator that carries part of the flight load shows
 * no charge current either and must not be cut off again and again. If the source
 * is gone the port goes dead, otherwise the switch stays closed until charge
 * current flowed again. No look that could not connect again.
 *
 * Limits. Cell voltage counts only while the pack does not deliver
 * LS_AUX_NET_A or more: a pack that is being discharged cannot be overcharged,
 * and the generator is needed most then. RT102 at the charge pair counts
 * always. More than LS_AUX_MAX_A into the pack for a second opens the switch,
 * the next try follows after LS_AUX_REST. This limits the charge current of the
 * pack only. The sensor does not see what the source delivers straight to a
 * load: 40 A from the source with 20 A of load reads as 20 A. The source has to
 * limit its own current, F201 (40 A) is the only protection of the port.
 * Charging over the main terminals does not pass this switch.
 *
 * Nothing here switches the main switch off, not even when the charger is
 * unplugged: the aircraft may be leaving the dock at that moment. Only the key
 * does. It also opens the port, otherwise the charger would keep the output alive.
 *
 * pause: the button service asks for the port to open while it measures the
 * load before a key OFF. The step after it is the usual look. */
enum ls_aux_state { LS_AUX_IDLE, LS_AUX_ON, LS_AUX_LOOK_NOW, LS_AUX_HOLD };
enum { LS_AUX_SEEN=300, LS_AUX_QUIET=10000, LS_AUX_LOOK=100, LS_AUX_REST=60000,
       LS_AUX_ALLOW_AGE=3000,
       LS_AUX_SOLO=200,             /* latch off without a trip: the trip may be reported one call later */
       LS_AUX_OVER=1000,
       LS_AUX_GAP=150 };            /* three missed calls: time without a source starts again */
static const float LS_AUX_MIN_A=0.5f, LS_AUX_CELL_MAX=4.25f,
                   LS_AUX_FET_MAX=85.0f, LS_AUX_FET_BACK=70.0f,
                   LS_AUX_DIODE_MAX=90.0f, LS_AUX_DIODE_BACK=70.0f,
                   LS_AUX_NET_A=2.0f, LS_AUX_MAX_A=35.0f,
                   LS_AUX_EMPTY=0.82f;
struct ls_aux {
    enum ls_aux_state state;
    uint32_t since, quiet, solo, stood, prior, gone, under, waits, bare;
    bool seen, hot, blocked, looked, waiting, trying, up, proof, poor, away, off;
    unsigned tries;
};
static inline struct ls_aux ls_aux_boot(bool from_deep_sleep)
{ return (struct ls_aux){.blocked=!from_deep_sleep}; }
struct ls_aux_in {
    uint32_t ms;
    float port_v;               /* CHG_DET_ESP scaled, V against PACK- */
    float drop_v;               /* across the main switch, V, NAN if unknown */
    bool allow;                 /* charge decision of the BMS application */
    uint32_t allow_age;         /* ms since the application last renewed it */
    bool key_off;               /* one event: output switched off by key, or lock acknowledged */
    bool pause;                 /* keep the port open, the load is being measured */
    bool locked;                /* the start sequence is locked */
    const struct ls_meas *m;
};
/* True once cond held for LS_AUX_SEEN without a break or a gap between calls. */
static inline bool ls_aux_held(bool *run,uint32_t *from,bool cond,bool gap,uint32_t now)
{
    if(!cond){ *run=false; return false; }
    if(!*run || gap){ *run=true; *from=now; }
    return now-*from>=LS_AUX_SEEN;
}
static inline bool ls_aux_hot(struct ls_aux *s,const struct ls_meas *m,bool diodes)
{
    /* RT102 sits beside the charge pair, not on it. In the board model of Rev 42
     * 85 at the sensor means up to 162 in the MOSFET (limit 175) and up to 154
     * at the pads of F201. A backstop, measure it on the first board.
     * RT101 matters while the main switch is
     * open: the return current then runs through the main body diodes, about
     * 0.8 W per ampere. No reading means no charging. */
    if(m->fet.charge.status!=LS_NTC_OK || m->fet.main.status!=LS_NTC_OK) return true;
    float c=m->fet.charge.board_c,d=m->fet.main.board_c;
    if(c>LS_AUX_FET_MAX || (diodes && d>LS_AUX_DIODE_MAX)) s->hot=true;
    else if(c<LS_AUX_FET_BACK && d<LS_AUX_DIODE_BACK) s->hot=false;
    return s->hot;
}
static inline bool ls_aux_step(struct ls_aux *s,struct ls_aux_in i)
{
    const struct ls_meas *m=i.m;
    bool ok=i.allow && i.allow_age<=LS_AUX_ALLOW_AGE && m->fresh;
    if(ok && !(m->amps>=LS_AUX_NET_A))
        for(int k=0;k<LS_CELLS;k++) if(!(m->cell[k]<=LS_AUX_CELL_MAX)) ok=false;
    if(ls_aux_hot(s,m,!m->main_on || i.drop_v>LS_AUX_NEAR || m->gate_low)) ok=false;
    uint32_t t=i.ms-s->since;
    bool present=i.port_v>LS_AUX_V;                 /* something is plugged in */
    float pack=0; for(int k=0;k<LS_CELLS;k++) pack+=m->cell[k];
    bool up=i.drop_v<=LS_AUX_NEAR;                  /* output stands, false if the drop is NAN */
    bool carries=m->main_on && up && !m->gate_low;  /* latch, gate and voltage agree */
    if(up) s->stood=i.ms;
    enum ls_fit fit=ls_port_fit(i.port_v,i.drop_v,pack,carries);
    bool fits=fit==LS_FIT_YES && up;
    bool locked=(i.locked || m->tripped) && !carries;
    bool fell=i.drop_v>LS_AUX_NEAR || i.ms-s->stood>=LS_AUX_SEEN;
    bool gap=i.ms-s->prior>LS_AUX_GAP; s->prior=i.ms;
    /* The ADC returns a negative value if it cannot measure. That is no absence. */
    bool absent=ls_aux_held(&s->away,&s->gone,i.port_v>=0 && !present,gap,i.ms);
    if(i.key_off){
        s->state=LS_AUX_IDLE; s->since=i.ms; s->seen=s->waiting=s->trying=s->up=s->proof=false;
        s->blocked=true; s->away=false;
        return false;                   /* the port is readable from the next call */
    }
    if(s->blocked){
        if(carries || absent) s->blocked=false;
        else ok=false;
    }
    /* The port reads far less than the drop: nothing is plugged in. */
    bool bare=ls_aux_held(&s->off,&s->bare,i.drop_v>=10 && i.port_v>=0 && i.port_v<i.drop_v/2,gap,i.ms);
    if(carries || fits || bare){
        s->trying=s->up=s->poor=false; s->tries=0;
    } else if(s->trying && up){
        if(fit==LS_FIT_NO){ s->trying=s->up=false; s->poor=true; }
        else s->up=true;
    } else if(s->up){                   /* came up, but the source stayed unknown */
        s->trying=s->up=false;
        if(++s->tries>=3) s->poor=true;
    }
    if(s->state==LS_AUX_IDLE && ok && !locked && fit!=LS_FIT_NO && !s->poor && !m->main_on &&
       i.drop_v>=pack*LS_AUX_EMPTY){
        if(!s->waiting){ s->waiting=true; s->waits=i.ms; }
        s->trying=true;
    } else s->waiting=false;
    s->proof=s->state==LS_AUX_IDLE && ok && !locked && fits && !m->main_on;
    if(locked){
        s->seen=false;
        if(s->state!=LS_AUX_ON || fell){ s->state=LS_AUX_IDLE; s->since=i.ms; return false; }
    }
    if(i.pause){
        if(s->state==LS_AUX_ON) s->state=LS_AUX_LOOK_NOW;
        if(s->state==LS_AUX_LOOK_NOW) s->since=i.ms;    /* the look starts when the pause ends */
        s->seen=false;
        return false;
    }
    switch(s->state){
    case LS_AUX_IDLE:
        if(!fits || !ok || !carries) s->seen=false;
        else if(!s->seen){ s->seen=true; s->since=i.ms; }
        else if(t>=LS_AUX_SEEN){ s->state=LS_AUX_ON; s->since=s->quiet=s->solo=s->under=i.ms; s->looked=false; }
        break;
    case LS_AUX_ON:
        if(!ok){ s->state=LS_AUX_HOLD; s->since=i.ms; s->seen=false; break; }
        if(!(m->amps<-LS_AUX_MAX_A)) s->under=i.ms;
        else if(i.ms-s->under>=LS_AUX_OVER){
            s->state=LS_AUX_HOLD; s->since=i.ms; s->seen=false; break;
        }
        if(m->amps<-LS_AUX_MIN_A){ s->quiet=i.ms; s->looked=false; }
        if(m->main_on || m->tripped) s->solo=i.ms;
        else if(i.ms-s->solo>=LS_AUX_SOLO){ s->state=LS_AUX_IDLE; s->since=i.ms; s->seen=false; break; }
        if(carries && !s->looked && i.ms-s->quiet>=LS_AUX_QUIET){ s->state=LS_AUX_LOOK_NOW; s->since=i.ms; }
        break;
    case LS_AUX_LOOK_NOW:
        if(t>=LS_AUX_LOOK){
            s->seen=false; s->since=s->quiet=s->solo=s->under=i.ms;
            s->state=fits && ok && carries ? LS_AUX_ON : LS_AUX_IDLE;
            s->looked=true;
        }
        break;
    case LS_AUX_HOLD:
        /* Stopped with a charger attached: full, too hot, too much current or a fault. */
        if(t>=LS_AUX_REST || (t>=LS_AUX_LOOK && !present)){
            s->state=LS_AUX_IDLE; s->seen=false;
        }
        break;
    }
    return s->state==LS_AUX_ON;
}

/* A source waits at the port of an empty output. True for one call per second,
 * each one is a single start attempt with all checks of the precharge core. It
 * reaches the main switch only while proof is set. A failed start locks as with
 * the key. */
static inline bool ls_aux_docked(const struct ls_aux *s,const struct ls_meas *m,
                                 uint32_t period_ms)
{
    uint32_t t=m->ms-s->waits;
    return s->waiting && t>=LS_AUX_SEEN && (t-LS_AUX_SEEN)%1000<period_ms;
}

/* ---- Sleep decision ------------------------------------------------------
 * Deep sleep only with the main switch open and nothing attached. */
struct ls_idle {
    bool main_on, starting, charger, connected, balancing, busy;
    enum ls_level level;
    float amps;
    uint32_t idle_ms;           /* time since the last key, charger or CAN use */
};
enum { LS_SLEEP_AFTER_MS=60000 };
static inline bool ls_may_sleep(struct ls_idle i)
{
    return !i.main_on && !i.starting && !i.charger && !i.connected &&
           !i.balancing && !i.busy && fabsf(i.amps)<1 &&
           i.idle_ms>=LS_SLEEP_AFTER_MS;
}
#endif
