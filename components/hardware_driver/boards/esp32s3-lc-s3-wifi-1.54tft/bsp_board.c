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

#include "string.h"
#include "bsp_board.h"
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 3, 0)
#include "driver/i2s_std.h"
#include "driver/i2c_master.h"
#else
#error "LC-S3-WiFi-1.54TFT board support needs ESP-IDF v5.3 or newer"
#endif
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_codec_dev_defaults.h"

#define ADC_I2S_CHANNEL 2

/* Frames of mono audio converted to stereo per esp_codec_dev_write() call */
#define BSP_PLAY_CHUNK_FRAMES 256

/* Board audio configuration */
#define BSP_BOARD_SAMPLE_RATE      16000
#define BSP_BOARD_CHANNEL_FORMAT   2
#define BSP_BOARD_BITS_PER_CHAN    16

static const char *TAG = "board";

static i2s_chan_handle_t                tx_handle = NULL;        // I2S tx channel handler
static i2s_chan_handle_t                rx_handle = NULL;        // I2S rx channel handler

static audio_codec_data_if_t *codec_data_if = NULL;
static audio_codec_ctrl_if_t *codec_ctrl_if = NULL;
static audio_codec_gpio_if_t *codec_gpio_if = NULL;
static audio_codec_if_t *codec_if = NULL;
static esp_codec_dev_handle_t codec_dev = NULL;

static i2c_master_bus_handle_t i2c_bus_handle = NULL;
static uint32_t i2c_bus_clk_speed = 0;

esp_err_t bsp_i2c_init(i2c_port_t i2c_num, uint32_t clk_speed)
{
    i2c_bus_clk_speed = clk_speed;
    i2c_master_bus_config_t i2c_cfg = {
        .i2c_port = i2c_num,
        .scl_io_num = GPIO_I2C_SCL,
        .sda_io_num = GPIO_I2C_SDA,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    return i2c_new_master_bus(&i2c_cfg, &i2c_bus_handle);
}

static audio_codec_i2c_cfg_t bsp_codec_i2c_cfg(uint8_t addr)
{
    audio_codec_i2c_cfg_t i2c_cfg = {
        .addr = addr,
        .clock_speed_hz = i2c_bus_clk_speed,
        .bus_handle = i2c_bus_handle,
    };
    return i2c_cfg;
}

esp_err_t bsp_audio_set_play_vol(int volume)
{
    if (!codec_dev) {
        ESP_LOGE(TAG, "DAC codec init fail");
        return ESP_FAIL;
    }
    esp_codec_dev_set_out_vol(codec_dev, volume);
    return ESP_OK;
}

esp_err_t bsp_audio_get_play_vol(int *volume)
{
    if (!codec_dev) {
        ESP_LOGE(TAG, "DAC codec init fail");
        return ESP_FAIL;
    }
    esp_codec_dev_get_out_vol(codec_dev, volume);
    return ESP_OK;
}

static esp_err_t bsp_i2s_init(int i2s_num, uint32_t sample_rate, int channel_format, int bits_per_chan)
{
    i2s_slot_mode_t channel_fmt = I2S_SLOT_MODE_STEREO;
    if (channel_format != 2) {
        ESP_LOGW(TAG, "Unable to configure channel_format %d, reset to 2", channel_format);
        channel_format = 2;
    }

    if (bits_per_chan != 16) {
        ESP_LOGW(TAG, "Unable to configure bits_per_chan %d, reset to 16 ", bits_per_chan);
        bits_per_chan = 16;
    }

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(i2s_num, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true;
    esp_err_t ret = i2s_new_channel(&chan_cfg, &tx_handle, &rx_handle);
    if (ret != ESP_OK) {
        return ret;
    }
    i2s_std_config_t std_cfg = I2S_CONFIG_DEFAULT(sample_rate, channel_fmt, bits_per_chan);
    ret |= i2s_channel_init_std_mode(tx_handle, &std_cfg);
    ret |= i2s_channel_init_std_mode(rx_handle, &std_cfg);
    ret |= i2s_channel_enable(tx_handle);
    ret |= i2s_channel_enable(rx_handle);
    return ret;
}

static esp_err_t bsp_codec_init(int adc_sample_rate, int dac_sample_rate, int dac_channel_format, int dac_bits_per_chan)
{
    (void) adc_sample_rate; // record and play share one device, opened with the dac_* settings

    // Do initialize of related interface: data_if, ctrl_if and gpio_if
    audio_codec_i2s_cfg_t i2s_cfg = {
        .port = I2S_NUM,
        .rx_handle = rx_handle,
        .tx_handle = tx_handle,
    };
    codec_data_if = audio_codec_new_i2s_data(&i2s_cfg);

    audio_codec_i2c_cfg_t i2c_cfg = bsp_codec_i2c_cfg(ES8311_CODEC_DEFAULT_ADDR);
    codec_ctrl_if = audio_codec_new_i2c_ctrl(&i2c_cfg);
    codec_gpio_if = audio_codec_new_gpio();
    // The single ES8311 does both ADC (mic) and DAC (speaker)
    es8311_codec_cfg_t es8311_cfg = {
        .codec_mode = ESP_CODEC_DEV_WORK_MODE_BOTH,
        .ctrl_if = codec_ctrl_if,
        .gpio_if = codec_gpio_if,
        .pa_pin = GPIO_PWR_CTRL,
        .use_mclk = true,
    };
    codec_if = es8311_codec_new(&es8311_cfg);
    // New codec device
    esp_codec_dev_cfg_t dev_cfg = {
        .codec_if = codec_if,
        .data_if = codec_data_if,
        .dev_type = ESP_CODEC_DEV_TYPE_IN_OUT,
    };
    codec_dev = esp_codec_dev_new(&dev_cfg);

    esp_codec_dev_sample_info_t fs = {
        .bits_per_sample = dac_bits_per_chan,
        .sample_rate = dac_sample_rate,
        .channel = dac_channel_format,
    };
    esp_err_t ret = esp_codec_dev_open(codec_dev, &fs);
    if (ret != ESP_OK) {
        return ret;
    }
    // Volume and gain can only be set on an open device: esp_codec_dev rejects
    // them before open() and then applies its stored value 0 (-96 dB) instead.
    ret = esp_codec_dev_set_out_vol(codec_dev, PLAYER_VOLUME);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Setting output volume failed: %s", esp_err_to_name(ret));
    }
    ret = esp_codec_dev_set_in_gain(codec_dev, RECORD_VOLUME);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Setting record gain failed: %s", esp_err_to_name(ret));
    }
    return ESP_OK;
}

esp_err_t bsp_audio_play(const int16_t* data, int length, TickType_t ticks_to_wait)
{
    if (!codec_dev) {
        return ESP_FAIL;
    }
    // The codec is opened with two channels (mic + playback reference), so every
    // mono sample has to be duplicated into both slots of a frame. Written as-is,
    // the DAC picks up every second sample and plays at double speed.
    static int16_t stereo[BSP_PLAY_CHUNK_FRAMES * 2];
    int frames = length / sizeof(int16_t);
    for (int i = 0; i < frames; i += BSP_PLAY_CHUNK_FRAMES) {
        int n = frames - i < BSP_PLAY_CHUNK_FRAMES ? frames - i : BSP_PLAY_CHUNK_FRAMES;
        for (int j = 0; j < n; j++) {
            stereo[2 * j] = data[i + j];
            stereo[2 * j + 1] = data[i + j];
        }
        esp_err_t ret = esp_codec_dev_write(codec_dev, stereo, n * 2 * sizeof(int16_t));
        if (ret != ESP_OK) {
            return ret;
        }
    }
    return ESP_OK;
}

esp_err_t bsp_get_feed_data(bool is_get_raw_channel, int16_t *buffer, int buffer_len)
{
    if (!codec_dev) {
        return ESP_FAIL;
    }
    return esp_codec_dev_read(codec_dev, (void *)buffer, buffer_len);
}

int bsp_get_feed_channel(void)
{
    return ADC_I2S_CHANNEL;
}

char* bsp_get_input_format(void)
{
    return "MR";
}

esp_err_t bsp_board_init(void)
{
    /*!< Initialize I2C bus, used for audio codec*/
    esp_err_t ret = bsp_i2c_init(I2C_NUM, I2C_CLK);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = bsp_i2s_init(I2S_NUM, BSP_BOARD_SAMPLE_RATE, BSP_BOARD_CHANNEL_FORMAT, BSP_BOARD_BITS_PER_CHAN);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2S init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    // Because record and play use the same i2s.
    ret = bsp_codec_init(BSP_BOARD_SAMPLE_RATE, BSP_BOARD_SAMPLE_RATE, BSP_BOARD_CHANNEL_FORMAT, BSP_BOARD_BITS_PER_CHAN);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "ES8311 init failed, no answer on I2C (SDA %d / SCL %d): %s", GPIO_I2C_SDA, GPIO_I2C_SCL, esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "ES8311 ready (I2C SDA %d / SCL %d, I2S%d MCLK %d BCLK %d WS %d DIN %d DOUT %d, PA %d)",
             GPIO_I2C_SDA, GPIO_I2C_SCL, I2S_NUM, GPIO_I2S_MCLK, GPIO_I2S_SCLK, GPIO_I2S_LRCK, GPIO_I2S_SDIN, GPIO_I2S_DOUT, GPIO_PWR_CTRL);
    return ESP_OK;
}

void bsp_get_player_format(int *channels, int *sample_rate, int *bits_per_sample)
{
    if (channels) {
        *channels = BSP_BOARD_CHANNEL_FORMAT;
    }
    if (sample_rate) {
        *sample_rate = BSP_BOARD_SAMPLE_RATE;
    }
    if (bits_per_sample) {
        *bits_per_sample = BSP_BOARD_BITS_PER_CHAN;
    }
}

esp_err_t bsp_sdcard_init(char *mount_point, size_t max_files)
{
    ESP_LOGE(TAG, "SDMMC and SDSPI not supported on this board!");
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t bsp_sdcard_deinit(char *mount_point)
{
    return ESP_ERR_NOT_SUPPORTED;
}
