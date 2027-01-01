/**
 *
 * @copyright Copyright 2021 Espressif Systems (Shanghai) Co., Ltd.
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *               http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */
#pragma once

#include "driver/gpio.h"
#include "esp_idf_version.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "esp_codec_dev_os.h"

/**
 * @brief LC-S3-WiFi-1.54TFT I2C GPIO defineation
 *
 * One ES8311 codec serves both the microphone (ADC) and the speaker (DAC).
 */
#define FUNC_I2C_EN     (1)
#define I2C_NUM         (0)
#define I2C_CLK         (100000)
#define GPIO_I2C_SCL    (GPIO_NUM_6)
#define GPIO_I2C_SDA    (GPIO_NUM_7)

/**
 * @brief LC-S3-WiFi-1.54TFT has no SD card
 *
 */
#define FUNC_SDMMC_EN   (0)
#define FUNC_SDSPI_EN   (0)

/**
 * @brief LC-S3-WiFi-1.54TFT I2S GPIO defineation
 *
 */
#define FUNC_I2S_EN         (1)
#define I2S_NUM             (0)
#define GPIO_I2S_LRCK       (GPIO_NUM_2)
#define GPIO_I2S_MCLK       (GPIO_NUM_5)
#define GPIO_I2S_SCLK       (GPIO_NUM_4)
#define GPIO_I2S_SDIN       (GPIO_NUM_3)
#define GPIO_I2S_DOUT       (GPIO_NUM_1)

#define RECORD_VOLUME   (30.0)
/**
 * @brief player configurations
 *
 * esp_codec_dev maps 0..100 to -50..0 dB. The fixed-gain amplifier on this board
 * needs more than the 50 other boards use, but distorts slightly at 100 (0 dB),
 * so 90 (-5 dB) is the loudest clean setting.
 */
#define PLAYER_VOLUME   (90)

/**
 * @brief LC-S3-WiFi-1.54TFT speaker PA power control IO (active high)
 *
 */
#define FUNC_PWR_CTRL       (1)
#define GPIO_PWR_CTRL       (GPIO_NUM_8)
#define GPIO_PWR_ON_LEVEL   (1)

/**
 * @brief LC-S3-WiFi-1.54TFT LCD (ST7789, 240x240, SPI) definitions
 *
 * Same wiring as the upstream XiaoZhi board profile. The panel needs colour
 * inversion and no mirroring or offset.
 */
#define FUNC_LCD_EN         (1)
#define LCD_SPI_CLOCK_HZ    (40 * 1000 * 1000)
#define GPIO_LCD_MOSI       (GPIO_NUM_15)
#define GPIO_LCD_SCLK       (GPIO_NUM_14)
#define GPIO_LCD_CS         (GPIO_NUM_13)
#define GPIO_LCD_DC         (GPIO_NUM_10)
#define GPIO_LCD_RST        (GPIO_NUM_16)
#define GPIO_LCD_BACKLIGHT  (GPIO_NUM_21)
#define LCD_H_RES           (240)
#define LCD_V_RES           (240)

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 3, 0)

#define I2S_CONFIG_DEFAULT(sample_rate, channel_fmt, bits_per_chan) { \
        .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(sample_rate), \
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(bits_per_chan, channel_fmt), \
        .gpio_cfg = { \
            .mclk = GPIO_I2S_MCLK, \
            .bclk = GPIO_I2S_SCLK, \
            .ws   = GPIO_I2S_LRCK, \
            .dout = GPIO_I2S_DOUT, \
            .din  = GPIO_I2S_SDIN, \
        }, \
    }
#endif
