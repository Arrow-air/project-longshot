/*
	Project Longshot BMS - VESC Express hardware source
	ESP32-S3-WROOM-1-N16R8 + LTC6813-1

	Structure follows hwconf/trampa/bms_rb (Copyright 2023 Benjamin Vedder):
	this file provides low-level LispBM extensions, the BMS logic runs as a
	LispBM script (longshot_bms.lisp) uploaded from VESC Tool.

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

#include "hw_longshot_bms.h"
#include "main.h"
#include "lispif.h"
#include "lispbm.h"
#include "commands.h"
#include "adc.h"
#include "driver/gpio.h"

#include <math.h>
#include <string.h>

// The driver is compiled as part of this translation unit so that it sees the
// board macros above and needs no change to main/CMakeLists.txt SRCS.
#include "ltc6813.c"

// Data older than this is treated as missing
#define DATA_MAX_AGE_MS				1000

// Private variables
static int m_cells = HW_CELLS_DEFAULT;
static float m_curr_ofs = 0.0;
static const int m_ntc_gpios[HW_NTC_NUM] = HW_NTC_GPIOS;

// ------------------------------------------------------------------
// Helpers
// ------------------------------------------------------------------

/*
 * NTC temperature from a divider with the pull-up to VREF2. An open sensor
 * reads -50 degC and a shorted one 150 degC, so both block charging through
 * the t_charge_min / t_charge_max checks, and a short also blocks balancing.
 */
static float ntc_temp(float v, float vref) {
	if (vref < 2.5f || vref > 3.5f) {
		vref = 3.0f;
	}

	if (v > 0.98f * vref) {
		return -50.0f;
	}

	float r = HW_NTC_R_PULLUP * v / (vref - v);

	if (r < 50.0f) {
		return 150.0f;
	}

	return 1.0f / ((logf(r / HW_NTC_R25) / HW_NTC_BETA) + (1.0f / 298.15f)) - 273.15f;
}

static float get_current(const ltc_data_t *d) {
#if HW_CURR_GPIO > 0
	float i = (d->v_gpio[HW_CURR_GPIO - 1] - HW_CURR_V_ZERO - m_curr_ofs) / HW_CURR_V_PER_A;
#if HW_CURR_INVERT
	i = -i;
#endif
	return i;
#else
	(void)d;
	return 0.0f;
#endif
}

static float get_vchg(void) {
#if HW_HAS_VCHG
	return adc_get_voltage(HW_VCHG_ADC_CH) * (HW_VCHG_R_TOP + HW_VCHG_R_BOT) / HW_VCHG_R_BOT;
#else
	return 0.0f;
#endif
}

static void set_chg(bool on) {
#if PIN_CHG_EN >= 0
	gpio_set_level(PIN_CHG_EN, on ? 1 : 0);
#else
	(void)on;
#endif
}

static void set_led(bool on) {
#if PIN_LED >= 0
	gpio_set_level(PIN_LED, on ? 1 : 0);
#else
	(void)on;
#endif
}

static lbm_value float_list(const float *vals, int n) {
	lbm_value list = ENC_SYM_NIL;
	for (int i = n - 1;i >= 0;i--) {
		list = lbm_cons(lbm_enc_float(vals[i]), list);
	}
	return list;
}

// ------------------------------------------------------------------
// Extensions: hardware
// ------------------------------------------------------------------

// (bms-init) -> t if the LTC6813 answered, nil otherwise
static lbm_value ext_bms_init(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;
	set_chg(false);
	bool ok = ltc_start();
	set_led(ok);
	return ok ? ENC_SYM_TRUE : ENC_SYM_NIL;
}

// (bms-sleep) -> release everything before deep sleep
static lbm_value ext_bms_sleep(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;
	set_chg(false);
	ltc_stop();
	set_led(false);
	return ENC_SYM_TRUE;
}

// (bms-set-cells n)
static lbm_value ext_set_cells(lbm_value *args, lbm_uint argn) {
	LBM_CHECK_ARGN_NUMBER(1);
	int cells = lbm_dec_as_i32(args[0]);

	if (cells < 2 || cells > LTC_MAX_CELLS) {
		lbm_set_error_reason("Cell count must be 2 to 18");
		return ENC_SYM_TERROR;
	}

	// Release balancing on channels that are no longer used
	for (int i = cells;i < LTC_MAX_CELLS;i++) {
		ltc_set_discharge(i, false);
	}

	m_cells = cells;
	return ENC_SYM_TRUE;
}

// (bms-get-cells)
static lbm_value ext_get_cells(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;
	return lbm_enc_i(m_cells);
}

/*
 * (bms-get-vcells) -> list of cell voltages measured with balancing muted,
 * or nil if there is no recent valid measurement. Calling this also feeds the
 * balancing watchdog: if the script stops calling it, balancing is released
 * after LTC_DSC_WATCHDOG_MS.
 */
static lbm_value ext_get_vcells(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;

	if (!ltc_data_fresh(DATA_MAX_AGE_MS)) {
		return ENC_SYM_NIL;
	}

	ltc_feed_discharge_watchdog();

	ltc_data_t d;
	ltc_get_data(&d);
	return float_list(d.v_cell, m_cells);
}

// (bms-get-vcells-bal) -> cell voltages measured while balancing (diagnostic)
static lbm_value ext_get_vcells_bal(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;

	if (!ltc_data_fresh(DATA_MAX_AGE_MS)) {
		return ENC_SYM_NIL;
	}

	ltc_data_t d;
	ltc_get_data(&d);
	return float_list(d.v_cell_bal, m_cells);
}

// (bms-get-temps) -> list of NTC temperatures
static lbm_value ext_get_temps(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;

	if (!ltc_data_fresh(DATA_MAX_AGE_MS)) {
		return ENC_SYM_NIL;
	}

	ltc_data_t d;
	ltc_get_data(&d);

	float t[HW_NTC_NUM];
	for (int i = 0;i < HW_NTC_NUM;i++) {
		t[i] = ntc_temp(d.v_gpio[m_ntc_gpios[i] - 1], d.v_ref2);
	}

	return float_list(t, HW_NTC_NUM);
}

// (bms-get-temp-ic) -> LTC6813 die temperature
static lbm_value ext_get_temp_ic(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;
	ltc_data_t d;
	ltc_get_data(&d);
	return lbm_enc_float(d.temp_ic);
}

// (bms-get-vgpio) -> raw LTC6813 GPIO1..9 voltages followed by REF2
static lbm_value ext_get_vgpio(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;
	ltc_data_t d;
	ltc_get_data(&d);

	float v[LTC_NUM_GPIO + 1];
	memcpy(v, d.v_gpio, sizeof(d.v_gpio));
	v[LTC_NUM_GPIO] = d.v_ref2;
	return float_list(v, LTC_NUM_GPIO + 1);
}

// (bms-get-vsum) -> sum of all 18 channels from the LTC6813 status group
static lbm_value ext_get_vsum(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;
	ltc_data_t d;
	ltc_get_data(&d);
	return lbm_enc_float(d.v_sum);
}

// (bms-get-current) -> pack current [A], positive = discharge, 0 without sensor
static lbm_value ext_get_current(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;
	ltc_data_t d;
	ltc_get_data(&d);
	return lbm_enc_float(get_current(&d));
}

// (bms-get-current-raw) -> amplifier voltage minus offset, used for zeroing
static lbm_value ext_get_current_raw(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;
#if HW_CURR_GPIO > 0
	ltc_data_t d;
	ltc_get_data(&d);
	return lbm_enc_float(d.v_gpio[HW_CURR_GPIO - 1] - HW_CURR_V_ZERO);
#else
	return lbm_enc_float(0.0);
#endif
}

// (bms-set-current-offset volts) / (bms-get-current-offset)
static lbm_value ext_set_current_offset(lbm_value *args, lbm_uint argn) {
	LBM_CHECK_ARGN_NUMBER(1);
	m_curr_ofs = lbm_dec_as_float(args[0]);
	return ENC_SYM_TRUE;
}

static lbm_value ext_get_current_offset(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;
	return lbm_enc_float(m_curr_ofs);
}

// (bms-has-current-sensor) -> t or nil
static lbm_value ext_has_current_sensor(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;
	return HW_CURR_GPIO > 0 ? ENC_SYM_TRUE : ENC_SYM_NIL;
}

// (bms-get-vchg) -> charge port voltage, 0 if not fitted
static lbm_value ext_get_vchg(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;
	return lbm_enc_float(get_vchg());
}

// (bms-has-vchg) -> t or nil
static lbm_value ext_has_vchg(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;
	return HW_HAS_VCHG ? ENC_SYM_TRUE : ENC_SYM_NIL;
}

// (bms-set-chg 0/1)
static lbm_value ext_set_chg(lbm_value *args, lbm_uint argn) {
	LBM_CHECK_ARGN_NUMBER(1);
	set_chg(lbm_dec_as_i32(args[0]) != 0);
	return ENC_SYM_TRUE;
}

// (bms-set-led 0/1)
static lbm_value ext_set_led(lbm_value *args, lbm_uint argn) {
	LBM_CHECK_ARGN_NUMBER(1);
	set_led(lbm_dec_as_i32(args[0]) != 0);
	return ENC_SYM_TRUE;
}

// (bms-set-bal cell 0/1) -> request balancing on a cell (0-based)
static lbm_value ext_set_bal(lbm_value *args, lbm_uint argn) {
	LBM_CHECK_ARGN_NUMBER(2);

	int ch = lbm_dec_as_i32(args[0]);
	int state = lbm_dec_as_i32(args[1]);

	if (ch < 0 || ch >= m_cells || !ltc_is_running()) {
		return ENC_SYM_NIL;
	}

	ltc_set_discharge(ch, state != 0);
	return ENC_SYM_TRUE;
}

// (bms-get-bal cell) -> 1 if balancing is actually applied on the cell
static lbm_value ext_get_bal(lbm_value *args, lbm_uint argn) {
	LBM_CHECK_ARGN_NUMBER(1);

	int ch = lbm_dec_as_i32(args[0]);

	if (ch < 0 || ch >= m_cells) {
		return ENC_SYM_NIL;
	}

	return lbm_enc_i(ltc_get_discharge(ch) ? 1 : 0);
}

// (bms-self-test) -> t if the LTC6813 cell ADC self test passes
static lbm_value ext_self_test(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;
	return ltc_self_test() ? ENC_SYM_TRUE : ENC_SYM_NIL;
}

/*
 * (bms-open-wire) -> list of open sense wires as C-numbers (C0 = pack minus),
 * empty list if all wires are connected, -1 on a communication failure.
 */
static lbm_value ext_open_wire(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;

	bool open[LTC_MAX_CELLS + 1];
	int res = ltc_open_wire_check(m_cells, open);

	if (res < 0) {
		return lbm_enc_i(-1);
	}

	lbm_value list = ENC_SYM_NIL;
	for (int i = m_cells;i >= 0;i--) {
		if (open[i]) {
			list = lbm_cons(lbm_enc_i(i), list);
		}
	}

	return list;
}

// (bms-ltc-stats) -> (cycles pec-errors error-streak)
static lbm_value ext_ltc_stats(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;
	ltc_data_t d;
	ltc_get_data(&d);

	lbm_value list = ENC_SYM_NIL;
	list = lbm_cons(lbm_enc_u32(d.err_streak), list);
	list = lbm_cons(lbm_enc_u32(d.pec_errors), list);
	list = lbm_cons(lbm_enc_u32(d.cycles), list);
	return list;
}

// ------------------------------------------------------------------
// Extensions: configuration (same parameter names as BMS RB)
// ------------------------------------------------------------------

typedef struct {
	lbm_uint balance_mode;
	lbm_uint max_bal_ch;
	lbm_uint dist_bal;
	lbm_uint vc_balance_start;
	lbm_uint vc_balance_end;
	lbm_uint vc_charge_start;
	lbm_uint vc_charge_end;
	lbm_uint vc_charge_min;
	lbm_uint vc_balance_min;
	lbm_uint balance_max_current;
	lbm_uint min_current_ah_wh_cnt;
	lbm_uint min_current_sleep;
	lbm_uint t_charge_max;
	lbm_uint i_measure_mode;
	lbm_uint sleep_timeout_reset_ms;
	lbm_uint min_charge_current;
	lbm_uint max_charge_current;
	lbm_uint soc_filter_const;
	lbm_uint t_bal_lim_start;
	lbm_uint t_bal_lim_end;
	lbm_uint t_charge_min;
	lbm_uint t_charge_mon_en;
} cfg_syms_t;

static cfg_syms_t syms = {0};

static bool get_add_symbol(char *name, lbm_uint *id) {
	if (!lbm_get_symbol_by_name(name, id)) {
		if (!lbm_add_symbol_const(name, id)) {
			return false;
		}
	}

	return true;
}

static bool sym_is(lbm_uint sym, lbm_uint *comp, char *name) {
	if (*comp == 0) {
		get_add_symbol(name, comp);
	}

	return *comp == sym;
}

static lbm_value get_or_set_float(bool set, float *val, lbm_value *lbm_val) {
	if (set) {
		*val = lbm_dec_as_float(*lbm_val);
		return ENC_SYM_TRUE;
	} else {
		return lbm_enc_float(*val);
	}
}

static lbm_value get_or_set_i(bool set, int *val, lbm_value *lbm_val) {
	if (set) {
		*val = lbm_dec_as_i32(*lbm_val);
		return ENC_SYM_TRUE;
	} else {
		return lbm_enc_i(*val);
	}
}

static lbm_value get_or_set_bool(bool set, bool *val, lbm_value *lbm_val) {
	if (set) {
		*val = lbm_dec_as_i32(*lbm_val);
		return ENC_SYM_TRUE;
	} else {
		return lbm_enc_i(*val);
	}
}

#define F_PARAM(n)		else if (sym_is(name, &syms.n, #n)) { res = get_or_set_float(set, &cfg->n, &set_arg); }
#define I_PARAM(n)		else if (sym_is(name, &syms.n, #n)) { res = get_or_set_i(set, &cfg->n, &set_arg); }
#define B_PARAM(n)		else if (sym_is(name, &syms.n, #n)) { res = get_or_set_bool(set, &cfg->n, &set_arg); }
#define E_PARAM(n, t)	else if (sym_is(name, &syms.n, #n)) { int tmp = cfg->n; res = get_or_set_i(set, &tmp, &set_arg); cfg->n = (t)tmp; }

static lbm_value bms_get_set_param(bool set, lbm_value *args, lbm_uint argn) {
	lbm_value res = ENC_SYM_EERROR;

	lbm_value set_arg = 0;
	if (set && argn >= 1) {
		set_arg = args[argn - 1];
		argn--;

		if (!lbm_is_number(set_arg)) {
			lbm_set_error_reason((char*)lbm_error_str_no_number);
			return ENC_SYM_EERROR;
		}
	}

	if (argn != 1 && argn != 2) {
		return res;
	}

	if (lbm_type_of(args[0]) != LBM_TYPE_SYMBOL) {
		return res;
	}

	lbm_uint name = lbm_dec_sym(args[0]);
	main_config_t *cfg = (main_config_t*)&backup.config;

	if (0) {}
	E_PARAM(balance_mode, BMS_BALANCE_MODE)
	I_PARAM(max_bal_ch)
	B_PARAM(dist_bal)
	F_PARAM(vc_balance_start)
	F_PARAM(vc_balance_end)
	F_PARAM(vc_charge_start)
	F_PARAM(vc_charge_end)
	F_PARAM(vc_charge_min)
	F_PARAM(vc_balance_min)
	F_PARAM(balance_max_current)
	F_PARAM(min_current_ah_wh_cnt)
	F_PARAM(min_current_sleep)
	F_PARAM(t_charge_max)
	E_PARAM(i_measure_mode, I_MEASURE_MODE)
	I_PARAM(sleep_timeout_reset_ms)
	F_PARAM(min_charge_current)
	F_PARAM(max_charge_current)
	F_PARAM(soc_filter_const)
	F_PARAM(t_bal_lim_start)
	F_PARAM(t_bal_lim_end)
	F_PARAM(t_charge_min)
	B_PARAM(t_charge_mon_en)

	return res;
}

static lbm_value ext_bms_get_param(lbm_value *args, lbm_uint argn) {
	return bms_get_set_param(false, args, argn);
}

static lbm_value ext_bms_set_param(lbm_value *args, lbm_uint argn) {
	return bms_get_set_param(true, args, argn);
}

static lbm_value ext_bms_store_cfg(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;
	main_store_backup_data();
	return ENC_SYM_TRUE;
}

// ------------------------------------------------------------------
// Init
// ------------------------------------------------------------------

static void load_extensions(bool main_found) {
	if (main_found) {
		return;
	}

	memset(&syms, 0, sizeof(syms));

	// Hardware
	lbm_add_extension("bms-init", ext_bms_init);
	lbm_add_extension("bms-sleep", ext_bms_sleep);
	lbm_add_extension("bms-set-cells", ext_set_cells);
	lbm_add_extension("bms-get-cells", ext_get_cells);
	lbm_add_extension("bms-get-vcells", ext_get_vcells);
	lbm_add_extension("bms-get-vcells-bal", ext_get_vcells_bal);
	lbm_add_extension("bms-get-temps", ext_get_temps);
	lbm_add_extension("bms-get-temp-ic", ext_get_temp_ic);
	lbm_add_extension("bms-get-vgpio", ext_get_vgpio);
	lbm_add_extension("bms-get-vsum", ext_get_vsum);
	lbm_add_extension("bms-get-current", ext_get_current);
	lbm_add_extension("bms-get-current-raw", ext_get_current_raw);
	lbm_add_extension("bms-set-current-offset", ext_set_current_offset);
	lbm_add_extension("bms-get-current-offset", ext_get_current_offset);
	lbm_add_extension("bms-has-current-sensor", ext_has_current_sensor);
	lbm_add_extension("bms-get-vchg", ext_get_vchg);
	lbm_add_extension("bms-has-vchg", ext_has_vchg);
	lbm_add_extension("bms-set-chg", ext_set_chg);
	lbm_add_extension("bms-set-led", ext_set_led);
	lbm_add_extension("bms-set-bal", ext_set_bal);
	lbm_add_extension("bms-get-bal", ext_get_bal);
	lbm_add_extension("bms-self-test", ext_self_test);
	lbm_add_extension("bms-open-wire", ext_open_wire);
	lbm_add_extension("bms-ltc-stats", ext_ltc_stats);

	// Configuration
	lbm_add_extension("bms-get-param", ext_bms_get_param);
	lbm_add_extension("bms-set-param", ext_bms_set_param);
	lbm_add_extension("bms-store-cfg", ext_bms_store_cfg);
}

void hw_init(void) {
#if PIN_CHG_EN >= 0 || PIN_LED >= 0
	gpio_config_t io = {0};
	io.mode = GPIO_MODE_OUTPUT;
	io.pull_up_en = GPIO_PULLUP_DISABLE;
	io.pull_down_en = GPIO_PULLDOWN_DISABLE;
	io.intr_type = GPIO_INTR_DISABLE;

#if PIN_CHG_EN >= 0
	io.pin_bit_mask = BIT64(PIN_CHG_EN);
	gpio_config(&io);
	gpio_set_level(PIN_CHG_EN, 0);
#endif

#if PIN_LED >= 0
	io.pin_bit_mask = BIT64(PIN_LED);
	gpio_config(&io);
	gpio_set_level(PIN_LED, 0);
#endif
#endif

	ltc_init();
	lispif_add_ext_load_callback(load_extensions);
}
