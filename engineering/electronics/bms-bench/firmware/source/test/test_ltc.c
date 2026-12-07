// Host test for hwconf/longshot/ltc6813.c against a register-level LTC6813 emulator.
// Build and run: see run_tests.sh

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// Board macros normally provided by hw_longshot_bms.h
#define PIN_LTC_CS			10
#define PIN_LTC_MOSI		11
#define PIN_LTC_SCK			12
#define PIN_LTC_MISO		13
#define LTC_SPI_HOST		SPI3_HOST
#define LTC_DSC_MIN_V		3.0

#include "ltc6813.c"

// ------------------------------------------------------------------
// Fake time and RTOS
// ------------------------------------------------------------------
static int64_t g_time_us = 1000000;
int64_t esp_timer_get_time(void) { return g_time_us; }
void esp_rom_delay_us(uint32_t us) { g_time_us += us; }
void vTaskDelay(TickType_t t) { g_time_us += (int64_t)t * 1000; }
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return (void*)1; }
BaseType_t xSemaphoreTake(SemaphoreHandle_t s, TickType_t t) { return 1; }
BaseType_t xSemaphoreGive(SemaphoreHandle_t s) { return 1; }
BaseType_t xTaskCreatePinnedToCore(void (*f)(void*), const char *n, uint32_t st, void *a, int prio, TaskHandle_t *h, int core) { return 1; }
esp_err_t gpio_config(const gpio_config_t *c) { return 0; }
esp_err_t gpio_set_pull_mode(int pin, gpio_pull_mode_t m) { return 0; }
esp_err_t spi_bus_initialize(spi_host_device_t h, const spi_bus_config_t *c, int dma) { return 0; }
esp_err_t spi_bus_add_device(spi_host_device_t h, const spi_device_interface_config_t *c, spi_device_handle_t *d) {
	if (c->mode != 3) { printf("FAIL: SPI mode %d\n", c->mode); exit(1); }
	*d = (void*)1; return 0;
}

// ------------------------------------------------------------------
// LTC6813 emulator
// ------------------------------------------------------------------
typedef struct {
	uint8_t cfga[6], cfgb[6];
	float cell[18];
	float gpio[9];
	float ref2;
	float temp;
	uint16_t cv[18];
	uint16_t aux[12]; // G1 G2 G3 | G4 G5 REF | G6 G7 G8 | G9 x x
	uint16_t stat[3];
	bool muted;
	int busy_polls;
	bool disconnected;
	int corrupt_next_read; // corrupt the n-th following read frame (1 = next)
	int open_wire;         // -1 none, otherwise C number
	int n_cells_wired;
	// Frame state
	bool cs_low;
	uint8_t rx[64]; int rx_len;
	uint8_t resp[8]; bool resp_valid; bool is_pladc;
	// Stats
	int bad_cmd_pec, bad_data_pec, frames;
	int adcv_unmuted_dcp, adcv_muted, adcv_other;
	bool last_adcv_dcp_saw_dsc;
} emu_t;

static emu_t E;

static bool emu_dcc(int i) {
	if (i < 8) return E.cfga[4] & (1 << i);
	if (i < 12) return E.cfga[5] & (1 << (i - 8));
	if (i < 16) return E.cfgb[0] & (1 << (i - 12 + 4));
	return E.cfgb[1] & (1 << (i - 16));
}

static void put16(uint8_t *p, uint16_t v) { p[0] = v & 0xFF; p[1] = v >> 8; }

static void emu_prepare_read(uint16_t cmd) {
	uint8_t d[6] = {0};
	E.resp_valid = true;
	switch (cmd) {
	case LTC_RDCVA: case LTC_RDCVB: case LTC_RDCVC: case LTC_RDCVD: case LTC_RDCVE: case LTC_RDCVF: {
		int g = cmd == LTC_RDCVA ? 0 : cmd == LTC_RDCVB ? 1 : cmd == LTC_RDCVC ? 2 :
				cmd == LTC_RDCVD ? 3 : cmd == LTC_RDCVE ? 4 : 5;
		for (int j = 0;j < 3;j++) put16(d + 2 * j, E.cv[g * 3 + j]);
	} break;
	case LTC_RDAUXA: for (int j = 0;j < 3;j++) put16(d + 2 * j, E.aux[j]); break;
	case LTC_RDAUXB: for (int j = 0;j < 3;j++) put16(d + 2 * j, E.aux[3 + j]); break;
	case LTC_RDAUXC: for (int j = 0;j < 3;j++) put16(d + 2 * j, E.aux[6 + j]); break;
	case LTC_RDAUXD: for (int j = 0;j < 3;j++) put16(d + 2 * j, E.aux[9 + j]); break;
	case LTC_RDSTATA: for (int j = 0;j < 3;j++) put16(d + 2 * j, E.stat[j]); break;
	case LTC_RDCFGA:
		// As on the real chip: bits 7..3 read back the logic level of GPIO1..5
		// (0 if the pull-down is on or the pin is low), not the written value.
		memcpy(d, E.cfga, 6);
		d[0] &= 0x07;
		for (int i = 0;i < 5;i++) {
			if ((E.cfga[0] & (0x08 << i)) && E.gpio[i] > 1.5f) d[0] |= 0x08 << i;
		}
		d[0] |= 0x02; // DTEN reads 1
		break;
	case LTC_RDCFGB:
		memcpy(d, E.cfgb, 6);
		d[0] &= 0xF0;
		for (int i = 0;i < 4;i++) {
			if ((E.cfgb[0] & (0x01 << i)) && E.gpio[5 + i] > 1.5f) d[0] |= 0x01 << i;
		}
		break;
	default: E.resp_valid = false; return;
	}
	memcpy(E.resp, d, 6);
	uint16_t pec = calc_pec(6, d);
	E.resp[6] = pec >> 8; E.resp[7] = pec & 0xFF;

	if (E.corrupt_next_read > 0) {
		E.corrupt_next_read--;
		if (E.corrupt_next_read == 0) {
			E.resp[2] ^= 0x10;
		}
	}
}

static uint16_t volts_raw(float v) {
	if (v < 0) v = 0;
	return (uint16_t)lroundf(v * 1e4f);
}

static void emu_exec(uint16_t cmd, const uint8_t *frame, int len) {
	uint16_t md_mask = 0x0180;

	if (cmd == LTC_WRCFGA || cmd == LTC_WRCFGB) {
		if (len != 12) { printf("FAIL: write frame len %d\n", len); exit(1); }
		uint16_t pec = calc_pec(6, frame + 4);
		if (pec != (((uint16_t)frame[10] << 8) | frame[11])) { E.bad_data_pec++; return; }
		memcpy(cmd == LTC_WRCFGA ? E.cfga : E.cfgb, frame + 4, 6);
		return;
	}

	if (cmd == LTC_MUTE) { E.muted = true; return; }
	if (cmd == LTC_UNMUTE) { E.muted = false; return; }
	if (cmd == LTC_CLRCELL) { for (int i = 0;i < 18;i++) E.cv[i] = 0xFFFF; return; }

	if ((cmd & ~(md_mask | 0x0010 | 0x0007)) == 0x0260) { // ADCV
		bool dcp = cmd & 0x0010;
		if (E.muted) E.adcv_muted++;
		else if (dcp) E.adcv_unmuted_dcp++;
		else E.adcv_other++;
		E.last_adcv_dcp_saw_dsc = false;
		for (int i = 0;i < 18;i++) {
			float v = E.cell[i];
			if (emu_dcc(i) && !E.muted && dcp) {
				v -= 0.020f; // IR drop in the sense harness while discharging
				E.last_adcv_dcp_saw_dsc = true;
			}
			E.cv[i] = volts_raw(v);
		}
		E.busy_polls = 2;
		return;
	}

	if ((cmd & ~(md_mask | 0x0040 | 0x0010 | 0x0007)) == 0x0228) { // ADOW
		bool pup = cmd & 0x0040;
		int n = E.n_cells_wired;
		for (int i = 0;i < 18;i++) {
			float v = E.cell[i];
			if (E.open_wire == 0 && i == 0 && pup) v = 0.0f;
			if (E.open_wire >= 1 && E.open_wire < n && i == E.open_wire && pup) v -= 1.0f;
			if (E.open_wire == n && i == n - 1 && !pup) v = 0.0f;
			E.cv[i] = volts_raw(v);
		}
		E.busy_polls = 2;
		return;
	}

	if ((cmd & ~(md_mask | 0x0060)) == 0x0207) { // CVST
		for (int i = 0;i < 18;i++) E.cv[i] = 0x9555;
		E.busy_polls = 2;
		return;
	}

	if ((cmd & ~(md_mask | 0x0007)) == 0x0460) { // ADAX
		for (int i = 0;i < 5;i++) E.aux[i] = volts_raw(E.gpio[i]);
		E.aux[5] = volts_raw(E.ref2);
		for (int i = 5;i < 9;i++) E.aux[i + 1] = volts_raw(E.gpio[i]);
		E.busy_polls = 2;
		return;
	}

	if ((cmd & ~(md_mask | 0x0007)) == 0x0468) { // ADSTAT
		float sum = 0;
		for (int i = 0;i < 18;i++) sum += E.cell[i];
		E.stat[0] = (uint16_t)lroundf(sum / 30.0f * 1e4f);
		E.stat[1] = (uint16_t)lroundf((E.temp + 276.0f) * 7.6e-3f / 1e-4f);
		E.stat[2] = 50000;
		E.busy_polls = 2;
		return;
	}
}

esp_err_t gpio_set_level(int pin, uint32_t level) {
	if (pin != PIN_LTC_CS) return 0;

	if (!level && !E.cs_low) {
		E.cs_low = true;
		E.rx_len = 0;
		E.resp_valid = false;
		E.is_pladc = false;
	} else if (level && E.cs_low) {
		E.cs_low = false;
		if (E.rx_len >= 4) {
			E.frames++;
			uint16_t cmd = ((uint16_t)E.rx[0] << 8) | E.rx[1];
			uint16_t pec = calc_pec(2, E.rx);
			if (pec != (((uint16_t)E.rx[2] << 8) | E.rx[3])) {
				E.bad_cmd_pec++;
			} else {
				emu_exec(cmd, E.rx, E.rx_len);
			}
		}
	}
	return 0;
}

esp_err_t spi_device_polling_transmit(spi_device_handle_t d, spi_transaction_t *t) {
	if (!E.cs_low) { printf("FAIL: SPI transfer with CS high\n"); exit(1); }
	int n = t->length / 8;
	const uint8_t *tx = t->tx_buffer;
	uint8_t *rx = t->rx_buffer;

	for (int i = 0;i < n;i++) {
		uint8_t out = 0xFF;
		int pos = E.rx_len;

		if (pos >= 4 && E.is_pladc) {
			if (E.busy_polls > 0) { E.busy_polls--; out = 0x00; } else { out = 0xFF; }
		} else if (pos >= 4 && E.resp_valid && pos - 4 < 8) {
			out = E.resp[pos - 4];
		}

		if (E.disconnected) out = 0xFF;
		if (rx) rx[i] = out;

		if (!tx) { printf("FAIL: NULL tx buffer\n"); exit(1); }
		if (E.rx_len < (int)sizeof(E.rx)) E.rx[E.rx_len++] = tx[i];

		if (E.rx_len == 4) {
			uint16_t cmd = ((uint16_t)E.rx[0] << 8) | E.rx[1];
			if (calc_pec(2, E.rx) == (((uint16_t)E.rx[2] << 8) | E.rx[3])) {
				if (cmd == LTC_PLADC) E.is_pladc = true;
				else emu_prepare_read(cmd);
			}
		}
	}
	return 0;
}

// ------------------------------------------------------------------
// Tests
// ------------------------------------------------------------------
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static void emu_reset(int cells) {
	memset(&E, 0, sizeof(E));
	E.ref2 = 3.0f;
	E.temp = 31.5f;
	E.open_wire = -1;
	E.n_cells_wired = cells;
	for (int i = 0;i < 18;i++) {
		// C(cells+1..18) tied to the top cell -> 0 V on unused channels
		E.cell[i] = i < cells ? 3.600f + 0.01f * i : 0.0f;
	}
	for (int i = 0;i < 9;i++) E.gpio[i] = 0.5008f; // 10k NTC at 25C with 49.9k pull-up
	E.gpio[7] = 1.5000f; // current amp at zero
}

int main(void) {
	// Known PEC vectors from the LTC681x datasheets
	uint8_t wrcfga[2] = {0x00, 0x01};
	uint8_t rdcva[2] = {0x00, 0x04};
	CHECK(calc_pec(2, wrcfga) == 0x3D6E, "PEC WRCFGA = %04X", calc_pec(2, wrcfga));
	CHECK(calc_pec(2, rdcva) == 0x07C2, "PEC RDCVA = %04X", calc_pec(2, rdcva));

	emu_reset(14);
	ltc_init();

	// --- Start and config readback
	bool ok = ltc_start();
	CHECK(ok, "ltc_start");
	CHECK(E.cfga[0] == 0xFC, "CFGA0 = %02X (GPIO1-5 pull-downs off + REFON)", E.cfga[0]);
	CHECK(E.cfgb[0] == 0x0F, "CFGB0 = %02X (GPIO6-9 pull-downs off)", E.cfgb[0]);
	CHECK((E.cfga[5] & 0xF0) == 0, "DCTO must be 0");
	CHECK(E.bad_cmd_pec == 0 && E.bad_data_pec == 0, "emulator saw bad PEC: %d %d", E.bad_cmd_pec, E.bad_data_pec);
	CHECK(!E.muted, "left muted after cycle");

	ltc_data_t d;
	ltc_get_data(&d);
	for (int i = 0;i < 14;i++) {
		CHECK(fabsf(d.v_cell[i] - E.cell[i]) < 0.00015f, "cell %d = %.4f expected %.4f", i, d.v_cell[i], E.cell[i]);
	}
	for (int i = 14;i < 18;i++) CHECK(d.v_cell[i] == 0.0f, "unused cell %d = %.4f", i, d.v_cell[i]);
	CHECK(fabsf(d.v_gpio[0] - 0.5008f) < 0.0002f && fabsf(d.v_gpio[6] - 0.5008f) < 0.0002f, "gpio1/7");
	CHECK(fabsf(d.v_gpio[7] - 1.5f) < 0.0002f, "gpio8 = %.4f", d.v_gpio[7]);
	CHECK(fabsf(d.v_ref2 - 3.0f) < 0.0002f, "ref2 = %.4f", d.v_ref2);
	float sum = 0; for (int i = 0;i < 18;i++) sum += E.cell[i];
	CHECK(fabsf(d.v_sum - sum) < 0.01f, "v_sum = %.3f expected %.3f", d.v_sum, sum);
	CHECK(fabsf(d.temp_ic - 31.5f) < 0.1f, "temp_ic = %.2f", d.temp_ic);
	CHECK(ltc_data_fresh(1000), "data should be fresh");

	// --- Balancing: bit mapping, mute, measurement with discharge active
	ltc_feed_discharge_watchdog();
	ltc_set_discharge(2, true);
	ltc_set_discharge(11, true);
	ltc_set_discharge(13, true);
	int muted_before = E.adcv_muted, dcp_before = E.adcv_unmuted_dcp;
	CHECK(measure_cycle(), "cycle with balancing");
	CHECK(E.cfga[4] == 0x04, "CFGA4 = %02X (DCC3)", E.cfga[4]);
	CHECK((E.cfga[5] & 0x0F) == 0x08, "CFGA5 = %02X (DCC12)", E.cfga[5]);
	CHECK(E.cfgb[0] == (0x0F | 0x20), "CFGB0 = %02X (DCC14 + GPIO6-9)", E.cfgb[0]);
	CHECK(E.adcv_unmuted_dcp == dcp_before + 1, "one ADCV with discharge");
	CHECK(E.adcv_muted == muted_before + 1, "one muted ADCV");
	CHECK(E.last_adcv_dcp_saw_dsc == false, "last ADCV must be muted");
	CHECK(!E.muted, "unmuted after cycle");
	ltc_get_data(&d);
	CHECK(fabsf(d.v_cell[2] - E.cell[2]) < 0.00015f, "muted cell 3 = %.4f", d.v_cell[2]);
	CHECK(fabsf(d.v_cell_bal[2] - (E.cell[2] - 0.020f)) < 0.00015f, "cell 3 while balancing = %.4f", d.v_cell_bal[2]);
	CHECK(fabsf(d.v_cell_bal[3] - E.cell[3]) < 0.00015f, "non-balanced cell 4 = %.4f", d.v_cell_bal[3]);
	CHECK(ltc_get_discharge(2) && ltc_get_discharge(11) && ltc_get_discharge(13) && !ltc_get_discharge(0), "get_discharge");

	// --- No discharge -> no unmuted conversion
	ltc_clear_discharge();
	dcp_before = E.adcv_unmuted_dcp;
	measure_cycle();
	CHECK(E.adcv_unmuted_dcp == dcp_before, "no DCP conversion without balancing");
	CHECK(E.cfga[4] == 0 && (E.cfga[5] & 0x0F) == 0 && E.cfgb[0] == 0x0F, "all DCC off");

	// --- Minimum voltage lock-out
	E.cell[5] = 2.90f;
	measure_cycle(); // Update measured voltage first
	ltc_feed_discharge_watchdog();
	ltc_set_discharge(5, true);
	measure_cycle();
	CHECK(!ltc_get_discharge(5) && !(E.cfga[4] & (1 << 5)), "must not discharge a cell below LTC_DSC_MIN_V");
	E.cell[5] = 3.65f;
	measure_cycle();
	measure_cycle();
	CHECK(ltc_get_discharge(5) && (E.cfga[4] & (1 << 5)), "discharge allowed again above LTC_DSC_MIN_V");

	// --- Watchdog
	g_time_us += 3500000;
	measure_cycle();
	CHECK(!ltc_get_discharge(5) && E.cfga[4] == 0, "watchdog must release discharge");
	ltc_feed_discharge_watchdog();
	measure_cycle();
	CHECK(!ltc_get_discharge(5), "request must stay cleared after watchdog");

	// --- DCC17/18 mapping
	emu_reset(18);
	for (int i = 0;i < 18;i++) E.cell[i] = 3.7f;
	measure_cycle();
	ltc_feed_discharge_watchdog();
	ltc_set_discharge(12, true);
	ltc_set_discharge(15, true);
	ltc_set_discharge(16, true);
	ltc_set_discharge(17, true);
	measure_cycle();
	CHECK(E.cfgb[0] == (0x0F | 0x10 | 0x80), "CFGB0 = %02X (DCC13, DCC16)", E.cfgb[0]);
	CHECK(E.cfgb[1] == 0x03, "CFGB1 = %02X (DCC17, DCC18)", E.cfgb[1]);
	ltc_clear_discharge();
	measure_cycle();

	// --- Self test and CLRCELL
	emu_reset(14);
	measure_cycle();
	CHECK(ltc_self_test(), "self test");
	for (int i = 0;i < 18;i++) CHECK(E.cv[i] == 0xFFFF, "CLRCELL after self test, cv[%d] = %04X", i, E.cv[i]);
	measure_cycle();
	ltc_get_data(&d);
	CHECK(fabsf(d.v_cell[0] - E.cell[0]) < 0.00015f, "normal data after self test");

	// --- Open wire
	bool open[19];
	CHECK(ltc_open_wire_check(14, open) == 0, "no open wires");
	int tests[] = {0, 1, 5, 13, 14};
	for (unsigned t = 0;t < sizeof(tests) / sizeof(tests[0]);t++) {
		E.open_wire = tests[t];
		int n = ltc_open_wire_check(14, open);
		CHECK(n == 1 && open[tests[t]], "open wire C%d not detected (n = %d)", tests[t], n);
	}
	E.open_wire = -1;

	// --- PEC error on one read: group rejected, cycle flagged, old data kept
	ltc_get_data(&d);
	uint32_t errs = d.pec_errors;
	float old = d.v_cell[0];
	E.cell[0] = 3.9f;
	E.corrupt_next_read = 1; // First read of the cycle is RDCVA of the muted ADCV
	CHECK(!measure_cycle(), "corrupted read must fail the cycle");
	ltc_get_data(&d);
	CHECK(d.pec_errors == errs + 1, "pec error counted");
	CHECK(fabsf(d.v_cell[0] - old) < 0.00015f, "corrupted group must not be used (%.4f)", d.v_cell[0]);
	CHECK(measure_cycle(), "next cycle ok");
	ltc_get_data(&d);
	CHECK(fabsf(d.v_cell[0] - 3.9f) < 0.00015f && d.err_streak == 0, "recovered");

	// --- Disconnected chip
	E.disconnected = true;
	CHECK(!measure_cycle(), "disconnected cycle must fail");
	g_time_us += 1200000;
	CHECK(!ltc_data_fresh(1000), "data must go stale");
	ltc_stop();
	CHECK(!ltc_start(), "start must fail when disconnected");
	E.disconnected = false;
	CHECK(ltc_start(), "start after reconnect");

	// --- Start-up must not depend on the GPIO levels (regression: the config
	// readback check compared GPIO1..5 bits, which read back pin levels, so
	// fitted NTCs made every ltc_start fail)
	ltc_stop();
	for (int i = 0;i < 9;i++) E.gpio[i] = 2.95f; // inputs open, pulled up to VREF2
	CHECK(ltc_start(), "start with GPIO inputs high");
	ltc_stop();
	for (int i = 0;i < 9;i++) E.gpio[i] = 0.5f; // NTCs fitted
	CHECK(ltc_start(), "start with NTCs pulling GPIO inputs low");
	ltc_stop();
	E.gpio[0] = 0.5f; E.gpio[1] = 2.95f; E.gpio[2] = 0.0f; E.gpio[3] = 3.3f; E.gpio[4] = 0.5f;
	CHECK(ltc_start(), "start with mixed GPIO levels");
	for (int i = 0;i < 9;i++) E.gpio[i] = 0.5008f;
	E.gpio[7] = 1.5f;

	// --- Stop releases everything
	ltc_feed_discharge_watchdog();
	ltc_set_discharge(3, true);
	measure_cycle();
	ltc_stop();
	CHECK(E.cfga[4] == 0 && !ltc_is_running(), "stop");
	CHECK(E.cfga[0] == 0xF8, "reference off after stop");

	CHECK(E.bad_cmd_pec == 0 && E.bad_data_pec == 0, "emulator saw bad PEC: %d %d", E.bad_cmd_pec, E.bad_data_pec);

	printf("%s (%d failures, %d frames)\n", fails ? "FAILED" : "ALL TESTS PASSED", fails, E.frames);
	return fails ? 1 : 0;
}
