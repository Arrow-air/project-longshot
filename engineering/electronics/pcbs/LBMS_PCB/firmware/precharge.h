/* Longshot 14S9P Rev 22. Experimental control core, no automatic arming.
   Call once per fresh, calibrated sample, normally every 1..5 ms.
   All millivolts are referred to the actual high voltage nodes.
   Command, qualification and sample validity come from the supervisor. */
#pragma once
#include <stdint.h>
#include <stdbool.h>
enum pc_stage { BOOT, IDLE, POWER, RAMP, SET_PULSE, CONFIRM, RUN, LOCKED };
struct pc_input {
    uint32_t ms, pack_mv, gate_mv, drop_mv;
    bool valid, permit, request, latched;
};
struct pc_output { bool gate18, pre7, set6; };
struct pc {
    enum pc_stage stage;
    uint32_t entered, ramp_start, prior, baseline, low_since;
    unsigned good;
    bool ready, progress;
};
static inline struct pc_output pc_step(struct pc *s, struct pc_input i) {
    uint32_t dt = i.ms - s->prior, age = i.ms - s->entered;
    s->prior = i.ms;
    bool active = s->stage>=POWER && s->stage<=CONFIRM;
    if (s->stage==BOOT) {
        s->stage=i.latched ? RUN : IDLE;
        s->ready=false;
    }
    if (s->stage==RUN && !i.latched) s->stage=LOCKED;
    if (s->stage==IDLE) {
        if (i.latched) s->stage=RUN;
        else if (!i.request) s->ready=true;
        else if (s->ready && i.permit && i.valid) {
            s->stage=POWER; s->entered=i.ms; s->ready=false;
        } else s->ready=false;
    }
    if (active) {
        bool valid=i.valid && i.permit && i.request && dt<=10 &&
                   i.pack_mv>=35000 && i.pack_mv<=59500 &&
                   i.gate_mv<=63000 && i.drop_mv<=63000;
        bool supply=valid && i.gate_mv*100>=i.pack_mv*95 &&
                    i.gate_mv*100<=i.pack_mv*105 && i.drop_mv*100<=i.pack_mv*105;
        if (!valid || (s->stage<=RAMP && i.latched)) s->stage=LOCKED;
        else if (s->stage==POWER) {
            if (age>=100) s->stage=LOCKED;
            else if (age>=20 && supply && i.drop_mv*100>=i.pack_mv*80) {
                s->baseline=i.pack_mv; s->stage=RAMP;
                s->ramp_start=i.ms; s->good=0; s->progress=false;
            }
        } else if (!supply || i.ms-s->ramp_start>=420 ||
                   i.pack_mv*100<s->baseline*95 || i.pack_mv*100>s->baseline*105)
            s->stage=LOCKED;
        else if (s->stage==RAMP) {
            if (i.drop_mv*100>=i.pack_mv*15 && i.drop_mv*100<=i.pack_mv*75)
                s->progress=true;
            if (i.drop_mv*100>i.pack_mv*3 || !s->progress) s->good=0;
            else if (dt) {
                if (!s->good) s->low_since=i.ms;
                if (++s->good>=3 && i.ms-s->low_since>=10) {
                    if (i.ms-s->ramp_start>=380) s->stage=LOCKED;
                    else { s->stage=SET_PULSE; s->entered=i.ms; }
                }
            }
        } else if (i.drop_mv*100>i.pack_mv*3) s->stage=LOCKED;
        else if (s->stage==SET_PULSE && age>=2) s->stage=CONFIRM;
        else if (s->stage==CONFIRM) {
            if (i.latched) s->stage=RUN;
            else if (age>=25) s->stage=LOCKED;
        }
    }
    /* GPIO45 is never pulsed by this sequencer, including after a reboot.
       Gate hold after RUN is provided by U501 through R313. LOCKED means
       no further SET. Read SW_STATE separately before assuming isolation. */
    return (struct pc_output){s->stage>=POWER && s->stage<=CONFIRM,
      s->stage>=RAMP && s->stage<=CONFIRM,s->stage==SET_PULSE};
}
