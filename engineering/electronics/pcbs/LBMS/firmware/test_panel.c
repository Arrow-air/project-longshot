#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "esp_err.h"
#define LS_PANEL_TEST
#include "longshot_button/longshot_panel.c"
static int configured[50],latches,clocks,shifted,visible=0xa5;
static unsigned time_us,up_us;
static void esp_rom_delay_us(uint32_t t) {time_us+=t;}
static esp_err_t gpio_config(const gpio_config_t *c) {
    assert(!c->intr_type && !c->pull_up_en && !c->pull_down_en);
    for(int n=0;n<50;n++) if(c->pin_bit_mask==(UINT64_C(1)<<n)){
        configured[n]=c->mode;return ESP_OK;
    }
    return ESP_FAIL;
}
static int gpio_set_level(int n,int value) {
    if(n==bad_pin) return ESP_FAIL;
    assert(n==SCK || n==MOSI || n==STROBE || n==EPD_CS ||
           n==RESET_N || n==DC || n==SD_CS || n==ENABLE_P);
    if(n==ENABLE_P){
        assert(!pin[SCK] && !pin[MOSI] && !pin[STROBE] && !pin[EPD_CS]);
        assert(!pin[DC] && !pin[RESET_N] && !pin[SD_CS]);
        assert(configured[BUSY]==GPIO_MODE_INPUT && configured[MISO]==GPIO_MODE_INPUT);
        if(value)up_us=time_us;
    } else if(value) {
        assert(pin[ENABLE_P] && time_us-up_us>=5000 && configured[n]==GPIO_MODE_OUTPUT);
    }
    if(n==SCK && !pin[n] && value) {
        assert(pin[EPD_CS] && pin[SD_CS] && !pin[STROBE]);
        shifted=((shifted<<1)|pin[MOSI])&255;
        clocks++;
    }
    if(n==STROBE && !pin[n] && value){
        assert(!pin[SCK] && clocks==8);
        visible=shifted;clocks=0;latches++;
    }
    pin[n]=value;return ESP_OK;
}
int main(void){
    struct ls_panel_idle all={true,true,true,true};
    assert(longshot_panel_wake()!=ESP_OK && longshot_panel_sleep(all)!=ESP_OK);
    assert(longshot_panel_init()==ESP_OK && !pin[38]);
    assert(longshot_panel_leds(1)!=ESP_OK);
    assert(longshot_panel_wake()==ESP_OK && visible==0 && latches==1 && pin[38]);
    assert(longshot_panel_init()!=ESP_OK && longshot_panel_wake()!=ESP_OK);
    for(unsigned mask=0;mask<16;mask++){
        shifted=0xa5; /* prior unrelated bus traffic */
        assert(longshot_panel_leds(mask)==ESP_OK);
        assert(visible==((mask&1?128:0)|(mask&2?64:0)|(mask&4?32:0)|(mask&8?16:0)));
    }
    assert(longshot_panel_leds(16)!=ESP_OK);
    struct ls_panel_idle refuse[]={{0,1,1,1},{1,0,1,1},{1,1,0,1},{1,1,1,0}};
    for(int i=0;i<4;i++) assert(longshot_panel_sleep(refuse[i])!=ESP_OK && pin[38]);
    pin[BUSY]=1;
    assert(longshot_panel_sleep(all)!=ESP_OK && pin[38] && latches==17);
    pin[BUSY]=0;
    assert(longshot_panel_sleep(all)==ESP_OK && !pin[38] && !visible && latches==18);
    assert(longshot_panel_wake()==ESP_OK && latches==19);
    bad_pin=DC;
    assert(longshot_panel_sleep(all)!=ESP_OK && pin[38] && longshot_panel_state()==LS_PANEL_FAULT);
    bad_pin=-1;
    assert(longshot_panel_recover(refuse[1])!=ESP_OK && pin[38]);
    assert(longshot_panel_recover(all)==ESP_OK && !pin[38]);
    bad_pin=MOSI;
    assert(longshot_panel_wake()!=ESP_OK && longshot_panel_state()==LS_PANEL_FAULT);
    bad_pin=-1;
    assert(longshot_panel_recover(all)==ESP_OK);
    assert(longshot_panel_wake()==ESP_OK && longshot_panel_sleep(all)==ESP_OK);
    puts("PASS FP154-D4 rail order, startup clear, 16 LED masks, both selects inactive, BUSY and four owner interlocks, sleep, wake, two GPIO fault paths");
}
