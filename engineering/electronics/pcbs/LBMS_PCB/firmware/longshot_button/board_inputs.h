#pragma once
#include "button_app.h"
#include <math.h>
#include <stddef.h>
/* Bridge from one atomic copy of the Longshot LTC6813 data and a calibrated
 * ADC pair. Capture the LTC copy in the acquisition task, never block the
 * timer task waiting for SPI or an acquisition mutex. Ages include conversion
 * duration. Use the same monotonic clock as esp_timer_get_time(). */
struct ls_adc_frame {
    int drop_mv,gate_mv,port_mv;
    int64_t first_us;
    bool calibrated,permit;
};
static inline struct ls_sample ls_board_inputs(
    int64_t now, struct ls_adc_frame adc, const float cell[14],
    const float gpio[9],float ref,uint32_t cycles,uint32_t errors,
    int64_t completed_us,int64_t acquisition_bound_us,int64_t max_age_us)
{
    struct ls_sample r={0};
    if(!cell || !gpio || !cycles || errors || completed_us<=0 ||
       completed_us>now || acquisition_bound_us<=0 ||
       acquisition_bound_us>completed_us || max_age_us<acquisition_bound_us ||
       now-completed_us>max_age_us-acquisition_bound_us) return r;
    for(unsigned i=0;i<9;i++) r.gpio[i]=gpio[i];
    r.vref2=ref;
    r.amps=NAN;                         /* filled in by the caller */
    r.scan=(uint32_t)completed_us;
    r.aux_valid=true;
    if(!adc.calibrated || adc.first_us<=0 || adc.first_us>now ||
       now-adc.first_us>5000) return r;
    float sum=0;
    for(unsigned i=0;i<14;i++){
        /* Numerically plausible sample data only. Chemistry, individual
         * limits, acquisition status and admission policy belong to permit. */
        if(!isfinite(cell[i]) || cell[i]<=0 || cell[i]>5) return r;
        sum+=cell[i];
    }
    r.sum_mv=(uint32_t)lroundf(1000*sum);
    r.drop_pin_mv=adc.drop_mv;
    r.gate_pin_mv=adc.gate_mv;
    r.port_pin_mv=adc.port_mv;
    r.valid=true;
    r.permit=adc.permit;
    return r;
}
/* data must be a local ltc_data_t variable, never a call or shared pointer. */
#define LS_BOARD_INPUTS(now,adc,data,bound,age) \
    ls_board_inputs((now),(adc),(data).v_cell,(data).v_gpio,(data).v_ref2, \
        (data).cycles,(data).err_streak,(data).t_last_ok_us,(bound),(age))

