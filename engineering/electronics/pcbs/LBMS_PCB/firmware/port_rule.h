/* Longshot Rev 46. Does the source at the auxiliary port fit the pack?
 * Used twice: every 50 ms by the supervisor, and right before the main switch
 * closes for a source with the newest pair of ADC readings. That pair is about
 * 2 ms old, board_inputs.h accepts up to 5 ms.
 *
 * The divider reads P08 against PACK-, the source returns to BATT-. Unless the
 * main switch carries, the drop across it has to be subtracted. From LS_AUX_FULL on
 * the ADC may be at the end of its range. The difference is then a lower bound
 * of the source. It counts like a reading if it is high enough, and says nothing
 * if it is not. */
#ifndef LONGSHOT_PORT_RULE_H
#define LONGSHOT_PORT_RULE_H
#include <stdbool.h>
static const float LS_AUX_V=45.0f,      /* V, a source at all */
                   LS_AUX_BELOW=3.0f,   /* V, at most this far under the pack */
                   LS_AUX_NEAR=4.0f,    /* V across the main switch, output is up */
                   LS_AUX_FULL=58.0f,   /* V, reading may be cut off from here on */
                   LS_PORT_SCALE=211.0f/11.0f;  /* R208 200k, R209 11k */
enum ls_fit { LS_FIT_NO, LS_FIT_UNKNOWN, LS_FIT_YES };
static inline enum ls_fit ls_port_fit(float port_v,float drop_v,float pack_v,bool carries)
{
    float source=port_v-(carries ? 0 : drop_v);
    /* 0.5 V stricter with the main switch off, so that the source still fits
     * after the start. Without a cell sum (NAN) only LS_AUX_V counts, a broken
     * sense wire must not cut a generator. Without a drop (NAN) nothing fits. */
    float limit=pack_v-LS_AUX_BELOW+(carries ? 0 : .5f);
    if(source>LS_AUX_V && !(source<limit)) return LS_FIT_YES;
    return port_v>=LS_AUX_FULL ? LS_FIT_UNKNOWN : LS_FIT_NO;
}
#endif
