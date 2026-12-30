#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "led_strip.h"
#include "driver/i2c_master.h"
#include <string.h>
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_io_i2c.h"
#include "faces.h"
#include "esp_adc/adc_oneshot.h"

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

static uint8_t fb[128 * 64 / 8];   // 1024 bytes, one bit per pixel

static bool get_px(const uint8_t *img, int w, int x, int y)
{
    return img[(y / 8) * w + x] & (1 << (y % 8));
}

static void set_px(uint8_t *img, int w, int x, int y)
{
    img[(y / 8) * w + x] |= (1 << (y % 8));
}

static uint8_t big[64 * 64 / 8];   // 512 bytes

static void scale2x(const uint8_t *src)    // 32x32 in, 64x64 out into big[]
{
    memset(big, 0, sizeof(big));
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++)
            if (get_px(src, 32, x / 2, y / 2))
                set_px(big, 64, x, y);
}

static const uint8_t *const faces[] = { face_happy, face_thirsty, face_sad };

static void show_face(esp_lcd_panel_handle_t panel, const uint8_t *face)
{
    scale2x(face);
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel, 32, 0, 96, 64, big));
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

    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = GPIO_NUM_8,
        .scl_io_num = GPIO_NUM_9,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus));

    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        if (i2c_master_probe(bus, addr, 100) == ESP_OK) {
            ESP_LOGI(TAG, "found device at 0x%02X", addr);
        }
    }

        esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_panel_io_i2c_config_t io_cfg = {
        .dev_addr = 0x3C,
        .scl_speed_hz = 400000,
        .control_phase_bytes = 1,
        .dc_bit_offset = 6,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(bus, &io_cfg, &io));

    esp_lcd_panel_handle_t panel = NULL;
    esp_lcd_panel_dev_config_t panel_cfg = {
        .bits_per_pixel = 1,
        .reset_gpio_num = -1,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_ssd1306(io, &panel_cfg, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, true, true));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));

        memset(fb, 0x00, sizeof(fb));
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel, 0, 0, 128, 64, fb));              // clear
    int face_idx = 0;
    show_face(panel, faces[face_idx]);
            

    adc_oneshot_unit_handle_t adc1;
    adc_oneshot_unit_init_cfg_t adc_init = { .unit_id = ADC_UNIT_1 };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&adc_init, &adc1));

    adc_unit_t soil_unit;
    adc_channel_t soil_chan;
    ESP_ERROR_CHECK(adc_oneshot_io_to_channel(4, &soil_unit, &soil_chan));

    adc_oneshot_chan_cfg_t adc_cfg = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .atten = ADC_ATTEN_DB_12,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1, soil_chan, &adc_cfg));
    int ticks = 0;

    //
  int last = 1;
  int count = 0;
  bool led_on = false;
  while (1) {
      int level = gpio_get_level(BUTTON_GPIO);
      if (last == 1 && level == 0) {
        led_on = !led_on;
        set_led(led_on);
        face_idx = (face_idx + 1) % 3;
        show_face(panel, faces[face_idx]);
        vTaskDelay(pdMS_TO_TICKS(50));
        count++;
        ESP_LOGI(TAG, "press #%d face=%d", count, face_idx);
      }
      last = level;
      if (++ticks >= 100) {
          ticks = 0;
          int raw;
          ESP_ERROR_CHECK(adc_oneshot_read(adc1, soil_chan, &raw));
          ESP_LOGI("soil", "raw=%d", raw);
      }
      vTaskDelay(pdMS_TO_TICKS(10));
  }
}
