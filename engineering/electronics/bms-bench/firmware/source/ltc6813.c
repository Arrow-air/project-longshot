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

/*
 * Differences to the STM32 driver in vesc_bms_fw:
 *
 * - Hardware SPI (mode 3) with manual CS instead of bit-banging. Every register
 *   access is a single SPI transaction, so a FreeRTOS context switch cannot open
 *   a gap in the middle of a frame (important over isoSPI).
 * - Explicit wake-up sequence before every cycle (needed with an LTC6820 in
 *   between, harmless on direct SPI).
 * - GPIO6..GPIO9 pull-downs are switched off in config register B. The stock
 *   driver wrote 0 there, which enables the pull-downs and corrupts any
 *   thermistor or analog input on GPIO6..9 (DC2350B: GPIO6/7 are thermistor
 *   inputs).
 * - Self test compares raw ADC codes instead of float-converted values.
 * - Discharge watchdog: if the application stops refreshing the discharge
 *   requests, all discharge switches are released.
 * - Discharge is refused for cells below LTC_DSC_MIN_V regardless of what the
 *   application requests.
 * - DCTO stays 0, so the LTC6813 watchdog clears all discharge bits about 2 s
 *   after the last valid command if the ESP32 crashes or goes to sleep.
 * - Open wire check (ADOW) implemented.
 *
 * This file is included from the hardware source file, which provides the
 * PIN_LTC_* and LTC_* configuration macros.
 */

#include "ltc6813.h"

#include <string.h>
#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"

#ifndef LTC_SPI_HOST
#define LTC_SPI_HOST				SPI3_HOST
#endif
#ifndef LTC_SPI_CLOCK_HZ
#define LTC_SPI_CLOCK_HZ			500000
#endif
#ifndef LTC_POLL_MS
#define LTC_POLL_MS					100
#endif
#ifndef LTC_MUTE_SETTLE_MS
#define LTC_MUTE_SETTLE_MS			5
#endif
#ifndef LTC_DSC_WATCHDOG_MS
#define LTC_DSC_WATCHDOG_MS			3000
#endif
#ifndef LTC_DSC_MIN_V
#define LTC_DSC_MIN_V				3.0
#endif
#ifndef LTC_ADC_TIMEOUT_US
#define LTC_ADC_TIMEOUT_US			20000
#endif

// Private variables
static spi_device_handle_t m_spi = NULL;
static SemaphoreHandle_t m_spi_mtx = NULL;
static SemaphoreHandle_t m_data_mtx = NULL;
static volatile bool m_running = false;
static volatile bool m_dsc_req[LTC_MAX_CELLS] = {false};
static bool m_dsc_now[LTC_MAX_CELLS] = {false};
static volatile int64_t m_dsc_feed_us = 0;
static ltc_data_t m_data;
static bool m_have_valid_cells = false;

// ------------------------------------------------------------------
// Low level
// ------------------------------------------------------------------

static uint16_t calc_pec(uint8_t len, const uint8_t *data) {
	uint16_t crc = 0x10;

	while (len--) {
		crc ^= ((uint16_t)(*data++) << 7);

		for (int i = 0;i < 8;i++) {
			uint16_t eor = crc & 0x4000 ? 0x4599 : 0;
			crc <<= 1;
			crc ^= eor;
		}
	}

	return (crc & 0x7fff) << 1;
}

static void cs_low(void) {
	gpio_set_level(PIN_LTC_CS, 0);
	esp_rom_delay_us(5);
}

static void cs_high(void) {
	esp_rom_delay_us(5);
	gpio_set_level(PIN_LTC_CS, 1);
	esp_rom_delay_us(5);
}

static void spi_xfer(uint8_t *rx, const uint8_t *tx, int len) {
	spi_transaction_t t;
	memset(&t, 0, sizeof(t));
	t.length = len * 8;
	t.tx_buffer = tx;
	t.rx_buffer = rx;
	spi_device_polling_transmit(m_spi, &t);
}

static void build_cmd(uint16_t cmd, uint8_t *buf) {
	buf[0] = cmd >> 8;
	buf[1] = cmd & 0xFF;
	uint16_t pec = calc_pec(2, buf);
	buf[2] = pec >> 8;
	buf[3] = pec & 0xFF;
}

static void write_cmd(uint16_t cmd) {
	uint8_t tx[4];
	build_cmd(cmd, tx);
	cs_low();
	spi_xfer(NULL, tx, 4);
	cs_high();
}

static void write_reg_group(uint16_t cmd, const uint8_t *data6) {
	uint8_t tx[12];
	build_cmd(cmd, tx);
	memcpy(tx + 4, data6, 6);
	uint16_t pec = calc_pec(6, data6);
	tx[10] = pec >> 8;
	tx[11] = pec & 0xFF;
	cs_low();
	spi_xfer(NULL, tx, 12);
	cs_high();
}

static bool read_reg_group(uint16_t cmd, uint8_t *data6) {
	uint8_t tx[12], rx[12];
	memset(tx, 0xFF, sizeof(tx));
	memset(rx, 0, sizeof(rx));
	build_cmd(cmd, tx);

	cs_low();
	spi_xfer(rx, tx, 12);
	cs_high();

	// A floating or stuck MISO line gives all-ones or all-zeros. Reject those
	// explicitly instead of relying on the PEC alone.
	bool all_ff = true, all_00 = true;
	for (int i = 4;i < 12;i++) {
		if (rx[i] != 0xFF) all_ff = false;
		if (rx[i] != 0x00) all_00 = false;
	}

	if (all_ff || all_00) {
		return false;
	}

	uint16_t pec = calc_pec(6, rx + 4);
	if (pec != (((uint16_t)rx[10] << 8) | (uint16_t)rx[11])) {
		return false;
	}

	memcpy(data6, rx + 4, 6);
	return true;
}

/*
 * A falling CS edge wakes both the LTC6820 and the LTC6813 core. t_WAKE of the
 * LTC6813 is up to 400 us. Done twice so that a sleeping LTC6820 and a sleeping
 * LTC6813 behind it both come up.
 */
static void ltc_wakeup(void) {
	for (int i = 0;i < 2;i++) {
		gpio_set_level(PIN_LTC_CS, 0);
		esp_rom_delay_us(300);
		gpio_set_level(PIN_LTC_CS, 1);
		esp_rom_delay_us(500);
	}
}

/*
 * Wait for an ADC conversion to finish. Sleep for the expected minimum
 * conversion time with CS released, then poll with PLADC. SDO is held low
 * while converting and released when done. Polling is busy-waiting in short
 * steps so the isoSPI port never sees a long idle gap while CS is low.
 */
static bool wait_adc(int min_ms) {
	if (min_ms > 0) {
		vTaskDelay(pdMS_TO_TICKS(min_ms));
	}

	uint8_t tx[4];
	build_cmd(LTC_PLADC, tx);
	int64_t start = esp_timer_get_time();

	cs_low();
	spi_xfer(NULL, tx, 4);

	bool done = false;
	uint8_t ff = 0xFF;
	uint8_t r = 0;
	for (;;) {
		spi_xfer(&r, &ff, 1);
		if (r != 0) {
			done = true;
			break;
		}

		if ((esp_timer_get_time() - start) > LTC_ADC_TIMEOUT_US) {
			break;
		}

		esp_rom_delay_us(100);
	}

	cs_high();
	return done;
}

static void write_config(const bool *dsc) {
	uint8_t a[6] = {0};
	a[0] = 0xF8 | LTC_REFON; // GPIO1..5 pull-downs off, reference kept on
	// a[1..3]: VUV/VOV comparators unused (the application does protection)
	for (int i = 0;i < 8;i++) {
		if (dsc[i]) a[4] |= 1 << i;			// DCC1..8
	}
	for (int i = 8;i < 12;i++) {
		if (dsc[i]) a[5] |= 1 << (i - 8);	// DCC9..12, DCTO = 0
	}
	write_reg_group(LTC_WRCFGA, a);

	uint8_t b[6] = {0};
	b[0] = 0x0F; // GPIO6..9 pull-downs off
	for (int i = 12;i < 16;i++) {
		if (dsc[i]) b[0] |= 1 << (i - 12 + 4);	// DCC13..16
	}
	if (dsc[16]) b[1] |= 0x01; // DCC17
	if (dsc[17]) b[1] |= 0x02; // DCC18
	write_reg_group(LTC_WRCFGB, b);
}

static bool read_cells_raw(uint16_t *raw) {
	static const uint16_t cmds[6] = {
			LTC_RDCVA, LTC_RDCVB, LTC_RDCVC, LTC_RDCVD, LTC_RDCVE, LTC_RDCVF
	};

	bool ok = true;
	uint8_t buf[6];

	for (int g = 0;g < 6;g++) {
		if (read_reg_group(cmds[g], buf)) {
			for (int j = 0;j < 3;j++) {
				raw[g * 3 + j] = (uint16_t)buf[2 * j] | (uint16_t)buf[2 * j + 1] << 8;
			}
		} else {
			ok = false;
			for (int j = 0;j < 3;j++) {
				raw[g * 3 + j] = 0xFFFF;
			}
		}
	}

	return ok;
}

static bool read_cells(float *cells) {
	uint16_t raw[LTC_MAX_CELLS];
	bool ok = read_cells_raw(raw);

	if (ok) {
		for (int i = 0;i < LTC_MAX_CELLS;i++) {
			cells[i] = (float)raw[i] * 1e-4f;
		}
	}

	return ok;
}

static float u16_le(const uint8_t *p) {
	return (float)((uint16_t)p[0] | (uint16_t)p[1] << 8);
}

// ------------------------------------------------------------------
// Measurement cycle
// ------------------------------------------------------------------

static void update_discharge_targets(void) {
	int64_t now = esp_timer_get_time();
	bool wd_ok = (now - m_dsc_feed_us) < ((int64_t)LTC_DSC_WATCHDOG_MS * 1000);

	for (int i = 0;i < LTC_MAX_CELLS;i++) {
		if (!wd_ok) {
			m_dsc_req[i] = false;
		}

		m_dsc_now[i] = m_dsc_req[i] && m_have_valid_cells &&
				m_data.v_cell[i] > LTC_DSC_MIN_V;
	}
}

static bool measure_cycle(void) {
	bool ok = true;
	bool any_dsc = false;
	uint8_t buf[6];

	float cells[LTC_MAX_CELLS];
	float cells_bal[LTC_MAX_CELLS];
	float gpio[LTC_NUM_GPIO];
	float ref2 = 0.0, sum = 0.0, temp = 0.0;
	bool cells_ok = false, cells_bal_ok = false, aux_ok = true, stat_ok = false;

	update_discharge_targets();
	for (int i = 0;i < LTC_MAX_CELLS;i++) {
		if (m_dsc_now[i]) {
			any_dsc = true;
		}
	}

	ltc_wakeup();
	write_config(m_dsc_now);

	// Cell voltages with discharge running. Only useful as a diagnostic
	// (sense wire and fuse resistance), so skipped when nothing discharges.
	if (any_dsc) {
		write_cmd(LTC_ADCV | LTC_MD10 | LTC_DCP);
		ok &= wait_adc(2);
		cells_bal_ok = read_cells(cells_bal);
	}

	// Mute discharge for the real measurements
	write_cmd(LTC_MUTE);
	if (any_dsc) {
		vTaskDelay(pdMS_TO_TICKS(LTC_MUTE_SETTLE_MS));
	}

	write_cmd(LTC_ADCV | LTC_MD10);
	ok &= wait_adc(2);
	cells_ok = read_cells(cells);

	// GPIO1..9 and REF2
	write_cmd(LTC_ADAX | LTC_MD10);
	ok &= wait_adc(3);

	if (read_reg_group(LTC_RDAUXA, buf)) {
		gpio[0] = u16_le(buf + 0) * 1e-4f;
		gpio[1] = u16_le(buf + 2) * 1e-4f;
		gpio[2] = u16_le(buf + 4) * 1e-4f;
	} else {
		aux_ok = false;
	}

	if (read_reg_group(LTC_RDAUXB, buf)) {
		gpio[3] = u16_le(buf + 0) * 1e-4f;
		gpio[4] = u16_le(buf + 2) * 1e-4f;
		ref2 = u16_le(buf + 4) * 1e-4f;
	} else {
		aux_ok = false;
	}

	if (read_reg_group(LTC_RDAUXC, buf)) {
		gpio[5] = u16_le(buf + 0) * 1e-4f;
		gpio[6] = u16_le(buf + 2) * 1e-4f;
		gpio[7] = u16_le(buf + 4) * 1e-4f;
	} else {
		aux_ok = false;
	}

	if (read_reg_group(LTC_RDAUXD, buf)) {
		gpio[8] = u16_le(buf + 0) * 1e-4f;
	} else {
		aux_ok = false;
	}

	// Sum of cells and die temperature
	write_cmd(LTC_ADSTAT | LTC_MD10);
	ok &= wait_adc(2);

	if (read_reg_group(LTC_RDSTATA, buf)) {
		sum = u16_le(buf + 0) * 1e-4f * 30.0f;
		temp = u16_le(buf + 2) * 1e-4f / 7.6e-3f - 276.0f;
		stat_ok = true;
	}

	write_cmd(LTC_UNMUTE);

	ok = ok && cells_ok && aux_ok && stat_ok && (!any_dsc || cells_bal_ok);

	xSemaphoreTake(m_data_mtx, portMAX_DELAY);

	if (cells_ok) {
		memcpy(m_data.v_cell, cells, sizeof(cells));
		m_have_valid_cells = true;
	}

	if (any_dsc) {
		if (cells_bal_ok) {
			memcpy(m_data.v_cell_bal, cells_bal, sizeof(cells_bal));
		}
	} else if (cells_ok) {
		memcpy(m_data.v_cell_bal, cells, sizeof(cells));
	}

	if (aux_ok) {
		memcpy(m_data.v_gpio, gpio, sizeof(gpio));
		m_data.v_ref2 = ref2;
	}

	if (stat_ok) {
		m_data.v_sum = sum;
		m_data.temp_ic = temp;
	}

	m_data.cycles++;
	if (ok) {
		m_data.err_streak = 0;
		m_data.t_last_ok_us = esp_timer_get_time();
	} else {
		m_data.pec_errors++;
		m_data.err_streak++;
	}

	xSemaphoreGive(m_data_mtx);

	return ok;
}

static void ltc_task(void *arg) {
	(void)arg;

	for (;;) {
		if (m_running) {
			xSemaphoreTake(m_spi_mtx, portMAX_DELAY);
			if (m_running) {
				measure_cycle();
			}
			xSemaphoreGive(m_spi_mtx);
		}

		vTaskDelay(pdMS_TO_TICKS(LTC_POLL_MS));
	}
}

// ------------------------------------------------------------------
// Public API
// ------------------------------------------------------------------

void ltc_init(void) {
	m_spi_mtx = xSemaphoreCreateMutex();
	m_data_mtx = xSemaphoreCreateMutex();
	memset(&m_data, 0, sizeof(m_data));

	gpio_config_t io = {0};
	io.pin_bit_mask = BIT64(PIN_LTC_CS);
	io.mode = GPIO_MODE_OUTPUT;
	io.pull_up_en = GPIO_PULLUP_DISABLE;
	io.pull_down_en = GPIO_PULLDOWN_DISABLE;
	io.intr_type = GPIO_INTR_DISABLE;
	gpio_config(&io);
	gpio_set_level(PIN_LTC_CS, 1);

	spi_bus_config_t buscfg = {
			.mosi_io_num = PIN_LTC_MOSI,
			.miso_io_num = PIN_LTC_MISO,
			.sclk_io_num = PIN_LTC_SCK,
			.quadwp_io_num = -1,
			.quadhd_io_num = -1,
			.max_transfer_sz = 64,
	};
	spi_bus_initialize(LTC_SPI_HOST, &buscfg, SPI_DMA_DISABLED);

	spi_device_interface_config_t devcfg = {
			.mode = 3, // CPOL = 1, CPHA = 1
			.clock_speed_hz = LTC_SPI_CLOCK_HZ,
			.spics_io_num = -1, // CS is driven manually
			.queue_size = 1,
	};
	spi_bus_add_device(LTC_SPI_HOST, &devcfg, &m_spi);

	// SDO of the LTC6813 is open drain. An external pull-up to 3.3 V
	// (4.7 k - 10 k) is still recommended for clean edges.
	gpio_set_pull_mode(PIN_LTC_MISO, GPIO_PULLUP_ONLY);

	xTaskCreatePinnedToCore(ltc_task, "ltc6813", 4096, NULL, 7, NULL, tskNO_AFFINITY);
}

/*
 * Wake the LTC6813, verify communication by reading back config register A and
 * run one measurement cycle. Returns true if the chip answered correctly.
 */
bool ltc_start(void) {
	xSemaphoreTake(m_spi_mtx, portMAX_DELAY);

	bool no_dsc[LTC_MAX_CELLS] = {false};
	ltc_wakeup();
	write_config(no_dsc);

	uint8_t buf[6];
	bool ok = read_reg_group(LTC_RDCFGA, buf);

	// Bits 7..3 of byte 0 read back the logic level of GPIO1..5, not the
	// written pull-down setting, so they depend on what is connected (an NTC
	// pulls its input low). Only register-backed bits are compared: REFON as
	// written, and the under/overvoltage thresholds (bytes 1..3) as zero. With
	// the PEC this shows the write reached the chip; REFON resets to 0 in sleep.
	if (ok && ((buf[0] & LTC_REFON) == 0 || buf[1] != 0 || buf[2] != 0 || buf[3] != 0)) {
		ok = false;
	}

	if (ok) {
		ok = measure_cycle();
	}

	if (ok) {
		m_running = true;
	}

	xSemaphoreGive(m_spi_mtx);

	return ok;
}

/*
 * Stop polling and release all discharge switches. The LTC6813 enters sleep
 * on its own when its watchdog expires about 2 s later.
 */
void ltc_stop(void) {
	ltc_clear_discharge();

	xSemaphoreTake(m_spi_mtx, portMAX_DELAY);
	m_running = false;

	bool no_dsc[LTC_MAX_CELLS] = {false};
	memcpy(m_dsc_now, no_dsc, sizeof(no_dsc));
	ltc_wakeup();
	write_config(no_dsc);

	// Switch the reference off, keep the pull-downs disabled
	uint8_t a[6] = {0};
	a[0] = 0xF8;
	write_reg_group(LTC_WRCFGA, a);

	xSemaphoreGive(m_spi_mtx);
}

bool ltc_is_running(void) {
	return m_running;
}

void ltc_get_data(ltc_data_t *out) {
	xSemaphoreTake(m_data_mtx, portMAX_DELAY);
	*out = m_data;
	xSemaphoreGive(m_data_mtx);
}

bool ltc_data_fresh(int max_age_ms) {
	xSemaphoreTake(m_data_mtx, portMAX_DELAY);
	int64_t t = m_data.t_last_ok_us;
	xSemaphoreGive(m_data_mtx);

	return m_running && t > 0 && (esp_timer_get_time() - t) < ((int64_t)max_age_ms * 1000);
}

void ltc_set_discharge(int cell, bool on) {
	if (cell < 0 || cell >= LTC_MAX_CELLS) {
		return;
	}

	m_dsc_req[cell] = on;
}

/*
 * Returns the discharge state that is actually applied, which can differ
 * from the request (watchdog, minimum voltage, no valid data yet).
 */
bool ltc_get_discharge(int cell) {
	if (cell < 0 || cell >= LTC_MAX_CELLS) {
		return false;
	}

	return m_dsc_now[cell];
}

void ltc_clear_discharge(void) {
	for (int i = 0;i < LTC_MAX_CELLS;i++) {
		m_dsc_req[i] = false;
	}
}

void ltc_feed_discharge_watchdog(void) {
	m_dsc_feed_us = esp_timer_get_time();
}

/*
 * Digital self test of the cell ADC path (CVST). In MD10 with ST01 every cell
 * register must read 0x9555.
 */
bool ltc_self_test(void) {
	xSemaphoreTake(m_spi_mtx, portMAX_DELAY);

	ltc_wakeup();
	write_cmd(LTC_CVST | LTC_MD10 | LTC_ST01);
	bool ok = wait_adc(2);

	uint16_t raw[LTC_MAX_CELLS];
	ok &= read_cells_raw(raw);

	for (int i = 0;i < LTC_MAX_CELLS && ok;i++) {
		if (raw[i] != 0x9555) {
			ok = false;
		}
	}

	// Clear the self-test pattern so it cannot be mistaken for cell data
	write_cmd(LTC_CLRCELL);

	xSemaphoreGive(m_spi_mtx);

	return ok;
}

/*
 * Open wire check following the ADOW procedure in the LTC6813 datasheet.
 * open_wires must hold cells + 1 entries (C0 .. C<cells>). Returns the number
 * of open wires found, or -1 on a communication error. Discharge is off
 * during the check.
 */
int ltc_open_wire_check(int cells, bool *open_wires) {
	if (cells < 2 || cells > LTC_MAX_CELLS) {
		return -1;
	}

	uint16_t pu[LTC_MAX_CELLS], pd[LTC_MAX_CELLS];
	bool ok = true;

	xSemaphoreTake(m_spi_mtx, portMAX_DELAY);

	bool no_dsc[LTC_MAX_CELLS] = {false};
	ltc_wakeup();
	write_config(no_dsc);

	for (int i = 0;i < 3;i++) {
		write_cmd(LTC_ADOW | LTC_MD10 | LTC_PUP);
		ok &= wait_adc(2);
	}
	ok &= read_cells_raw(pu);

	for (int i = 0;i < 3;i++) {
		write_cmd(LTC_ADOW | LTC_MD10);
		ok &= wait_adc(2);
	}
	ok &= read_cells_raw(pd);

	// Restore the requested discharge state for the next regular cycle
	write_config(m_dsc_now);

	xSemaphoreGive(m_spi_mtx);

	if (!ok) {
		return -1;
	}

	int found = 0;
	for (int i = 0;i <= cells;i++) {
		open_wires[i] = false;
	}

	// C0 is open if cell 1 reads exactly zero with pull-up current
	if (pu[0] == 0) {
		open_wires[0] = true;
	}

	// C(n) is open if CELL_PU(n+1) - CELL_PD(n+1) < -400 mV
	for (int n = 1;n < cells;n++) {
		float delta = ((float)pu[n] - (float)pd[n]) * 1e-4f;
		if (delta < -0.4f) {
			open_wires[n] = true;
		}
	}

	// The top wire is open if the top cell reads exactly zero with pull-down current
	if (pd[cells - 1] == 0) {
		open_wires[cells] = true;
	}

	for (int i = 0;i <= cells;i++) {
		if (open_wires[i]) {
			found++;
		}
	}

	return found;
}
