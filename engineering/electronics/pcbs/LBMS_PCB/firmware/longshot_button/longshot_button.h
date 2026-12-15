#pragma once
#include "button_app.h"
#include "esp_err.h"
/* Supply a nonblocking, coherent snapshot from the application's acquisition
 * service. Refuse stale or uncalibrated data. The optional sink must also be
 * nonblocking. Both callbacks execute on the ESP timer task. */
typedef void (*ls_snapshot)(struct ls_sample *out);
typedef void (*ls_publish)(const struct ls_output *out, enum pc_stage stage,
                           enum ls_key_state gesture, bool stopping);
/* Call once, from one task, after the Longshot PCB's hw_init(). */
esp_err_t longshot_button_start(ls_snapshot read_inputs,ls_publish publish);
