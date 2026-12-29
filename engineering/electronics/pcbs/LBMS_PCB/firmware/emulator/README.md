# Board model for QEMU

`ls_sim` is an ESP-IDF component. It replaces GPIO reads, ADC, SPI, card and CAN transmit by a model of the board, so the real application image can run in Espressif's QEMU 9.2.2: 14 cells, key presses, latch, precharge into 4.7 mF with a 15 W load, a 40 A flight load, a generator and a charger on the auxiliary input. The time line stands at the top of ls_sim.c.

```sh
idf.py -B build_sim -DHW_NAME="Longshot BMS PCB" -DEXTRA_COMPONENT_DIRS=<this folder> \
  "-DCMAKE_C_FLAGS=-DCONF_BLE_MODE=0 -DLS_QEMU -DLS_SIM" build
```

Three more things are needed: UART console and FreeRTOS trace facility enabled in the sdkconfig, `adc_hw_calibration()` in ESP-IDF returning at once (QEMU has no ADC, [idf_qemu.diff](idf_qemu.diff) does that and only for builds with `LS_QEMU`), and QEMU with `-m 32M -global driver=ssi_psram,property=is_octal,value=true`. QEMU itself crashes at start in most attempts with this configuration, repeat until it boots.

[run.txt](run.txt) is the log of five runs. They differ by a define in the compiler flags:

| Run | Define | Shows |
|---|---|---|
| 1 | none | the normal time line |
| 2 | `LS_SIM_HANG` | the supervisor task stands still, the watchdog restarts the chip |
| 3 | `LS_SIM_SHORT` | starts into a shorted output |
| 4 | `LS_SIM_RESTART` | restart of the controller with a charger attached after key OFF |
| 5 | `LS_SIM_GATE` | dead gate driver: the latch goes on, the main switch stays open |

QEMU does not raise the interrupt of the hardware timer watchdog. Run 2 therefore needs `ESP_TASK_WDT_USE_ESP_TIMER`. The option has no prompt, so change its default to `y` in `components/esp_system/Kconfig` for this build and put it back afterwards. All other runs, and the delivered images, use the hardware timer. Add `-global driver=timer.esp32s3.timg,property=wdt_disable,value=true` for them.

The log shows order and timing of the outputs. It says nothing about the real peripherals. No script is loaded in it, so the model gives the charge permission.
