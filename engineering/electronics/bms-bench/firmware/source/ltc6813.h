/*
	LTC6813 driver for VESC Express (ESP-IDF), Project Longshot.

	Ported from vesc_bms_fw/drivers/ltc6813.c (Copyright 2018 - 2020 Benjamin Vedder)
	and adapted for ESP32 hardware SPI, isoSPI (LTC6820) and direct SPI.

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

#ifndef LTC6813_H_
#define LTC6813_H_

#include <stdint.h>
#include <stdbool.h>

#define LTC_MAX_CELLS				18
#define LTC_NUM_GPIO				9

// Commands
#define LTC_ADCV					0x0260
#define LTC_ADOW					0x0228
#define LTC_CVST					0x0207
#define LTC_ADSTAT					0x0468
#define LTC_ADAX					0x0460
#define LTC_MUTE					0x0028
#define LTC_UNMUTE					0x0029
#define LTC_PLADC					0x0714
#define LTC_CLRCELL					0x0711

#define LTC_RDCVA					0x0004
#define LTC_RDCVB					0x0006
#define LTC_RDCVC					0x0008
#define LTC_RDCVD					0x000A
#define LTC_RDCVE					0x0009
#define LTC_RDCVF					0x000B
#define LTC_RDAUXA					0x000C
#define LTC_RDAUXB					0x000E
#define LTC_RDAUXC					0x000D
#define LTC_RDAUXD					0x000F
#define LTC_RDSTATA					0x0010
#define LTC_RDSTATB					0x0012
#define LTC_RDCFGA					0x0002
#define LTC_RDCFGB					0x0026

#define LTC_WRCFGA					0x0001
#define LTC_WRCFGB					0x0024

// Command bits
#define LTC_MD01					0x0080 // 27 kHz (fast)
#define LTC_MD10					0x0100 // 7 kHz (normal)
#define LTC_MD11					0x0180 // 26 Hz (filtered)
#define LTC_DCP						0x0010
#define LTC_PUP						0x0040
#define LTC_ST01					0x0020

// Config register A, byte 0
#define LTC_REFON					0x04

typedef struct {
	float v_cell[LTC_MAX_CELLS];		// Measured with discharge muted [V]
	float v_cell_bal[LTC_MAX_CELLS];	// Measured with discharge active [V]
	float v_gpio[LTC_NUM_GPIO];			// GPIO1..GPIO9 [V]
	float v_ref2;						// Second reference, nominally 3.0 V
	float v_sum;						// Sum of all cells from the status group [V]
	float temp_ic;						// Die temperature [degC]
	uint32_t cycles;					// Completed measurement cycles
	uint32_t pec_errors;				// Total PEC/timeout errors since init
	uint32_t err_streak;				// Consecutive failed cycles
	int64_t t_last_ok_us;				// esp_timer time of last fully valid cycle
} ltc_data_t;

void ltc_init(void);
bool ltc_start(void);
void ltc_stop(void);
bool ltc_is_running(void);
void ltc_get_data(ltc_data_t *out);
bool ltc_data_fresh(int max_age_ms);
void ltc_set_discharge(int cell, bool on);
bool ltc_get_discharge(int cell);
void ltc_clear_discharge(void);
void ltc_feed_discharge_watchdog(void);
bool ltc_self_test(void);
int ltc_open_wire_check(int cells, bool *open_wires);

#endif /* LTC6813_H_ */
