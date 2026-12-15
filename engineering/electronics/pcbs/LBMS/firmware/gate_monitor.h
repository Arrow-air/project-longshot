#ifndef LONGSHOT_GATE_MONITOR_H
#define LONGSHOT_GATE_MONITOR_H
#include <stdint.h>
#include <stdbool.h>
#include <math.h>

/* Rev 27. Telemetry only. Estimate at Q501 relative to LTC V-, not Vgs. */
enum gate_status { GATE_NO_SAMPLE, GATE_SETTLING, GATE_LOW, GATE_HIGH,
                   GATE_DISAGREES, GATE_OUT_OF_BAND };
struct gate_reading { enum gate_status status; float gate_v; };
/* All times use the same monotonic microsecond clock. span_us bounds
   acquisition start through completion. Include scheduler latency. */
static inline struct gate_reading gate_observe(
    float aux3_v, bool cycle_ok, int64_t done_us, int64_t now_us,
    int64_t span_us, int64_t max_age_us, bool latch, int64_t stable_since_us)
{
    struct gate_reading r = { GATE_NO_SAMPLE, NAN };
    if (!cycle_ok || !isfinite(aux3_v) || aux3_v < 0 || aux3_v > 5 ||
        done_us <= 0 || now_us < done_us || span_us <= 0 || span_us > done_us ||
        max_age_us < span_us || now_us - done_us > max_age_us - span_us ||
        stable_since_us < 0 || stable_since_us > now_us) return r;
    if (done_us - span_us - stable_since_us < 20000) {
        r.status = GATE_SETTLING;
        return r;
    }
    r.gate_v = aux3_v * 5.0f;
    /* Provisional bands for bench evaluation, not switching limits. */
    if (r.gate_v <= 1.0f) r.status = latch ? GATE_DISAGREES : GATE_LOW;
    else if (r.gate_v >= 10.0f && r.gate_v <= 13.0f)
        r.status = latch ? GATE_HIGH : GATE_DISAGREES;
    else r.status = GATE_OUT_OF_BAND;
    return r;
}
/* Include after the LTC6813 driver header. Use a single local snapshot. */
#define LONGSHOT_GATE_SNAPSHOT(d,now,span,age,latch,since) \
    gate_observe((d).v_gpio[2], (d).cycles != 0 && (d).err_streak == 0, \
                 (d).t_last_ok_us,(now),(span),(age),(latch),(since))
#endif
