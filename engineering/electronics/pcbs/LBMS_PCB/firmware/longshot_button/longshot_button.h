#pragma once
#include "button_app.h"
#include "esp_err.h"
/* LS_POWER=0 builds a monitor: display, CAN, log and cell data work, but the
 * gate supply, precharge, latch and charge switch outputs stay low whatever
 * the logic wants. For the first power-up of a board. Set it for the whole
 * build: -DCMAKE_C_FLAGS=-DLS_POWER=0 */
#ifndef LS_POWER
#define LS_POWER 1
#endif
/* Supply a nonblocking, coherent snapshot from the application's acquisition
 * service. Refuse stale or uncalibrated data. The optional sink must also be
 * nonblocking. Both callbacks execute on the ESP timer task. */
typedef void (*ls_snapshot)(struct ls_sample *out);
typedef void (*ls_publish)(const struct ls_output *out, enum pc_stage stage,
                           enum ls_key_state gesture, bool stopping);
/* Call once, from one task, after the Longshot PCB's hw_init(). locked: the
 * controller was locked before the restart or sleep. It stays locked if the
 * main switch is still off. */
esp_err_t longshot_button_start(ls_snapshot read_inputs,ls_publish publish,bool locked);
