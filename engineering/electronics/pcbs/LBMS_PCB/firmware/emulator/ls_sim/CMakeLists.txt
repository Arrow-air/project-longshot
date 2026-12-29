idf_component_register(SRCS "ls_sim.c" INCLUDE_DIRS "." REQUIRES driver esp_timer fatfs WHOLE_ARCHIVE)
foreach(f gpio_get_level gpio_set_level adc_get_voltage spi_device_transmit
          spi_device_polling_transmit spi_device_acquire_bus spi_device_release_bus
          esp_vfs_fat_sdspi_mount comm_can_transmit_sid)
  target_link_options(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=${f}")
endforeach()
