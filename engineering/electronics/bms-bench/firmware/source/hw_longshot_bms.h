/*
	Project Longshot BMS - VESC Express hardware configuration
	ESP32-S3-WROOM-1-N16R8 + LTC6813-1

	This file is part of the VESC firmware.

	The VESC firmware is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    The VESC firmware is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
    */

#ifndef MAIN_HWCONF_LONGSHOT_HW_LONGSHOT_BMS_H_
#define MAIN_HWCONF_LONGSHOT_HW_LONGSHOT_BMS_H_

#include "driver/gpio.h"
#include "datatypes.h"

// Board variants (e.g. hw_longshot_bms_n8r8.h) set their own name and target
// before including this file.
#ifndef LONGSHOT_VARIANT
#define HW_NAME						"Longshot BMS"
#define HW_TARGET					"esp32s3_n16r8"
#endif

#define HW_INIT_HOOK()				hw_init()

// Configuration overrides (BMS settings page in VESC Tool)
#define OVR_CONF_PARSER_C			"ls_confparser.c"
#define OVR_CONF_PARSER_H			"ls_confparser.h"
#define OVR_CONF_XML_C				"ls_confxml.c"
#define OVR_CONF_XML_H				"ls_confxml.h"
#define OVR_CONF_DEFAULT			"ls_conf_default.h"
#define OVR_CONF_SERIALIZE			ls_confparser_serialize_main_config_t
#define OVR_CONF_DESERIALIZE		ls_confparser_deserialize_main_config_t
#define OVR_CONF_SET_DEFAULTS		ls_confparser_set_defaults_main_config_t
#define OVR_CONF_MAIN_CONFIG
#define VAR_INIT_CODE				259763459

typedef enum {
	BALANCE_MODE_DISABLED = 0,
	BALANCE_MODE_CHARGING_ONLY,
	BALANCE_MODE_DURING_AND_AFTER_CHARGING,
	BALANCE_MODE_ALWAYS
} BMS_BALANCE_MODE;

typedef enum {
	I_MEASURE_MODE_BMS = 0,
	I_MEASURE_MODE_VESC
} I_MEASURE_MODE;

// Same layout as the BMS RB configuration (ls_settings.xml is a copy of
// rb_settings.xml). Do not change without regenerating ls_confparser.c and
// ls_confxml.c.
typedef struct {
	int controller_id;
	CAN_BAUD can_baud_rate;
	int can_status_rate_hz;
	WIFI_MODE wifi_mode;
	char wifi_sta_ssid[36];
	char wifi_sta_key[26];
	char wifi_ap_ssid[36];
	char wifi_ap_key[26];
	bool use_tcp_local;
	bool use_tcp_hub;
	char tcp_hub_url[36];
	uint16_t tcp_hub_port;
	char tcp_hub_id[26];
	char tcp_hub_pass[26];
	BLE_MODE ble_mode;
	char ble_name[9];
	uint32_t ble_pin;
	uint32_t ble_service_capacity;
	uint32_t ble_chr_descr_capacity;

	BMS_BALANCE_MODE balance_mode;
	int max_bal_ch;
	bool dist_bal;
	float vc_balance_start;
	float vc_balance_end;
	float vc_charge_start;
	float vc_charge_end;
	float vc_charge_min;
	float vc_balance_min;
	float balance_max_current;
	float min_current_ah_wh_cnt;
	float min_current_sleep;
	float v_charge_detect;
	float t_charge_max;
	I_MEASURE_MODE i_measure_mode;
	int sleep_timeout_reset_ms;
	float min_charge_current;
	float max_charge_current;
	float soc_filter_const;
	float t_bal_lim_start;
	float t_bal_lim_end;
	float t_charge_min;
	bool t_charge_mon_en;
} main_config_t;

/*
 * ================================================================
 * ESP32-S3-WROOM-1-N16R8 pin rules
 * ================================================================
 * Do not use: GPIO26..32 (flash), GPIO33..37 (octal PSRAM on R8 modules),
 * GPIO19/20 (native USB, used by VESC Tool), GPIO0/3/45/46 (strapping),
 * GPIO43/44 (UART0 boot log).
 * GPIO2..5 are configured as ADC inputs by adc_init() (HW_ADC_CH1..4
 * defaults), so they are only used for analog signals here.
 */

// CAN (TWAI) - same pins as the stock "S3 N16R8" target
#define CAN_TX_GPIO_NUM				16
#define CAN_RX_GPIO_NUM				17

// LTC6813 SPI. SPI3 is used so that SPI2 stays free for displays/logging.
// With a DC2792B (LTC6820) set its POL and PHA jumpers to 1 (SPI mode 3).
#define LTC_SPI_HOST				SPI3_HOST
#define LTC_SPI_CLOCK_HZ			500000
#define PIN_LTC_CS					10
#define PIN_LTC_MOSI				11
#define PIN_LTC_SCK					12
#define PIN_LTC_MISO				13

// LTC measurement loop
#define LTC_POLL_MS					100
#define LTC_MUTE_SETTLE_MS			5
#define LTC_DSC_WATCHDOG_MS			3000	// Release balancing if Lisp stops feeding
#define LTC_DSC_MIN_V				3.0		// Never discharge a cell below this

/*
 * ================================================================
 * Board options. Defaults: DC2350B bench setup
 * (ESP32-S3 dev board -> DC2792B (LTC6820) -> DC2350B)
 * ================================================================
 */

// Series cells connected to C1..Cn. Changeable at runtime with bms-set-cells.
#define HW_CELLS_DEFAULT			14

// Thermistors on LTC6813 GPIOs (1-based). DC2350B J3: GPIO1, 2, 6, 7 have
// 49.9k pull-ups to VREF2.
#define HW_NTC_NUM					4
#define HW_NTC_GPIOS				{1, 2, 6, 7}
#define HW_NTC_R_PULLUP				49.9e3
#define HW_NTC_R25					10.0e3	// Bench: Vishay NTCLE100E3103JB0 (10k)
#define HW_NTC_BETA					3977.0	// Bench: NTCLE100E3103JB0 B25/85. Change for the VS_PCB NTCs

// Pack current from a shunt amplifier into an LTC6813 GPIO.
// 0 = no current sensor. DC2350B: GPIO8 (J3 pin 13) is a filtered analog input.
// i = (v_gpio - HW_CURR_V_ZERO - offset) / HW_CURR_V_PER_A, positive = discharge
#define HW_CURR_GPIO				0
#define HW_CURR_V_ZERO				1.5		// Amplifier output at 0 A (e.g. REF = VREF2 / 2)
#define HW_CURR_V_PER_A				0.005	// e.g. INA240A2 (50 V/V) x 0.1 mOhm
#define HW_CURR_INVERT				0

// Charge-port voltage divider on an ESP32 ADC1 pin. 0 = not fitted.
// GPIO4 = ADC1_CHANNEL_3.
#define HW_HAS_VCHG					0
#define HW_VCHG_ADC_CH				ADC1_CHANNEL_3
#define HW_VCHG_R_TOP				200.0e3
#define HW_VCHG_R_BOT				10.0e3

// Charge switch enable (active high). -1 = not fitted.
#define PIN_CHG_EN					-1

// Status LED (active high). -1 = not fitted.
#define PIN_LED						-1

// Functions
void hw_init(void);

#endif /* MAIN_HWCONF_LONGSHOT_HW_LONGSHOT_BMS_H_ */
