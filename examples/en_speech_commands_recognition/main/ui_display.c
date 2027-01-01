/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#include "ui_display.h"

#if CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD

#include "driver/gpio.h"
#include "driver/spi_common.h"
#include "esp_check.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_st7789.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "bsp_board.h"

static const char *TAG = "ui_display";

/* The panel sits on SPI3. The board header stays free of SPI driver includes, so it is named here. */
#define LCD_SPI_HOST SPI3_HOST

esp_err_t ui_display_init(void)
{
    esp_err_t ret = ESP_OK;
    esp_lcd_panel_io_handle_t panel_io = NULL;
    esp_lcd_panel_handle_t panel = NULL;

    /* Same wiring and settings as the upstream XiaoZhi board profile for this panel */
    spi_bus_config_t bus_cfg = {
        .mosi_io_num = GPIO_LCD_MOSI,
        .miso_io_num = GPIO_NUM_NC,
        .sclk_io_num = GPIO_LCD_SCLK,
        .quadwp_io_num = GPIO_NUM_NC,
        .quadhd_io_num = GPIO_NUM_NC,
        .max_transfer_sz = LCD_H_RES * LCD_V_RES * sizeof(uint16_t),
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(LCD_SPI_HOST, &bus_cfg, SPI_DMA_CH_AUTO), TAG,
                        "SPI bus init failed");

    esp_lcd_panel_io_spi_config_t io_cfg = {
        .cs_gpio_num = GPIO_LCD_CS,
        .dc_gpio_num = GPIO_LCD_DC,
        .spi_mode = 0,
        .pclk_hz = LCD_SPI_CLOCK_HZ,
        .trans_queue_depth = 10,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    ESP_GOTO_ON_ERROR(esp_lcd_new_panel_io_spi(LCD_SPI_HOST, &io_cfg, &panel_io), err, TAG, "panel IO init failed");

    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = GPIO_LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    ESP_GOTO_ON_ERROR(esp_lcd_new_panel_st7789(panel_io, &panel_cfg, &panel), err, TAG, "ST7789 init failed");
    ESP_GOTO_ON_ERROR(esp_lcd_panel_reset(panel), err, TAG, "panel reset failed");
    ESP_GOTO_ON_ERROR(esp_lcd_panel_init(panel), err, TAG, "panel init failed");
    ESP_GOTO_ON_ERROR(esp_lcd_panel_invert_color(panel, true), err, TAG, "colour inversion failed");
    ESP_GOTO_ON_ERROR(esp_lcd_panel_disp_on_off(panel, true), err, TAG, "display on failed");

    /* Backlight, active high */
    gpio_config_t bl_cfg = {
        .pin_bit_mask = 1ULL << GPIO_LCD_BACKLIGHT,
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_GOTO_ON_ERROR(gpio_config(&bl_cfg), err, TAG, "backlight GPIO init failed");
    ESP_GOTO_ON_ERROR(gpio_set_level(GPIO_LCD_BACKLIGHT, 1), err, TAG, "backlight on failed");

    /* One LVGL task below the audio tasks (priority 5), pinned to core 0 */
    lvgl_port_cfg_t port_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    port_cfg.task_priority = 4;
    port_cfg.task_stack = 8192;
    port_cfg.task_affinity = 0;
    ESP_GOTO_ON_ERROR(lvgl_port_init(&port_cfg), err, TAG, "LVGL port init failed");

    /* Two partial buffers of 40 lines (19.2 KB each) in DMA-capable memory. The panel reads
       big-endian RGB565 and LVGL writes little-endian, so the port swaps the bytes. */
    lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = panel_io,
        .panel_handle = panel,
        .buffer_size = LCD_H_RES * 40,
        .double_buffer = true,
        .hres = LCD_H_RES,
        .vres = LCD_V_RES,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .flags = {
            .buff_dma = 1,
            .swap_bytes = 1,
        },
    };
    ESP_GOTO_ON_FALSE(lvgl_port_add_disp(&disp_cfg) != NULL, ESP_FAIL, err, TAG, "LVGL display add failed");

    ESP_LOGI(TAG, "LCD ready (%dx%d ST7789, SPI%d at %d MHz: MOSI %d SCLK %d CS %d DC %d RST %d, backlight %d)",
             LCD_H_RES, LCD_V_RES, LCD_SPI_HOST, LCD_SPI_CLOCK_HZ / 1000000, GPIO_LCD_MOSI, GPIO_LCD_SCLK,
             GPIO_LCD_CS, GPIO_LCD_DC, GPIO_LCD_RST, GPIO_LCD_BACKLIGHT);
    return ESP_OK;

err:
    if (panel) {
        esp_lcd_panel_del(panel);
    }
    if (panel_io) {
        esp_lcd_panel_io_del(panel_io);
    }
    spi_bus_free(LCD_SPI_HOST);
    return ret;
}

#endif /* CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD */
