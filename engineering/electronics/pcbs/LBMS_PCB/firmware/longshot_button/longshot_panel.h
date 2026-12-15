#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

/* Rev 36 / FP154-D4. Single power-manager task with exclusive access to
 * GPIO38 and detached SPI drivers. Never call from the 2 ms button timer. */
typedef enum { LS_PANEL_COLD, LS_PANEL_PARKED, LS_PANEL_READY,
               LS_PANEL_FAULT } ls_panel_state;
struct ls_panel_idle {
    bool spi_released; /* finish transfers, detach SPI and own all CS pins */
    bool sd_stopped;   /* writes complete, card idle and unmounted */
    bool can_stopped;  /* transceiver powered down and I/O parked */
    bool epd_done;     /* refresh finished, required sleep commands sent */
};
ls_panel_state longshot_panel_state(void);
/* Cold boot, before other users take the bus. Requires an idle rail. */
esp_err_t longshot_panel_init(void);
/* Enables the rail and latches all LEDs off. Leaves EPD_RST low. */
esp_err_t longshot_panel_wake(void);
/* Bit 0 = D705, bit 3 = D708. Bus must be in exclusive GPIO mode. */
esp_err_t longshot_panel_leds(uint8_t mask);
/* Sleep is a request to shut down the entire shared peripheral domain. */
esp_err_t longshot_panel_sleep(struct ls_panel_idle idle);
/* Explicit recovery after a GPIO failure, once all users are quiescent. */
esp_err_t longshot_panel_recover(struct ls_panel_idle idle);
