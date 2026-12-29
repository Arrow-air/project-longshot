/* Longshot 14S9P Rev 46. Control core, no automatic arming. Bench test pending.
   Call once per fresh, calibrated sample, normally every 1..5 ms.
   All millivolts are referred to the actual high voltage nodes.
   Command, qualification and sample validity come from the supervisor.

   The path is sized for avionics that already draw power during the ramp
   (design value 15 W). Rev 38: R529 and R530 are 3.9 ohm in series, 7.87 ohm
   with the MOSFET and fuse. A constant 15 W load then leaves a steady drop of
   2.0 V at 58.8 V and 3.0 V at 42 V, so a percentage limit near zero can never
   be met. The ramp is complete when the drop is at most PC_DROP_MAX and has
   settled: it moved by no more than PC_SETTLE within PC_DWELL. That separates a
   loaded output from one that is still charging.

   The ramp also ends when one resistor has taken PC_ENERGY. The curve of the
   SMW3 allows 218 W for 32 ms (6.9 J, 1000 pulses). 4.7 mF takes 4.0 J per
   resistor.

   A shorted output is recognised earlier. PC_SHORT_AT after the start of the
   ramp the drop must be below PC_SHORT_PCT of the pack voltage. 4.7 mF stands
   at 58 % then, 10 mF at 78 %, a short at 100 %. One resistor has taken 4.4 J
   at 58.8 V, and 6.3 J if the tick at that moment comes 10 ms late.*/
#pragma once
#include <stdint.h>
#include <stdbool.h>
enum { PC_DROP_MAX=4000,   /* mV left across the main switch at SET */
       PC_DROP_HYST=500,   /* mV, extra room once SET was accepted */
       PC_SETTLE=500,      /* mV change allowed within one dwell */
       PC_DWELL=20,        /* ms */
       PC_ENERGY=6500000,  /* uJ in one resistor during one ramp */
       PC_SHORT_AT=20,     /* ms after the start of the ramp */
       PC_SHORT_PCT=90,    /* % of pack voltage still across the switch: a short */
       PC_UJ_DIV=15881,    /* mV^2*ms to uJ: (7.87 ohm)^2 / 3.9 ohm * 1000 */
       PC_STUCK=250,       /* ms in RAMP without any progress, second line */
       PC_POWER=160,       /* ms gate supply lead before GPIO7. The 12 V gate
                              rail needs 48..72 ms, so the drop across the
                              switch follows Q506 from the first ms on */
       PC_POWER_END=260,
       PC_PROOF=330,       /* ms in RAMP without proof of the source */
       PC_LAST_SET=380, PC_END=420, PC_REFUSE=60 };
enum pc_stage { BOOT, IDLE, POWER, RAMP, SET_PULSE, CONFIRM, RUN, LOCKED };
struct pc_input {
    uint32_t ms, pack_mv, gate_mv, drop_mv;
    bool valid, permit, request, latched;
    /* Start asked for by a source at the charge port. The main switch is only
       closed once proof is set: the source was measured with the output up and
       fits. Without it the start ends PC_PROOF after the start of the ramp,
       unlocked. A pack without an aircraft has almost no capacitance at its
       output, the drop then collapses between two samples. That is accepted
       here, a start by key still demands a visible ramp. */
    bool dock, proof;
};
struct pc_output { bool gate18, pre7, set6; };
struct pc {
    enum pc_stage stage;
    uint32_t entered, ramp_start, prior, baseline, low_since, low_ref, energy;
    unsigned good;
    bool ready, progress, refused;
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
            s->stage=POWER; s->entered=i.ms; s->ready=false; s->refused=false;
        } else s->ready=false;
    }
    if (active) {
        bool valid=i.valid && i.permit && i.request && dt<=10 &&
                   i.pack_mv>=35000 && i.pack_mv<=59500 &&
                   i.gate_mv<=63000 && i.drop_mv<=63000;
        bool supply=valid && i.gate_mv*100>=i.pack_mv*95 &&
                    i.gate_mv*100<=i.pack_mv*105 && i.drop_mv*100<=i.pack_mv*105;
        /* A late tick or a missing sample says nothing about the hardware.
           Before SET: drop the outputs and allow another try. After SET: the
           latch feedback decides. */
        bool blind=dt>10 || !i.valid;
        if (blind && s->stage<=RAMP && !i.latched) {
            s->stage=IDLE; s->ready=false; s->refused=true;
        }
        else if (blind && s->stage>RAMP && i.latched) s->stage=RUN;
        else if (!valid || (s->stage<=RAMP && i.latched)) s->stage=LOCKED;
        else if (s->stage==POWER) {
            if (age>=PC_POWER_END) s->stage=LOCKED;
            else if (age>=PC_POWER && supply && i.drop_mv*100>=i.pack_mv*80) {
                s->baseline=i.pack_mv; s->stage=RAMP;
                s->ramp_start=i.ms; s->good=0; s->energy=0; s->progress=false;
            } else if (age>=PC_REFUSE && supply && i.drop_mv*100<i.pack_mv*80) {
                /* The output still holds charge from the last run. No switch
                   has moved yet, so refuse this start instead of locking. */
                s->stage=IDLE; s->refused=true;
            }
        } else if (!supply || i.ms-s->ramp_start>=PC_END ||
                   i.pack_mv*100<s->baseline*95 || i.pack_mv*100>s->baseline*105)
            s->stage=LOCKED;
        else if (s->stage==RAMP) {
            if (i.drop_mv*100>=i.pack_mv*15 && i.drop_mv*100<=i.pack_mv*75)
                s->progress=true;
            if (i.dock && i.drop_mv*100<i.pack_mv*15) s->progress=true;
            s->energy+=(uint32_t)((uint64_t)i.drop_mv*i.drop_mv*dt/PC_UJ_DIV);
            bool shorted=i.ms-s->ramp_start>=PC_SHORT_AT &&
                         i.drop_mv*100>=i.pack_mv*PC_SHORT_PCT;
            if (shorted || s->energy>=PC_ENERGY ||
                (!s->progress && i.ms-s->ramp_start>=PC_STUCK)) s->stage=LOCKED;
            else if (i.drop_mv>PC_DROP_MAX || !s->progress) s->good=0;
            else if (dt) {
                uint32_t moved=i.drop_mv>s->low_ref ? i.drop_mv-s->low_ref
                                                    : s->low_ref-i.drop_mv;
                if (!s->good) { s->low_since=i.ms; s->low_ref=i.drop_mv; }
                s->good++;
                if (i.ms-s->low_since>=PC_DWELL) {
                    if (s->good<3 || moved>PC_SETTLE) {
                        /* still charging: start the next dwell from here */
                        s->good=1; s->low_since=i.ms; s->low_ref=i.drop_mv;
                    } else if (i.dock && !i.proof) {
                        if (i.ms-s->ramp_start>=PC_PROOF) {
                            s->stage=IDLE; s->ready=false; s->refused=true;
                        }
                    } else if (i.ms-s->ramp_start>=PC_LAST_SET) s->stage=LOCKED;
                    else { s->stage=SET_PULSE; s->entered=i.ms; }
                }
            }
        } else if (i.drop_mv>PC_DROP_MAX+PC_DROP_HYST) s->stage=LOCKED;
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
