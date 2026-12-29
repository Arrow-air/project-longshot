/* Emulator only. ls_app.c includes this when LS_SIM is defined: the LTC6813
 * data comes from the pack model instead of the SPI driver. */
#pragma once
void ls_sim_ltc(ltc_data_t *d);
/* There is no LispBM script in the emulator: charging is always allowed. */
#define ltc_get_data(d) (ls_sim_ltc(d),ls.allow=true,ls.allow_us=esp_timer_get_time())
#define ltc_data_fresh(age) ((void)(age),true)
