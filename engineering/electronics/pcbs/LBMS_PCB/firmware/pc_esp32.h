/* ESP-IDF binding for the Rev 22 board variant. Call only from one supervisor
   after hw_init() has set 6/7/18 low and 3 as input. GPIO45 stays untouched.
   Calibrated ADC pin voltages and a separate valid 14-cell sum are required.
   No task, ADC ownership or boot-time arm command is installed here. */
#pragma once
#include "precharge.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_err.h"
static inline esp_err_t longshot_precharge_tick(struct pc *s, int adc1_mv,
        int adc2_mv, uint32_t sum_mv, bool sample_ok, bool permit, bool start) {
    bool valid=sample_ok && adc1_mv>=0 && adc1_mv<=1950 && adc2_mv>=0 && adc2_mv<=1950;
    struct pc_input i={
        .ms=(uint32_t)(esp_timer_get_time()/1000), .pack_mv=sum_mv,
        .gate_mv=valid?33u*(uint32_t)adc2_mv:0, .drop_mv=valid?33u*(uint32_t)adc1_mv:0,
        .valid=valid, .permit=permit, .request=start, .latched=gpio_get_level(GPIO_NUM_3)!=0
    };
    struct pc_output o=pc_step(s,i);
    if (!o.set6 && gpio_set_level(GPIO_NUM_6,0)!=ESP_OK) goto fail;
    if (o.gate18 && gpio_set_level(GPIO_NUM_18,1)!=ESP_OK) goto fail;
    if (gpio_set_level(GPIO_NUM_7,o.pre7)!=ESP_OK) goto fail;
    if (o.set6 && gpio_set_level(GPIO_NUM_6,1)!=ESP_OK) goto fail;
    if (!o.gate18 && gpio_set_level(GPIO_NUM_18,0)!=ESP_OK) goto fail;
    return ESP_OK;
fail:
    s->stage=LOCKED;
    gpio_set_level(GPIO_NUM_6,0);
    gpio_set_level(GPIO_NUM_7,0);
    gpio_set_level(GPIO_NUM_18,0);
    return ESP_FAIL;
}
