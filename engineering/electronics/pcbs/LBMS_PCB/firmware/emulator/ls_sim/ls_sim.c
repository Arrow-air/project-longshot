/* Emulator only. Board model for the real Rev 46 image in QEMU: key presses,
 * latch, precharge into a loaded capacitor, 14 cells, no SD card. Time line:
 *    8 s  key start with a 15 W load, then 40 A flight load until 30 s
 *   14 s  key OFF at 40 A
 *   18 s  generator with 39 A on the auxiliary port until 29 s, pack at 1 A
 *   20 s  cell 5 drops to 3.02 V
 *   24 s  key OFF at 1 A pack current, 40 A load behind it
 *   32 s  key OFF at 0.3 A
 *   40 s  charger plugged until 60 s, 28 A, main switch off and output empty
 *   48 s  key OFF while charging
 *   62 s  source of 48 V until 72 s, pack 53 V
 * LS_SIM_HANG: the supervisor stands still at 19 s, main switch on.
 * LS_SIM_SHORT: the output is shorted all the time.
 * LS_SIM_GATE: the gate driver is dead, the latch goes on and the main switch stays open.
 * LS_SIM_RESTART: key OFF while charging at 48 s, the controller restarts at 56 s with
 * the charger attached. Unplugged from 10 to 14 s after that.
 * Prints every change of the outputs and of the CAN alarm frame. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_timer.h"
#include "esp_attr.h"
#include "esp_system.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
typedef struct { float v_cell[18],v_cell_bal[18],v_gpio[9],v_ref2,v_sum,temp_ic;
	uint32_t cycles,pec_errors,err_streak; int64_t t_last_ok_us; } ltc_data_t;
void ls_sim_ltc(ltc_data_t *d);
/* the latch does not notice a restart of the chip */
static RTC_NOINIT_ATTR uint32_t latch; enum { ON=0x5A17C40E };
#define q (latch==ON)
#ifdef LS_SIM_GATE
#define carries false
#else
#define carries q			/* the main switch follows the latch */
#endif
static volatile int out[49];
static volatile double cap_v; static volatile int64_t last,on18;
static double now(void){ return esp_timer_get_time()/1e6; }
#define LOG(...) do{ printf("[%7.3f] ",now()); printf(__VA_ARGS__); printf("\n"); }while(0)
static double cell(int i){ double t=now(); return i==4 && t>20 ? 3.02 : 3.80+.002*i; }
static double pack(void){ double s=0; for(int i=0;i<14;i++) s+=cell(i); return s; }
static bool press(double t0){ double t=now()-t0; return (t>0 && t<.2) || (t>.7 && t<2.9); }
#ifdef LS_SIM_RESTART
#define AGAIN (esp_reset_reason()==ESP_RST_SW)
#else
#define AGAIN false
#endif
static bool key(void){ return !AGAIN && ( press(8) || press(14) || press(24) || press(32) || press(48)); }
/* seconds since this start, the timer of QEMU runs on through esp_restart() */
static double up(void){ static double t0=-1; if(t0<0) t0=now(); return now()-t0; }
static bool plug(void){ double t=now(); if(AGAIN) return up()<10 || up()>14; return (t>18 && t<29) || (t>40 && t<60) || (t>62 && t<72); }
static double source(void){ return now()>61 && !AGAIN?48:58; }
/* pack current: load minus what comes in over the auxiliary port */
static double amps(void){ bool in=out[46]==2 && plug(); double load=!carries?0:now()<30?40:.3;
	return load-(in ? now()<30?39:28 : 0); }
esp_err_t __real_gpio_set_level(gpio_num_t n,uint32_t v);
esp_err_t __wrap_gpio_set_level(gpio_num_t n,uint32_t v){
	if(n<49 && out[n]!=(int)v+1){
		int was=out[n]; out[n]=(int)v+1;
		const char *s=n==6?"SET":n==7?"PRECHARGE":n==18?"GATE_PWR":n==45?"LATCH_OFF":n==46?"CHG_EN":n==38?"PERIPH_EN":n==15?"CAN_PWR":NULL;
		if(n==18 && v) on18=esp_timer_get_time();
		if(n==6 && v){ LOG("SET at %.2f V across the switch",pack()-cap_v); latch=ON; }
		if(n==45 && v) latch=0;
		if(s && (was || v)) LOG("%s %lu",s,(unsigned long)v);
	}
	return __real_gpio_set_level(n,v);
}
int __wrap_gpio_get_level(gpio_num_t n){ return n==5?!key():n==3?q:0; }
static void model(void){
	static bool fed;
	int64_t t=esp_timer_get_time(); double p=pack();
	while(last<t){ last+=100; double dt=1e-4,i=0; (void)dt; (void)i; (void)p;
#ifdef LS_SIM_SHORT
		cap_v=0; continue;
#endif
		if(carries || (out[46]==2 && plug())) { if(!carries && !fed) LOG("port closed onto the output at %.1f V",cap_v); fed=!carries; cap_v=p; continue; }	/* also through the body diodes */
		fed=false;
		if(out[7]==2 && out[18]==2 && last-on18>60000) i=(p-cap_v)/7.87;
		cap_v+=(i-(cap_v>18?15/cap_v:cap_v>0?cap_v/1000:0))/4.7e-3*dt; if(cap_v<0) cap_v=0; }
}
float __wrap_adc_get_voltage(int ch){
	if(ch==0){ model(); return (float)((pack()-cap_v)/33); }
	if(ch==1) return out[18]==2 || q ? (float)(pack()/33) : 0;
	if(ch==3){ static int was=-1; bool c=plug(); if(was!=c){ was=c; if(now()>1) LOG(c?"charger plugged, %.0f V, output at %.1f V":"charger unplugged",source(),carries?pack():cap_v); }
		/* the divider reads against PACK-, the source returns to BATT-, the ADC ends at 3.1 V */
		double v=out[46]==2?pack():c?source()+(carries?0:pack()-cap_v):0;
		return (float)fmin(3.1,v*11/211); }
	return 0;
}
void ls_sim_ltc(ltc_data_t *d){
	static ltc_data_t scan; int64_t t=esp_timer_get_time();
#ifdef LS_SIM_HANG
	if(q && now()>19 && esp_reset_reason()==ESP_RST_POWERON){ LOG("supervisor stands still"); for(;;) vTaskDelay(100); }
#endif
#ifdef LS_SIM_RESTART
	if(!AGAIN && now()>56){ LOG("controller restarts, main %d",(int)q); esp_restart(); }
#endif
	if(t-scan.t_last_ok_us>=100000){		/* one scan per 100 ms */
		scan=(ltc_data_t){.v_ref2=3,.cycles=scan.cycles+1,.t_last_ok_us=t};
		for(int i=0;i<14;i++) scan.v_cell[i]=(float)cell(i);
		for(int i=0;i<9;i++) scan.v_gpio[i]=1.5f;		/* 25 deg C on 10k */
		scan.v_gpio[3]=scan.v_gpio[4]=30.0f/43.0f;
		scan.v_gpio[2]=carries?2.3f:0;			/* gate of the main switch, 5:1 */
		scan.v_gpio[8]=1.64f; scan.v_gpio[7]=(float)(1.64+amps()*.0025);
	}
	*d=scan; }
esp_err_t __wrap_spi_device_transmit(spi_device_handle_t h,spi_transaction_t *t){ (void)h;
	if(t->length>1000) LOG("display image, %u bytes",(unsigned)t->length/8);
	return ESP_OK; }
esp_err_t __wrap_spi_device_polling_transmit(spi_device_handle_t h,spi_transaction_t *t){ (void)h;
	static uint8_t b=0; static int n=0; if(t->tx_data[0]!=b && n++<12) LOG("LED byte 0x%02X",t->tx_data[0]); b=t->tx_data[0]; return ESP_OK; }
esp_err_t __wrap_spi_device_acquire_bus(spi_device_handle_t h,TickType_t w){ (void)h;(void)w; return ESP_OK; }
void __wrap_spi_device_release_bus(spi_device_handle_t h){ (void)h; }
esp_err_t __wrap_esp_vfs_fat_sdspi_mount(const char *p,const sdmmc_host_t *h,const sdspi_device_config_t *s,const esp_vfs_fat_mount_config_t *c,sdmmc_card_t **o){
	(void)p;(void)h;(void)s;(void)c;(void)o; LOG("no card"); return ESP_FAIL; }
void __wrap_comm_can_transmit_sid(uint32_t id,const uint8_t *d,uint8_t n){
	static uint8_t old[8]; static unsigned k;
	if(!k++ || d[0]!=old[0] || d[1]!=old[1] || d[2]!=old[2] || (d[7]&0xC0)!=(old[7]&0xC0))
		LOG("CAN 0x%03lX: level %d bits 0x%04x vmin %d mV temp %d main %d aux %d",(unsigned long)id,d[0],d[1]|d[2]<<8,d[3]|d[4]<<8,d[5]-40,d[7]>>7,d[7]>>6&1);
	memcpy(old,d,n);
	if(k==400){ TaskStatus_t s[40]; uint32_t r; UBaseType_t c=uxTaskGetSystemState(s,40,&r);
		for(UBaseType_t i=0;i<c;i++) if(!strncmp(s[i].pcTaskName,"ls_",3)||!strcmp(s[i].pcTaskName,"esp_timer")) LOG("stack left %-10s %u",s[i].pcTaskName,(unsigned)s[i].usStackHighWaterMark);
		LOG("END"); }
}
