#ifndef MOCK_ESP_H
#define MOCK_ESP_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
typedef int esp_err_t;
typedef int BaseType_t;
typedef uint32_t TickType_t;
typedef void* SemaphoreHandle_t;
typedef void* TaskHandle_t;
typedef int gpio_num_t;
#define BIT64(n) (1ULL << (n))
#define portMAX_DELAY 0xFFFFFFFF
#define pdMS_TO_TICKS(ms) ((TickType_t)(ms))
#define tskNO_AFFINITY 0x7FFFFFFF
typedef enum { SPI1_HOST, SPI2_HOST, SPI3_HOST } spi_host_device_t;
#define SPI_DMA_DISABLED 0
typedef enum { GPIO_MODE_OUTPUT = 2, GPIO_MODE_INPUT = 1 } gpio_mode_t;
typedef enum { GPIO_PULLUP_DISABLE = 0, GPIO_PULLUP_ENABLE } gpio_pullup_t;
typedef enum { GPIO_PULLDOWN_DISABLE = 0, GPIO_PULLDOWN_ENABLE } gpio_pulldown_t;
typedef enum { GPIO_INTR_DISABLE = 0 } gpio_int_type_t;
typedef enum { GPIO_PULLUP_ONLY = 0 } gpio_pull_mode_t;
typedef struct { uint64_t pin_bit_mask; gpio_mode_t mode; gpio_pullup_t pull_up_en; gpio_pulldown_t pull_down_en; gpio_int_type_t intr_type; } gpio_config_t;
typedef struct { int mosi_io_num, miso_io_num, sclk_io_num, quadwp_io_num, quadhd_io_num, max_transfer_sz; } spi_bus_config_t;
typedef struct { int mode; int clock_speed_hz; int spics_io_num; int queue_size; } spi_device_interface_config_t;
typedef struct { size_t length; const void *tx_buffer; void *rx_buffer; } spi_transaction_t;
typedef void* spi_device_handle_t;
esp_err_t gpio_config(const gpio_config_t *c);
esp_err_t gpio_set_level(int pin, uint32_t level);
esp_err_t gpio_set_pull_mode(int pin, gpio_pull_mode_t m);
esp_err_t spi_bus_initialize(spi_host_device_t h, const spi_bus_config_t *c, int dma);
esp_err_t spi_bus_add_device(spi_host_device_t h, const spi_device_interface_config_t *c, spi_device_handle_t *d);
esp_err_t spi_device_polling_transmit(spi_device_handle_t d, spi_transaction_t *t);
int64_t esp_timer_get_time(void);
void esp_rom_delay_us(uint32_t us);
void vTaskDelay(TickType_t t);
SemaphoreHandle_t xSemaphoreCreateMutex(void);
BaseType_t xSemaphoreTake(SemaphoreHandle_t s, TickType_t t);
BaseType_t xSemaphoreGive(SemaphoreHandle_t s);
BaseType_t xTaskCreatePinnedToCore(void (*f)(void*), const char *n, uint32_t st, void *a, int prio, TaskHandle_t *h, int core);
#endif
