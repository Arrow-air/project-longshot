/* Longshot Rev 46. Single owner of SW701 and the four control outputs.
 * Zero-initialize once after configuring the PCB GPIOs. Tick at 1..5 ms.
 * Times are milliseconds modulo 2^32. The output starts by key, or by itself
 * for a charger at the auxiliary port (docked), whose port only closes once the
 * main switch is on. It is switched off
 * by key, or for a forgotten pack on the ground (rest, supervisor.h). Both are
 * refused while the pack carries LS_OFF_MAX_A or
 * more in either direction: a flying aircraft must not lose its supply by a
 * mistake, and a bulk charger must not push its current through the body
 * diodes. A source at the auxiliary port could hide the load, so the port is
 * opened during the measurement. If that is not confirmed within LS_CHECK_MS,
 * the last valid reading counts, and without one the key decides.
 *
 * rest has to hold until the reset itself. The check ends at once if it is
 * withdrawn, if a reading is missing or reaches LS_OFF_REST_A, or if the two
 * scans do not arrive in time. The supervisor then starts its time again, and
 * no new check begins before it has done so.
 *
 * LOCKED (failed start, trip) is acknowledged by the start gesture. That only
 * clears the lock. The next gesture starts with all checks. */
#ifndef LONGSHOT_BUTTON_APP_H
#define LONGSHOT_BUTTON_APP_H
#include "precharge.h"
#include "mosfet_ntc.h"
#include "port_rule.h"

enum ls_key_state { LS_RELEASE, LS_READY, LS_TAP, LS_WINDOW, LS_HOLD };
enum ls_action { LS_NONE, LS_STATUS, LS_START, LS_INHIBITED, LS_OFF,
                 LS_OFF_ACK, LS_OFF_FAULT, LS_TIMING_FAULT, LS_WRITE_FAULT,
                 LS_AUTO_START, LS_OFF_CHECK, LS_OFF_REFUSED, LS_UNLOCKED };
enum { LS_DEBOUNCE_MS=25, LS_TAP_MIN=50, LS_TAP_MAX=500,
       LS_WINDOW_MS=2000, LS_HOLD_MS=2000, LS_RESET_MS=20,
       LS_LOW_MS=20, LS_OFF_TIMEOUT_MS=100,
       LS_CHECK_MS=1000, LS_CHECK_SCANS=2 };
static const float LS_OFF_MAX_A=5.0f,    /* the key is refused from here on */
                   LS_OFF_REST_A=2.0f,   /* a forgotten pack from here on */
                   LS_OFF_SANE_A=300.0f; /* above the hardware trip: a broken sensor */
struct ls_key {
    enum ls_key_state state;
    uint32_t since, edge;
    bool raw, down;
};
struct ls_app {
    struct pc seq;
    struct ls_key key;
    uint32_t prior, off_since, low_since;
    bool active, prior_q, stopping, low_seen, fault_at_off, write_fault;
    bool checking, port_open;           /* load check before OFF */
    uint32_t check_since, check_scan, check_count;
    bool dock;                          /* running start was asked for by the port */
    bool resting;                       /* this OFF was asked for by the supervisor */
    bool rested;                        /* this request of the supervisor was used */
};
struct ls_sample {
    int drop_pin_mv, gate_pin_mv;       /* ADC pins 1 and 2, calibrated mV */
    int port_pin_mv;                    /* ADC pin 4, read with the two above, divider at P08 */
    uint32_t sum_mv;                    /* independent LTC6813 cell sum */
    bool valid, permit;                 /* live qualification for start only */
    bool docked;                        /* source at the port, output empty */
    bool proof;                         /* measured with the output up, it fits */
    bool auto_start;                    /* switch on for it, one attempt */
    bool rest;                          /* forgotten pack: switch off if nothing draws current */
    float gpio[9], vref2;               /* same AUX scan, in V */
    bool aux_valid;                     /* fresh, settled and PEC verified */
    float amps;                         /* pack current of that scan, A */
    uint32_t scan;                      /* changes with every valid scan */
    bool aux_open;                      /* the auxiliary charge switch is open */
};
struct ls_output {
    struct pc_output drive;
    bool reset45;
    enum ls_action action;
    bool pause_aux;                     /* open the auxiliary port and keep it open */
    struct ls_fet_pair temperatures;
};
static inline void ls_discard(struct ls_key *k,uint32_t now,bool pressed)
{
    *k=(struct ls_key){.raw=pressed,.down=pressed,.edge=now};
}
/* One debounced tap posts status. A qualifying second hold posts exactly
 * one event. Both edge times refer to the first sample of the stable level. */
static inline enum ls_action ls_button(struct ls_key *k,uint32_t now,
                                       bool raw,bool q)
{
    if(raw!=k->raw){ k->raw=raw; k->edge=now; }
    uint32_t stable=now-k->edge;
    if(k->state==LS_RELEASE){
        if(!raw && stable>=LS_DEBOUNCE_MS){ k->state=LS_READY; k->down=false; }
        return LS_NONE;
    }
    bool edge=raw!=k->down && stable>=LS_DEBOUNCE_MS;
    if(edge) k->down=raw;
    switch(k->state){
    case LS_READY:
        if(edge && raw){ k->state=LS_TAP; k->since=k->edge; }
        break;
    case LS_TAP:
        if(edge && !raw){
            uint32_t duration=k->edge-k->since;
            if(duration>=LS_TAP_MIN && duration<=LS_TAP_MAX){
                k->state=LS_WINDOW; k->since=k->edge;
                return LS_STATUS;
            }
            k->state=LS_READY;
        } else if(now-k->since>LS_TAP_MAX+LS_DEBOUNCE_MS) ls_discard(k,now,raw);
        break;
    case LS_WINDOW:
        if(edge && raw){
            if(k->edge-k->since<=LS_WINDOW_MS){
                k->state=LS_HOLD; k->since=k->edge;
            } else ls_discard(k,now,raw);
        } else if(now-k->since>LS_WINDOW_MS+LS_DEBOUNCE_MS)
            ls_discard(k,now,raw);
        break;
    case LS_HOLD:
        if(edge && !raw) ls_discard(k,now,raw);
        else if(raw && stable>=LS_DEBOUNCE_MS && now-k->since>=LS_HOLD_MS){
            ls_discard(k,now,true);
            return q ? LS_OFF : LS_START;
        }
        break;
    default: ls_discard(k,now,raw); break;
    }
    return LS_NONE;
}

static inline struct ls_output ls_step(struct ls_app *s,uint32_t now,
                                       bool pressed,bool q,struct ls_sample m)
{
    struct ls_output o={0};
    o.temperatures=ls_fet_read(m.gpio,m.vref2,m.aux_valid);
    bool gap=s->active && now-s->prior>10;
    bool changed=!s->active || q!=s->prior_q;
    s->active=true; s->prior=now; s->prior_q=q;
    bool busy=s->seq.stage>=POWER && s->seq.stage<=CONFIRM;
    if(gap || changed || busy || s->stopping || s->checking || s->write_fault){
        ls_discard(&s->key,now,pressed);
    } else o.action=ls_button(&s->key,now,pressed,q);
    if(s->write_fault){ o.action=LS_WRITE_FAULT; return o; }
    if(o.action==LS_START && s->seq.stage==LOCKED){
        s->seq=(struct pc){.stage=IDLE};
        o.action=LS_UNLOCKED;
        return o;
    }
    if(!q) s->checking=false;           /* the output dropped by itself */
    if(!m.rest) s->rested=false;
    bool rest=o.action==LS_NONE && m.rest && !s->rested && q && !s->checking && !s->stopping &&
              s->seq.stage==RUN;
    if(rest) s->rested=true;
    if(o.action==LS_OFF || rest){
        o.action=LS_OFF_CHECK; s->resting=rest;
        s->checking=true; s->port_open=false; s->check_since=now;
    }
    if(s->checking){
        /* Two scans that ended after the port was seen open: the second one
         * also began after it. A source can hide a load but never fake one, so
         * at the end of the time a valid reading of LS_OFF_MAX_A or more
         * refuses even if the port was not seen open. */
        bool sane=m.aux_valid && fabsf(m.amps)<LS_OFF_SANE_A;
        bool loaded=sane && fabsf(m.amps)>=(s->resting ? LS_OFF_REST_A : LS_OFF_MAX_A);
        bool late=now-s->check_since>=LS_CHECK_MS, stay=late && loaded, go=late && !stay;
        o.pause_aux=true;
        if(m.aux_valid && m.aux_open){
            if(!s->port_open){
                s->port_open=true; s->check_scan=m.scan; s->check_count=0;
            } else if(m.scan!=s->check_scan){
                s->check_scan=m.scan; s->check_count++;
            }
            if(s->check_count>=LS_CHECK_SCANS && sane){ go=!loaded; stay=loaded; }
        }
        if(s->resting && (late || loaded || !sane || !m.rest || !m.aux_open)){ go=false; stay=true; }
        if(stay){ s->checking=false; o.pause_aux=false; o.action=LS_OFF_REFUSED; }
        if(go){ s->checking=false; o.action=LS_OFF; }
    }
    if(o.action==LS_OFF){
        s->stopping=true; s->off_since=now; s->low_seen=false;
        s->fault_at_off=s->seq.stage==LOCKED;
        s->seq.stage=LOCKED;
    }
    if(s->stopping){
        /* Never drive SET or precharge together with a requested reset.
         * A deliberate OFF can be issued locally without a CAN link. */
        uint32_t elapsed=now-s->off_since;
        if(gap || elapsed>=LS_OFF_TIMEOUT_MS){
            s->stopping=false; o.action=LS_OFF_FAULT;
        } else if(elapsed<LS_RESET_MS) o.reset45=true;
        else if(q) s->low_seen=false;
        else if(!s->low_seen){s->low_seen=true; s->low_since=now;}
        else if(now-s->low_since>=LS_LOW_MS){
            s->stopping=false; o.action=LS_OFF_ACK;
            if(!s->fault_at_off) s->seq=(struct pc){.stage=IDLE};
            ls_discard(&s->key,now,pressed);
        }
        return o;
    }
    bool valid=m.valid && m.drop_pin_mv>=0 && m.drop_pin_mv<=1950 &&
               m.gate_pin_mv>=0 && m.gate_pin_mv<=1950 &&
               m.sum_mv>=35000 && m.sum_mv<=59500 &&
               m.drop_pin_mv*33<=63000 && m.gate_pin_mv*33<=63000;
    bool start=o.action==LS_START;
    if(start && (!m.permit || !valid || s->seq.stage!=IDLE || !s->seq.ready)){
        start=false; o.action=LS_INHIBITED;
    }
    if(start) s->dock=false;
    /* Never without a charger that waits at its port. */
    if(!start && o.action==LS_NONE && m.auto_start && m.docked && m.permit &&
       valid && !q && s->seq.stage==IDLE && s->seq.ready){
        start=true; s->dock=true; o.action=LS_AUTO_START;
    }
    /* Maintain an accepted request across release. pc_step owns every
     * precharge qualification, timeout, SET pulse and confirmation. */
    struct pc_input i={.ms=now,.pack_mv=m.sum_mv,
        .gate_mv=valid?33u*(uint32_t)m.gate_pin_mv:0,
        .drop_mv=valid?33u*(uint32_t)m.drop_pin_mv:0,
        .valid=valid,.permit=m.permit,.request=busy || start,.latched=q,
        .dock=s->dock,
        /* The supervisor judges every 50 ms, the newest ADC readings decide in this tick. */
        .proof=m.proof && valid && ls_port_fit(m.port_pin_mv*.001f*LS_PORT_SCALE,
            m.drop_pin_mv*.033f,m.sum_mv*.001f,false)==LS_FIT_YES};
    o.drive=pc_step(&s->seq,i);
    /* Output still charged from the last run: refused, not locked. */
    if(busy && s->seq.stage==IDLE && s->seq.refused) o.action=LS_INHIBITED;
    if(gap && busy) o.action=LS_TIMING_FAULT;
    return o;
}
#endif
