#pragma once
enum {GPIO_NUM_3=3,GPIO_NUM_5=5,GPIO_NUM_45=45,GPIO_NUM_6=6,GPIO_NUM_7=7,GPIO_NUM_18=18};
static int pin[50],bad_pin=-1;
#ifdef LS_PANEL_TEST
#include <stdint.h>
typedef struct {uint64_t pin_bit_mask;int mode,pull_up_en,pull_down_en,intr_type;} gpio_config_t;
enum {GPIO_MODE_OUTPUT=2,GPIO_MODE_INPUT=1, GPIO_PULLUP_DISABLE=0,GPIO_PULLDOWN_DISABLE=0,GPIO_INTR_DISABLE=0};
static esp_err_t gpio_config(const gpio_config_t *);
static int gpio_set_level(int n,int value);
#else
static int gpio_set_level(int n,int v){if(n==bad_pin)return -1;pin[n]=v;return 0;}
#endif
static int gpio_get_level(int n){return pin[n];}
