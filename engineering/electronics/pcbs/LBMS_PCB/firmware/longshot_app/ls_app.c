/* Longshot Rev 46 board application for the VESC Express target
 * "Longshot BMS PCB". Included by hw_longshot_bms.c, after the LTC6813 driver.
 *
 *   ls_fast   2 ms   calibrated GPIO1 and GPIO2 readings
 *   ls_button 2 ms   esp_timer: SW701 gesture, precharge, latch, OFF
 *   ls_super  50 ms  alarm, CAN alarm frame, auxiliary charge switch, log rows
 *   ls_panel  50 ms  display and LEDs
 *   ls_card          microSD file
 *
 * The LispBM script keeps cell statistics, state of charge, balancing and the
 * charge decision. If it stops, alarm, button and log keep running and the
 * auxiliary charge switch opens after 3 s.
 *
 * ls_fast, ls_button and ls_super feed the task watchdog. If one of them stands
 * still for 5 s the chip restarts. The main switch is a latch in hardware and
 * keeps its state, the button service takes it over again after the start.
 *
 * Compiled and linked with ESP-IDF v5.5.4. Not run on hardware yet. */
#include "longshot_button.h"
#include "longshot_panel.h"
#include "board_inputs.h"
#include "panel_view.h"
#include "sd_log.h"

#include "adc.h"
#include "comm_can.h"
#include "driver/sdspi_host.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/stream_buffer.h"
#include "freertos/task.h"
#include <dirent.h>
#include <stdlib.h>
#include <unistd.h>

#ifdef LS_SIM				// emulator build, see firmware/emulator
#include "ls_sim.h"
#endif

// The watchdog only helps if a panic restarts the chip.
#if !CONFIG_ESP_SYSTEM_PANIC_PRINT_REBOOT && !CONFIG_ESP_SYSTEM_PANIC_SILENT_REBOOT
#error "set ESP_SYSTEM_PANIC_PRINT_REBOOT in the sdkconfig"
#endif

#define LS_SPI				SPI2_HOST
#define LS_SCAN_BOUND_US	150000		// longest LTC6813 scan incl. scheduling
#define LS_SCAN_AGE_US		1000000
#define LS_ADC_AGE_US		10000		// supervisor: newest reading of the main switch, taken every 2 ms
#define LS_CARD				"/sdcard"
#define LS_SUPER_MS			50
#define LS_STALL_MS			5000

static portMUX_TYPE ls_mux=portMUX_INITIALIZER_UNLOCKED;
static struct {
	struct ls_adc_frame adc;
	ltc_data_t ltc;
	bool have_ltc, permit, docked, proof, auto_start, rest;
	// button service -> others
	enum pc_stage stage;
	bool stopping, ran, tapped, key_off, pause_aux, refused;
	// LispBM script -> others
	float soc;
	bool allow;
	bool balancing;
	int64_t allow_us;
	// supervisor -> others
	struct ls_view view;
	bool aux_on;
	int64_t start_us, used_us;	// used: last key, CAN frame or current
} ls;
static struct ls_alarm ls_alarms;
static struct ls_aux ls_charge;
static struct ls_rest ls_idle_time;
static StreamBufferHandle_t ls_rows;
static volatile bool ls_quit, ls_panel_done, ls_card_done;
static spi_device_handle_t ls_epd, ls_led;
static uint8_t ls_image[EPD_BYTES];

static esp_task_wdt_user_handle_t ls_button_wdt;
static int ls_boot;				// esp_reset_reason() of this start
static volatile unsigned ls_watching;		// services the watchdog has: ls_fast 1, ls_super 2, ls_button 4
// The lock survives a restart and deep sleep. Two words, so that random contents
// after a power-up do not look like a lock.
static RTC_NOINIT_ATTR uint32_t ls_lock[2];
#define LS_LOCK_WORD		0x4C4F434Bu
_Static_assert((int)((HW_VCHG_R_TOP+HW_VCHG_R_BOT)/HW_VCHG_R_BOT*1000)==211000/11,"port_rule.h");

static uint32_t ls_ms(void) { return (uint32_t)(esp_timer_get_time()/1000); }

// Restart if a service stands still. The idle tasks are not watched: the script
// may load a core for longer.
static void ls_watchdog(void) {
	const esp_task_wdt_config_t c={.timeout_ms=LS_STALL_MS,.idle_core_mask=0,.trigger_panic=true};
	esp_err_t e=esp_task_wdt_reconfigure(&c);
	if(e==ESP_ERR_INVALID_STATE) e=esp_task_wdt_init(&c);
	if(e==ESP_OK) e=esp_task_wdt_add_user("ls_button",&ls_button_wdt);
	if(e!=ESP_OK) ESP_LOGE("longshot","watchdog does not watch ls_button, error %d",(int)e);
	else { ls_watching|=4; ESP_LOGI("longshot","watchdog watches ls_button, %d ms",LS_STALL_MS); }
}

// A task that is not registered would stand still unnoticed. Called from the
// start-up task, the small stack of ls_fast does not carry a log line.
// The log console is off in the delivered image: the result goes to the card and,
// in the monitor image, to the display.
static void ls_watched(const char *name,TaskHandle_t task,unsigned bit) {
	if(task && esp_task_wdt_status(task)==ESP_OK) {
		ls_watching|=bit; ESP_LOGI("longshot","watchdog watches %s",name);
	} else ESP_LOGE("longshot","watchdog does not watch %s",name);
}

// ---- 2 ms sampling and button service ------------------------------------

static void ls_fast_task(void *arg) {
	(void)arg;
	esp_task_wdt_add(NULL);
	TickType_t t=xTaskGetTickCount();
	for(;;) {
		esp_task_wdt_reset();
		int64_t first=esp_timer_get_time();
		float drop=adc_get_voltage(HW_ADC_CH0), gate=adc_get_voltage(HW_ADC_CH1);
		float port=adc_get_voltage(HW_VCHG_ADC_CH);
		portENTER_CRITICAL(&ls_mux);
		ls.adc.first_us=first;
		ls.adc.calibrated=drop>=0 && gate>=0 && port>=0;
		ls.adc.drop_mv=(int)lroundf(drop*1000);
		ls.adc.gate_mv=(int)lroundf(gate*1000);
		ls.adc.port_mv=(int)lroundf(port*1000);
		portEXIT_CRITICAL(&ls_mux);
		vTaskDelayUntil(&t,pdMS_TO_TICKS(2));
	}
}

static void ls_read(struct ls_sample *out) {
	static ltc_data_t d;		// esp_timer task only
	struct ls_adc_frame a; bool have, docked, proof, on, closed, rest;
	portENTER_CRITICAL(&ls_mux);
	a=ls.adc; d=ls.ltc; have=ls.have_ltc; docked=ls.docked; proof=ls.proof && ls.allow; rest=ls.rest; on=ls.auto_start; closed=ls.aux_on; a.permit=ls.permit;
	portEXIT_CRITICAL(&ls_mux);
	if(!have) return;
	*out=LS_BOARD_INPUTS(esp_timer_get_time(),a,d,LS_SCAN_BOUND_US,LS_SCAN_AGE_US);
	out->docked=docked;
	out->proof=proof;
	out->rest=rest;
	out->auto_start=on;
	out->aux_open=!closed;
	// A broken reference divider would shift the reading by several ampere and
	// block the key. The key decides alone then.
	if(out->aux_valid && curr_zero_ok(&d)) out->amps=get_current(&d);
	if(!LS_POWER) out->permit=out->auto_start=out->rest=false;
}

static void ls_event(const struct ls_output *o,enum pc_stage stage,
		enum ls_key_state gesture,bool stopping) {
	if(ls_button_wdt) esp_task_wdt_reset_user(ls_button_wdt);	// once per tick
	portENTER_CRITICAL(&ls_mux);
	ls.stage=stage;
	ls.stopping=stopping;
	bool locked=stage==LOCKED && !stopping;
	ls_lock[0]=locked ? LS_LOCK_WORD : 0; ls_lock[1]=~ls_lock[0];
	if(stage==RUN) ls.ran=true;
	if(stage==IDLE || o->action==LS_OFF) ls.ran=false;
	if(o->action==LS_OFF || o->action==LS_UNLOCKED) ls.key_off=true;
	ls.pause_aux=o->pause_aux;
	if(o->action==LS_OFF_REFUSED) ls.refused=true;
	if(o->action==LS_STATUS || o->action==LS_INHIBITED || o->action==LS_OFF_REFUSED ||
			o->action==LS_UNLOCKED) ls.tapped=true;
	if(gesture!=LS_READY && gesture!=LS_RELEASE) ls.used_us=esp_timer_get_time();
	portEXIT_CRITICAL(&ls_mux);
}

static bool ls_can_heard(uint32_t id,uint8_t *data,uint8_t len) {
	(void)id; (void)data; (void)len;
	portENTER_CRITICAL(&ls_mux);
	ls.used_us=esp_timer_get_time();
	portEXIT_CRITICAL(&ls_mux);
	return false;				// normal VESC decoding continues
}

// ---- supervisor -----------------------------------------------------------

static void ls_measure(struct ls_meas *m,const ltc_data_t *d) {
	bool ok=ltc_data_fresh(DATA_MAX_AGE_MS);
	*m=(struct ls_meas){.ms=ls_ms(),.fresh=ok};
	for(int i=0;i<LS_CELLS;i++) m->cell[i]=d->v_cell[i];
	m->amps=get_current(d);
	m->rough=!curr_zero_ok(d);			// get_current() falls back to the nominal reference
	for(int i=0;i<LS_TEMPS;i++) {
		float t=ntc_temp(d->v_gpio[m_ntc_gpios[i]-1],d->v_ref2);
		m->temp[i]=ok && t>-45 && t<140 ? t : NAN;
	}
	m->fet=ls_fet_read(d->v_gpio,d->v_ref2,ok);
	m->main_on=gpio_get_level(PIN_SW_STATE)!=0;
	m->gate_low=ok && d->v_gpio[2]*LS_GATE_SCALE<LS_GATE_ON;	// GATE_FB
}

static void ls_super_task(void *arg) {
	(void)arg;
	static ltc_data_t d;
	static char row[LS_LOG_LINE];
	uint32_t can_ms=ls_ms(), row_ms=can_ms; unsigned count=0;
	esp_task_wdt_add(NULL);
	TickType_t t=xTaskGetTickCount();
	while(!ls_quit) {
		esp_task_wdt_reset();
		struct ls_meas m; float soc; bool allow, key_off, pause, refused; int64_t allow_us; unsigned stage;
		ltc_get_data(&d);
		ls_measure(&m,&d);
		portENTER_CRITICAL(&ls_mux);
		ls.ltc=d; ls.have_ltc=true;
		ls.permit=ls_start_permit(&m);
		m.tripped=ls.stage==LOCKED && ls.ran && !ls.stopping;
		key_off=ls.key_off; ls.key_off=false; pause=ls.pause_aux;
		refused=ls.refused; ls.refused=false;
		soc=ls.soc; allow=ls.allow; allow_us=ls.allow_us; stage=ls.stage;
		unsigned drop=(unsigned)ls.adc.drop_mv*33u, gate=(unsigned)ls.adc.gate_mv*33u;
		bool closed=ls.aux_on;
		bool known=ls.adc.calibrated && esp_timer_get_time()-ls.adc.first_us<=LS_ADC_AGE_US;
		portEXIT_CRITICAL(&ls_mux);
		m.drop=known ? drop/1000.0f : NAN;

		if(refused) ESP_LOGW("longshot","OFF refused, pack current %.1f A",(double)m.amps);
		enum ls_level level=ls_alarm_step(&ls_alarms,&ls_default_limits,&m);
		if(refused) ls_idle_time.on=false;
		uint32_t idle=ls_rest_step(&ls_idle_time,&m,closed);
		bool soon=idle>=LS_REST_MS-LS_REST_NOTICE_MS;
		ls_hold(&ls_alarms,LS_A_OFF_SOON,soon,!soon,m.ms,0);
		int64_t age=(esp_timer_get_time()-allow_us)/1000;
		bool on=ls_aux_step(&ls_charge,(struct ls_aux_in){.ms=m.ms,.port_v=get_vchg(),.drop_v=m.drop,
			.allow=allow,.allow_age=age<UINT32_MAX?(uint32_t)age:UINT32_MAX,
			.key_off=key_off,.pause=pause,.locked=stage==LOCKED,.m=&m}) && LS_POWER;
		gpio_set_level(PIN_CHG_EN,on);

		float sum=0; for(int i=0;i<LS_CELLS;i++) sum+=m.cell[i];
		struct ls_view v={.soc=soc,.volts=m.fresh?sum:0,.amps=m.fresh?m.amps:0,
			.vmin=m.fresh?ls_alarms.vmin:0,.vmax=ls_alarms.vmax,
			.tmax=m.fresh?ls_alarms.tmax:NAN,.main_on=m.main_on,
			.charging=m.fresh && m.amps<-1,.starting=stage>=POWER && stage<=CONFIRM,
			.locked=stage==LOCKED && !m.main_on,.level=level,.alarms=ls_alarms.active};
		portENTER_CRITICAL(&ls_mux);
		ls.view=v; ls.aux_on=on;
		ls.docked=ls_charge.waiting; ls.proof=ls_charge.proof; ls.rest=idle>=LS_REST_MS;
		ls.auto_start=ls_aux_docked(&ls_charge,&m,LS_SUPER_MS);
		if(m.main_on || fabsf(m.amps)>1 || on) ls.used_us=esp_timer_get_time();
		portEXIT_CRITICAL(&ls_mux);

		if(m.ms-can_ms>=LS_CAN_ALARM_MS) {
			uint8_t f[8]; can_ms=m.ms;
			ls_alarm_frame(f,&ls_alarms,soc,m.main_on,on,count++);
			comm_can_transmit_sid(LS_CAN_ALARM_ID,f,8);
		}
		struct ls_log_row r={&m,&ls_alarms,soc,on,drop,gate,stage,ls_boot,ls_watching};
		if(m.ms-row_ms>=ls_log_period(&r)) {
			row_ms=m.ms;
			size_t n=ls_log_format(row,sizeof(row),&r);
			// Whole rows only. Without a card the buffer fills and rows drop.
			if(n && xStreamBufferSpacesAvailable(ls_rows)>=n) xStreamBufferSend(ls_rows,row,n,0);
		}
		vTaskDelayUntil(&t,pdMS_TO_TICKS(LS_SUPER_MS));
	}
	gpio_set_level(PIN_CHG_EN,0);
	esp_task_wdt_delete(NULL);
	vTaskDelete(NULL);
}

// ---- display and LEDs -----------------------------------------------------

static bool ls_epd_send(void *a,uint8_t cmd,const uint8_t *data,size_t n) {
	(void)a;
	spi_transaction_t t={.length=8,.tx_buffer=&cmd};
	uint8_t copy[8];
	gpio_set_level(PIN_EPD_DC,0);
	if(spi_device_transmit(ls_epd,&t)!=ESP_OK) return false;
	if(!n) return true;
	if(n<=sizeof(copy)) { memcpy(copy,data,n); data=copy; }	// constants live in flash
	gpio_set_level(PIN_EPD_DC,1);
	t=(spi_transaction_t){.length=8*n,.tx_buffer=data};
	return spi_device_transmit(ls_epd,&t)==ESP_OK;
}
static void ls_epd_reset(void *a,bool low) { (void)a; gpio_set_level(PIN_EPD_RST,low?0:1); }
static void ls_epd_sleep(void *a,uint32_t ms) { (void)a; vTaskDelay(pdMS_TO_TICKS(ms)+1); }
static bool ls_epd_idle(void *a,uint32_t limit) {
	(void)a;
	for(uint32_t t=ls_ms();gpio_get_level(PIN_EPD_BUSY);vTaskDelay(pdMS_TO_TICKS(5)))
		if(ls_ms()-t>limit) return false;
	return true;
}

static void ls_leds(uint8_t mask) {
	// Every transfer on this bus also runs through U801. Only the byte sent
	// here is latched, so keep the bus until the strobe is over.
	uint8_t bits=0;
	for(int i=0;i<4;i++) if(mask>>i&1) bits|=(uint8_t)(0x80>>i);
	spi_transaction_t t={.length=8,.flags=SPI_TRANS_USE_TXDATA,.tx_data={bits}};
	if(spi_device_acquire_bus(ls_led,portMAX_DELAY)!=ESP_OK) return;
	if(spi_device_polling_transmit(ls_led,&t)==ESP_OK) {
		gpio_set_level(PIN_LED_LATCH,1); esp_rom_delay_us(1); gpio_set_level(PIN_LED_LATCH,0);
	}
	spi_device_release_bus(ls_led);
}

static void ls_panel_task(void *arg) {
	(void)arg;
	static const struct epd_io io={NULL,ls_epd_send,ls_epd_reset,ls_epd_idle,ls_epd_sleep};
	struct ls_view shown={.soc=-2}; uint32_t drawn=ls_ms()-10000, tap=0;
	bool first=true, lit=false; uint8_t leds=0; int bad=0;
	vTaskDelay(pdMS_TO_TICKS(3000));		// first cell scan and script start
	while(!ls_quit) {
		struct ls_view v; bool tapped;
		portENTER_CRITICAL(&ls_mux);
		v=ls.view; tapped=ls.tapped; ls.tapped=false;
		portEXIT_CRITICAL(&ls_mux);
		uint32_t now=ls_ms();
		if(tapped) { tap=now; lit=true; }
		if(lit && now-tap>=5000) lit=false;
		uint8_t want=lit ? ls_led_bar(v.soc) : 0;
		if(v.level==LS_LAND) want=now/250&1 ? 0x0F : 0;
		else if(lit && v.soc>=0 && v.soc<.1f && (now/250&1)) want=0;
		if(want!=leds) { ls_leds(want); leds=want; }
		if(bad<3 && (first || ls_view_due(&shown,&v,now-drawn,false))) {
			ls_draw(ls_image,&v);
			if(!LS_POWER) ls_draw_monitor(ls_image,ls_watching);	// this text is in the monitor image only
			if(epd_show(&io,ls_image)) { bad=0; ESP_LOGI("longshot","display updated, alarm level %d bits 0x%04x",v.level,v.alarms); }
			else if(++bad==3) ESP_LOGE("longshot","display does not answer, giving up");
			shown=v; drawn=ls_ms(); first=false;
		}
		vTaskDelay(pdMS_TO_TICKS(50));
	}
	ls_leds(0);
	ls_panel_done=true;
	vTaskDelete(NULL);
}

// ---- microSD --------------------------------------------------------------

static FILE *ls_open_log(void) {
	unsigned next=1;
	DIR *dir=opendir(LS_CARD);
	if(!dir) return NULL;
	for(struct dirent *e;(e=readdir(dir));) {
		unsigned n;
		if(sscanf(e->d_name,"LS%5u.CSV",&n)==1 && n>=next) next=n+1;
	}
	closedir(dir);
	char name[32];
	snprintf(name,sizeof(name),LS_CARD"/LS%05u.CSV",next>99999?99999:next);
	FILE *f=fopen(name,"w");
	if(f && fputs(LS_LOG_HEADER,f)<0) { fclose(f); f=NULL; }
	return f;
}

static void ls_card_task(void *arg) {
	(void)arg;
	static char buf[1024];
	sdmmc_card_t *card=NULL; FILE *f=NULL; uint32_t retry=ls_ms()-60000, sync=0; size_t size=0;
	while(!ls_quit) {
		if(!f && ls_ms()-retry>=60000) {
			retry=ls_ms();
			sdmmc_host_t host=SDSPI_HOST_DEFAULT();
			sdspi_device_config_t slot=SDSPI_DEVICE_CONFIG_DEFAULT();
			// Never format a card that does not mount.
			esp_vfs_fat_sdmmc_mount_config_t cfg={.format_if_mount_failed=false,.max_files=3};
			host.slot=LS_SPI; host.max_freq_khz=10000;
			slot.host_id=LS_SPI; slot.gpio_cs=PIN_SD_CS;
			if(!card && esp_vfs_fat_sdspi_mount(LS_CARD,&host,&slot,&cfg,&card)!=ESP_OK) card=NULL;
			if(card) { f=ls_open_log(); size=0; ESP_LOGI("longshot","card mounted, log %s",f?"open":"failed"); }
		}
		size_t n=xStreamBufferReceive(ls_rows,buf,sizeof(buf),pdMS_TO_TICKS(200));
		if(!f) continue;
		bool ok=fwrite(buf,1,n,f)==n; size+=n;
		if(ok && ls_ms()-sync>=LS_LOG_SYNC_MS) { sync=ls_ms(); ok=!fflush(f) && !fsync(fileno(f)); }
		if(!ok || size>=LS_LOG_MAX_BYTES) {
			fclose(f); f=NULL;
			if(!ok) { esp_vfs_fat_sdcard_unmount(LS_CARD,card); card=NULL; }
			else f=ls_open_log(), size=0;
		}
	}
	if(f) fclose(f);
	if(card) esp_vfs_fat_sdcard_unmount(LS_CARD,card);
	ls_card_done=true;
	vTaskDelete(NULL);
}

// ---- interface for the LispBM extensions ----------------------------------

static void ls_app_allow(bool on) {
	portENTER_CRITICAL(&ls_mux);
	ls.allow=on; ls.allow_us=esp_timer_get_time();
	portEXIT_CRITICAL(&ls_mux);
}

// seconds <= 0 only asks. Otherwise returns only if sleep is refused.
static bool ls_app_sleep(float seconds,bool connected) {
	struct ls_idle i; struct ls_view v; bool aux, unused;
	portENTER_CRITICAL(&ls_mux);
	v=ls.view; aux=ls.aux_on; unused=ls.used_us==ls.start_us;
	i=(struct ls_idle){.starting=ls.stopping || (ls.stage>=POWER && ls.stage<=CONFIRM),
		.idle_ms=(uint32_t)((esp_timer_get_time()-ls.used_us)/1000),.balancing=ls.balancing};
	portEXIT_CRITICAL(&ls_mux);
	i.main_on=gpio_get_level(PIN_SW_STATE)!=0;
	i.charger=aux || get_vchg()>LS_AUX_V;
	i.connected=connected; i.amps=v.amps; i.level=v.level;
	// After a timer wake-up the bus only needs a short look.
	if(esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_TIMER && unused &&
			i.idle_ms>=3000) i.idle_ms=LS_SLEEP_AFTER_MS;
	if(!ls_may_sleep(i)) return false;
	if(seconds<=0) return true;

	ls_quit=true;
	for(int k=0;k<120 && !(ls_panel_done && ls_card_done);k++) vTaskDelay(pdMS_TO_TICKS(100));
	if(gpio_get_level(PIN_SW_STATE)) esp_restart();		// switched on meanwhile
	ltc_stop();
	comm_can_stop();
	gpio_set_level(PIN_CHG_EN,0);
	gpio_set_level(PIN_CAN_PWR_EN,0);
	// Same order as longshot_panel_sleep(): every line low, rail last.
	spi_bus_remove_device(ls_epd); spi_bus_remove_device(ls_led); spi_bus_free(LS_SPI);
	const int8_t low[]={PIN_LED_LATCH,PIN_SPI_SCK,PIN_SPI_MOSI,PIN_EPD_DC,PIN_EPD_RST,
		PIN_EPD_CS,PIN_SD_CS,CAN_TX_GPIO_NUM,PIN_PERIPH_EN};
	init_pin_list(low,sizeof(low),true,0);
	// Button low (EXT0), charger present (EXT1), timer to listen on CAN. The
	// transceiver is off during sleep, so CAN itself cannot wake the board.
	esp_sleep_enable_ext0_wakeup(PIN_BTN_WAKE,0);
	esp_sleep_enable_ext1_wakeup(BIT64(GPIO_NUM_4),ESP_EXT1_WAKEUP_ANY_HIGH);
	esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH,ESP_PD_OPTION_ON);
	esp_sleep_enable_timer_wakeup((uint64_t)((double)seconds*1e6));
	esp_deep_sleep_start();
	return true;
}

// Called once from hw_init(), after the board pins are set.
static void ls_app_start(void) {
	ls_boot=(int)esp_reset_reason();
	ESP_LOGI("longshot","firmware Rev " LS_REV " starts, reset reason %d, wake-up cause %d%s",ls_boot,
		(int)esp_sleep_get_wakeup_cause(),LS_POWER?"":", MONITOR BUILD, power outputs stay low");
	ls_watchdog();
	bool locked=ls_lock[0]==LS_LOCK_WORD && ls_lock[1]==~LS_LOCK_WORD;
	// A source that is attached at a restart waits for the key or a new plug.
	ls_charge=ls_aux_boot(ls_boot==ESP_RST_DEEPSLEEP);
	ls.soc=-1; ls.start_us=ls.used_us=esp_timer_get_time();
	if(longshot_panel_init()!=ESP_OK || longshot_panel_wake()!=ESP_OK)
		ESP_LOGE("longshot","peripheral rail");
	gpio_set_level(PIN_CAN_PWR_EN,1);
	comm_can_set_eid_rx_callback(ls_can_heard);
	comm_can_set_sid_rx_callback(ls_can_heard);

	const spi_bus_config_t bus={.mosi_io_num=PIN_SPI_MOSI,.miso_io_num=PIN_SPI_MISO,
		.sclk_io_num=PIN_SPI_SCK,.quadwp_io_num=-1,.quadhd_io_num=-1,.max_transfer_sz=EPD_BYTES+8};
	const spi_device_interface_config_t epd={.clock_speed_hz=4000000,.mode=0,
		.spics_io_num=PIN_EPD_CS,.queue_size=1};
	const spi_device_interface_config_t led={.clock_speed_hz=1000000,.mode=0,
		.spics_io_num=-1,.queue_size=1};
	ls_rows=xStreamBufferCreate(12288,1);
	bool ok=ls_rows && spi_bus_initialize(LS_SPI,&bus,SPI_DMA_CH_AUTO)==ESP_OK &&
		spi_bus_add_device(LS_SPI,&epd,&ls_epd)==ESP_OK &&
		spi_bus_add_device(LS_SPI,&led,&ls_led)==ESP_OK;
	TaskHandle_t fast=NULL, super=NULL;
	xTaskCreatePinnedToCore(ls_fast_task,"ls_fast",2560,NULL,18,&fast,1);
	if(ls_rows) xTaskCreatePinnedToCore(ls_super_task,"ls_super",5120,NULL,9,&super,tskNO_AFFINITY);
	if(ok) {
		xTaskCreatePinnedToCore(ls_panel_task,"ls_panel",4096,NULL,3,NULL,tskNO_AFFINITY);
		xTaskCreatePinnedToCore(ls_card_task,"ls_card",6144,NULL,2,NULL,tskNO_AFFINITY);
	} else {
		ls_panel_done=ls_card_done=true;
		ESP_LOGE("longshot","front panel bus");
	}
	if(longshot_button_start(ls_read,ls_event,locked)!=ESP_OK) {
		ESP_LOGE("longshot","button service");
		if(ls_button_wdt) esp_task_wdt_delete_user(ls_button_wdt);
		ls_watching&=~4u;
	} else ESP_LOGI("longshot","button service running");
	vTaskDelay(pdMS_TO_TICKS(50));		// both tasks register themselves first
	ls_watched("ls_fast",fast,1); ls_watched("ls_super",super,2);
}
