#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "led_strip.h"

#define BUTTON_GPIO GPIO_NUM_5
static const char *TAG = "btn";
#define LED_GPIO 48


static led_strip_handle_t led_strip;


static void configure_led(void)
{
  led_strip_config_t strip_config = {
    .strip_gpio_num = LED_GPIO,
    .max_leds =  1,
  };
  led_strip_rmt_config_t rmt_config = {
    .resolution_hz = 10 * 1000 * 1000,
    .flags.with_dma =  false,
  };
  ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip));
  led_strip_clear(led_strip);
}

static void set_led(bool on)
{
  if (on) {
    led_strip_set_pixel(led_strip, 0, 16, 16, 16);
    led_strip_refresh(led_strip);
  } else {
    led_strip_clear(led_strip);
  }
}

void app_main(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << BUTTON_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&cfg);
    configure_led();

  int last = 1;
  int count = 0;
  bool led_on = false;
  while (1) {
      int level = gpio_get_level(BUTTON_GPIO);
      if (last == 1 && level == 0) {
          led_on = !led_on;
          set_led(led_on);
          vTaskDelay(pdMS_TO_TICKS(50));
          count++;
          ESP_LOGI(TAG, "press #%d", count);
      }
      last = level;
      vTaskDelay(pdMS_TO_TICKS(10));
  }
}
