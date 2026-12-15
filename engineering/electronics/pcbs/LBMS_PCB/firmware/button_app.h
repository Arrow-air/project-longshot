/* Longshot Rev 36. Single owner of SW701 and the four control outputs.
 * Zero-initialize once after configuring the PCB GPIOs. Tick at 1..5 ms.
 * Times are milliseconds modulo 2^32. No remote or automatic start. */
#ifndef LONGSHOT_BUTTON_APP_H
#define LONGSHOT_BUTTON_APP_H
#include "precharge.h"
#include "mosfet_ntc.h"

enum ls_key_state { LS_RELEASE, LS_READY, LS_TAP, LS_WINDOW, LS_HOLD };
enum ls_action { LS_NONE, LS_STATUS, LS_START, LS_INHIBITED, LS_OFF,
                 LS_OFF_ACK, LS_OFF_FAULT, LS_TIMING_FAULT, LS_WRITE_FAULT };
enum { LS_DEBOUNCE_MS=25, LS_TAP_MIN=50, LS_TAP_MAX=500,
       LS_WINDOW_MS=2000, LS_HOLD_MS=2000, LS_RESET_MS=20,
       LS_LOW_MS=20, LS_OFF_TIMEOUT_MS=100 };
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
};
struct ls_sample {
    int drop_pin_mv, gate_pin_mv;       /* ADC pins 1 and 2, calibrated mV */
    uint32_t sum_mv;                    /* independent LTC6813 cell sum */
    bool valid, permit;                 /* live qualification for start only */
    float gpio[9], vref2;               /* same AUX scan, in V */
    bool aux_valid;                     /* fresh, settled and PEC verified */
};
struct ls_output {
    struct pc_output drive;
    bool reset45;
    enum ls_action action;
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
    if(gap || changed || busy || s->stopping || s->write_fault ||
       (s->seq.stage==LOCKED && !q)){
        ls_discard(&s->key,now,pressed);
    } else o.action=ls_button(&s->key,now,pressed,q);
    if(s->write_fault){ o.action=LS_WRITE_FAULT; return o; }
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
    /* Maintain an accepted request across release. pc_step owns every
     * precharge qualification, timeout, SET pulse and confirmation. */
    struct pc_input i={.ms=now,.pack_mv=m.sum_mv,
        .gate_mv=valid?33u*(uint32_t)m.gate_pin_mv:0,
        .drop_mv=valid?33u*(uint32_t)m.drop_pin_mv:0,
        .valid=valid,.permit=m.permit,.request=busy || start,.latched=q};
    o.drive=pc_step(&s->seq,i);
    if(gap && busy) o.action=LS_TIMING_FAULT;
    return o;
}
#endif
