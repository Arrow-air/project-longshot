#include "longshot_panel.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include <stddef.h>

enum { SCK=9, MOSI=10, EPD_CS=11, DC=12, RESET_N=13, BUSY=14,
       STROBE=21, ENABLE_P=38, MISO=47, SD_CS=48 };
static ls_panel_state state;
ls_panel_state longshot_panel_state(void) { return state; }
static esp_err_t set(int n,int value) { return gpio_set_level(n,value); }
static esp_err_t mode(int n,bool drive) {
    gpio_config_t c={
        .pin_bit_mask=UINT64_C(1)<<n,
        .mode=drive?GPIO_MODE_OUTPUT:GPIO_MODE_INPUT,
        .pull_up_en=GPIO_PULLUP_DISABLE,.pull_down_en=GPIO_PULLDOWN_DISABLE,
        .intr_type=GPIO_INTR_DISABLE
    };
    return gpio_config(&c);
}
static esp_err_t low(int n) {
    /* Preload the output latch before enabling the pin. */
    if(set(n,0)!=ESP_OK || mode(n,true)!=ESP_OK) return ESP_FAIL;
    return set(n,0);
}
static esp_err_t fail(void) {
    state=LS_PANEL_FAULT;
    (void)set(STROBE,0);
    (void)set(SCK,0);
    (void)set(MOSI,0);
    return ESP_FAIL;
}
static esp_err_t park(void) {
    /* No select is asserted until clock, data and reset are quiet.
       Attempt every signal on error. Keep the rail up if parking failed. */
    const int lines[]={STROBE,SCK,MOSI,DC,RESET_N,EPD_CS,SD_CS};
    bool ok=true;
    for(size_t i=0;i<sizeof(lines)/sizeof(lines[0]);i++)
        if(low(lines[i])!=ESP_OK) ok=false;
    if(mode(BUSY,false)!=ESP_OK) ok=false;
    if(mode(MISO,false)!=ESP_OK) ok=false;
    if(!ok || low(ENABLE_P)!=ESP_OK) return fail();
    state=LS_PANEL_PARKED;
    return ESP_OK;
}
esp_err_t longshot_panel_init(void) {
    if(state!=LS_PANEL_COLD) return ESP_FAIL;
    return park();
}
static esp_err_t write_register(uint8_t byte) {
    if(set(EPD_CS,1)!=ESP_OK || set(SD_CS,1)!=ESP_OK ||
       set(STROBE,0)!=ESP_OK || set(SCK,0)!=ESP_OK) return fail();
    for(unsigned b=0x80;b;b>>=1) {
        if(set(MOSI,(byte & b)!=0)!=ESP_OK) return fail();
        esp_rom_delay_us(1);
        if(set(SCK,1)!=ESP_OK) return fail();
        esp_rom_delay_us(1);
        if(set(SCK,0)!=ESP_OK) return fail();
    }
    esp_rom_delay_us(1);
    if(set(MOSI,0)!=ESP_OK || set(STROBE,1)!=ESP_OK) return fail();
    esp_rom_delay_us(1);
    return set(STROBE,0)==ESP_OK ? ESP_OK : fail();
}
esp_err_t longshot_panel_wake(void) {
    if(state!=LS_PANEL_PARKED) return ESP_FAIL;
    if(set(ENABLE_P,1)!=ESP_OK) return fail();
    /* Initial bench delay. Verify against measured rail rise at J801. */
    esp_rom_delay_us(5000);
    if(write_register(0)!=ESP_OK) return ESP_FAIL;
    state=LS_PANEL_READY;
    return ESP_OK;
}
esp_err_t longshot_panel_leds(uint8_t mask) {
    if(state!=LS_PANEL_READY || mask>15) return ESP_FAIL;
    uint8_t bits=0;
    for(unsigned i=0;i<4;i++) if(mask & (1u<<i)) bits|=(uint8_t)(0x80u>>i);
    return write_register(bits);
}
static bool idle_bus(struct ls_panel_idle idle) {
    return idle.spi_released && idle.sd_stopped && idle.can_stopped &&
           idle.epd_done && gpio_get_level(BUSY)==0;
}
esp_err_t longshot_panel_sleep(struct ls_panel_idle idle) {
    if(state!=LS_PANEL_READY || !idle_bus(idle)) return ESP_FAIL;
    if(write_register(0)!=ESP_OK || !idle_bus(idle)) return ESP_FAIL;
    return park();
}
esp_err_t longshot_panel_recover(struct ls_panel_idle idle) {
    if(state!=LS_PANEL_FAULT || !idle.spi_released || !idle.sd_stopped ||
       !idle.can_stopped || !idle.epd_done) return ESP_FAIL;
    if(mode(BUSY,false)!=ESP_OK || gpio_get_level(BUSY)!=0) return ESP_FAIL;
    return park();
}
