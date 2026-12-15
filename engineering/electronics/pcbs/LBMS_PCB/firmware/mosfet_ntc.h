#ifndef LONGSHOT_MOSFET_NTC_H
#define LONGSHOT_MOSFET_NTC_H
#include <math.h>
#include <stdbool.h>

/* Rev 36, passive telemetry. Inputs in volts from one validated AUX scan.
 * The application owns the reference settling, freshness and PEC checks.
 * These plausibility bands are bench diagnostics, not switching thresholds. */
enum ls_ntc_status { LS_NTC_INVALID, LS_NTC_LOW_RAIL, LS_NTC_HIGH_RAIL,
                     LS_NTC_OUT_OF_RANGE, LS_NTC_OK };
struct ls_ntc { enum ls_ntc_status status; float ohms, board_c; };
struct ls_fet_pair { struct ls_ntc main, charge; };

static inline struct ls_ntc ls_fet_ntc(float v, float ref, bool scan_valid)
{
    struct ls_ntc s = { LS_NTC_INVALID, NAN, NAN };
    if (!scan_valid || !isfinite(v) || !isfinite(ref) ||
        ref < 2.95f || ref > 3.05f || v < 0.0f || v > ref+0.02f)
        return s;
    if (v <= 0.005f) { s.status = LS_NTC_LOW_RAIL; return s; }
    if (v >= ref-0.005f) { s.status = LS_NTC_HIGH_RAIL; return s; }
    s.ohms = 33000.0f * v / (ref-v);
    /* NCU15XH103F6SRC, nominal B25/85. The R/T curve is nonlinear.
     * Calibrate on assembled hardware before using any temperature limit. */
    float c = 1.0f/(1.0f/298.15f + logf(s.ohms/10000.0f)/3434.0f) - 273.15f;
    if (!isfinite(c) || c < -40.0f || c > 125.0f) {
        s.status = LS_NTC_OUT_OF_RANGE;
        return s;
    }
    s.status = LS_NTC_OK;
    s.board_c = c;
    return s;
}

static inline struct ls_fet_pair ls_fet_read(const float gpio[9], float ref,
                                            bool scan_valid)
{
    struct ls_fet_pair p;
    bool ok = scan_valid && gpio;
    p.main = ls_fet_ntc(ok ? gpio[3] : NAN, ref, ok);
    p.charge = ls_fet_ntc(ok ? gpio[4] : NAN, ref, ok);
    return p;
}
#endif
