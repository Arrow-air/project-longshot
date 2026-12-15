#pragma once
static int64_t tick_us;
static int64_t esp_timer_get_time(void){return tick_us;}
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
typedef struct {void (*callback)(void *); void *arg; const char *name;
    bool skip_unhandled_events;} esp_timer_create_args_t;
typedef esp_timer_create_args_t *esp_timer_handle_t;
static esp_timer_create_args_t sim_timer;
static inline esp_err_t esp_timer_create(const esp_timer_create_args_t *a,esp_timer_handle_t *t){
    sim_timer=*a; *t=&sim_timer; return ESP_OK;
}
static inline esp_err_t esp_timer_start_periodic(esp_timer_handle_t t,uint64_t us){
    return t && us==2000?ESP_OK:ESP_FAIL;
}
static inline esp_err_t esp_timer_delete(esp_timer_handle_t t){return t?ESP_OK:ESP_FAIL;}
