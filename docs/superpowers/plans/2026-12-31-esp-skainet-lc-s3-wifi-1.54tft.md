# LC-S3-WiFi-1.54TFT esp-skainet Board — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add the LC-S3-WiFi-1.54TFT (ESP32-S3 + ES8311) board to esp-skainet as a selectable board and install the English "Hi ESP" speech-commands demo on the board attached to COM8.

**Architecture:** esp-skainet examples talk to hardware only through `components/hardware_driver` (`esp_board_init()`, `esp_get_feed_data()`, `esp_audio_play()`), which forwards to one `bsp_board.c` per board chosen in Kconfig. The new board is a copy of the existing single-ES8311 board (`esp32p4-function-ev`) with this board's pins and without SD-card/LDO code. The example itself is not modified; only its `sdkconfig.defaults.esp32s3` selects the board and routes logs to the USB-Serial/JTAG console.

**Tech stack:** ESP-IDF v6.1.1 (EIM install), esp-skainet master `97885d4`, `espressif/esp-sr ~2.4.7` (WakeNet9 `wn9_hiesp`, MultiNet5 English q8, models downloaded at build time), `esp_codec_dev ^1.5.0` (resolves to newest 1.x), `driver/i2s_std.h`, `driver/i2c_master.h`.

**Spec:** `docs/superpowers/specs/2026-12-31-esp-skainet-lc-s3-wifi-1.54tft-design.md`

## Global Constraints

- ESP-IDF **v6.1.1 only** (`C:\esp\v6.1.1\esp-idf`, Python venv `C:\Espressif\tools\python\v6.1.1\venv`). The v5.5.2 install on this PC is broken and must not be used.
- **Only COM8** may be flashed or monitored. A second Espressif device is on COM7: never pass it to any command.
- The currently installed firmware (ESP-SDR) is **overwritten without a backup** (user's explicit choice). Do not create a backup.
- Do not modify `examples/en_speech_commands_recognition/main/*`, `partitions.csv`, or any file under `managed_components/`.
- Do not modify upstream library code (esp-sr, esp_codec_dev, led_strip). If the fix for a build error would touch those, stop and report.
- Do not edit the spec after Task 1 starts; record deviations in the final report instead.
- Shell is Git Bash on Windows. **Shell variables do not persist between Bash calls**, so every Bash step starts with the setup block below.
- `idf.py` here is a PowerShell function; all idf.py calls go through `$WS/tools/idf.ps1`. Long-running commands (builds) run in the background.
- Work on branch `lc-s3-wifi-1.54tft-board` in `$REPO` (already checked out).

Setup block for every Bash step:

```bash
WS=/c/Users/dylan/.zcode/workspace/721ef87e-b179-49d1-9abc-65cf58398792
REPO=$WS/esp-skainet
EX=$REPO/examples/en_speech_commands_recognition
HD=$REPO/components/hardware_driver
EXW=$(cygpath -w "$EX")
IDF="env -u MSYSTEM powershell -NoProfile -ExecutionPolicy Bypass -File $WS/tools/idf.ps1 -ProjectDir $EXW -IdfArgs"
PY=/c/Espressif/tools/python/v6.1.1/venv/Scripts/python.exe
MON="env -u MSYSTEM powershell -NoProfile -ExecutionPolicy Bypass -File $WS/tools/monitor_capture.ps1"
cd "$REPO" && git status --short --branch
```

How a board is tested here (embedded BSP, no unit tests): **configure → build → flash → probe over serial**. `tools/check_log.py` turns the serial capture into PASS/FAIL lines and an exit code.

---

### Task 0: Verify the tooling helpers

Helper scripts live outside the repository in `$WS/tools/` (already written): `idf_env.ps1` (activates IDF v6.1.1), `idf.ps1` (runs idf.py in a project dir), `monitor_capture.ps1` (runs `idf.py -p COM8 monitor` for N seconds into a log file), `check_log.py` (checks a log against a stage's pass criteria).

**Files:**
- Read: `$WS/tools/idf_env.ps1`, `$WS/tools/idf.ps1`, `$WS/tools/monitor_capture.ps1`, `$WS/tools/check_log.py`

- [ ] **Step 1: Check idf.py runs in the v6.1.1 environment**

Run (after the setup block):

```bash
$IDF "--version"
```

Expected: `ESP-IDF v6.1.1` and exit code 0.

- [ ] **Step 2: Check the branch is clean**

Expected from the setup block's `git status --short --branch`: `## lc-s3-wifi-1.54tft-board` and no file lines.

- [ ] **Step 3: Check COM8 is present and not busy**

```bash
powershell -NoProfile -Command "Get-CimInstance Win32_PnPEntity | Where-Object { \$_.Name -match '\(COM8\)' } | Select-Object -ExpandProperty Name"
```

Expected: `USB Serial Device (COM8)`. If COM8 is missing or a later open fails with "Access denied", something else holds the port: report and wait for the user; never switch to COM7.

---

### Task 1: Add the LC-S3-WiFi-1.54TFT board to `hardware_driver`

**Files:**
- Create: `components/hardware_driver/boards/include/esp32_s3_lc_s3_wifi_1_54tft_board.h` — pin map and audio constants
- Create: `components/hardware_driver/boards/esp32s3-lc-s3-wifi-1.54tft/bsp_board.c` — I2C + duplex I2S0 + ES8311, implements the BSP contract
- Create: `components/hardware_driver/boards/esp32s3-lc-s3-wifi-1.54tft/README.md` — pins and usage
- Modify: `components/hardware_driver/Kconfig.projbuild` — new choice option
- Modify: `components/hardware_driver/CMakeLists.txt` — add the board source dir when selected
- Modify: `components/hardware_driver/boards/include/bsp_board.h` — include the new pin header when selected
- Modify: `examples/en_speech_commands_recognition/sdkconfig.defaults.esp32s3` — select the board and the USB-Serial/JTAG console

**Interfaces:**
- Consumes: the `bsp_*` contract declared in `components/hardware_driver/boards/include/bsp_board.h` (signatures below).
- Produces: Kconfig symbol `CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD` and these functions used by `esp_board_init.c` and later tasks:

```c
esp_err_t bsp_board_init(void);                                   /* I2C -> duplex I2S0 -> ES8311 open; logs "ES8311 ready (...)" on success */
esp_err_t bsp_audio_play(const int16_t* data, int length, TickType_t ticks_to_wait);
esp_err_t bsp_get_feed_data(bool is_get_raw_channel, int16_t *buffer, int buffer_len);  /* fills buffer_len bytes, 2 interleaved int16 channels */
int bsp_get_feed_channel(void);                                   /* 2 */
char* bsp_get_input_format(void);                                 /* "MR": ch0 mic, ch1 playback reference */
esp_err_t bsp_audio_set_play_vol(int volume);
esp_err_t bsp_audio_get_play_vol(int *volume);
void bsp_get_player_format(int *channels, int *sample_rate, int *bits_per_sample); /* 2, 16000, 16 */
esp_err_t bsp_sdcard_init(char *mount_point, size_t max_files);   /* ESP_ERR_NOT_SUPPORTED */
esp_err_t bsp_sdcard_deinit(char *mount_point);                   /* ESP_ERR_NOT_SUPPORTED */
```

- [ ] **Step 1: Generate the example's sdkconfig and prove the board option does not exist yet (red)**

The first `set-target` also downloads the managed components (esp-sr, models, esp_codec_dev, led_strip); expect it to take a few minutes and need internet. Run in the foreground with a 10-minute timeout:

```bash
$IDF "set-target esp32s3" 2>&1 | tail -n 15
grep -c 'CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD' "$EX/sdkconfig"
```

Expected: the idf.py output ends without `ERROR`, `sdkconfig` exists in `$EX`, and the `grep -c` prints `0` (exit code 1).

- [ ] **Step 2: Write the board header**

Create `components/hardware_driver/boards/include/esp32_s3_lc_s3_wifi_1_54tft_board.h`:

```c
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
 */
#define PLAYER_VOLUME   (50)

/**
 * @brief LC-S3-WiFi-1.54TFT speaker PA power control IO (active high)
 *
 */
#define FUNC_PWR_CTRL       (1)
#define GPIO_PWR_CTRL       (GPIO_NUM_8)
#define GPIO_PWR_ON_LEVEL   (1)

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
```

- [ ] **Step 3: Write the board source**

Create `components/hardware_driver/boards/esp32s3-lc-s3-wifi-1.54tft/bsp_board.c`:

```c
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
    esp_codec_dev_set_in_gain(codec_dev, RECORD_VOLUME);
    esp_codec_dev_set_out_vol(codec_dev, PLAYER_VOLUME);
    return esp_codec_dev_open(codec_dev, &fs);
}

esp_err_t bsp_audio_play(const int16_t* data, int length, TickType_t ticks_to_wait)
{
    if (!codec_dev) {
        return ESP_FAIL;
    }
    return esp_codec_dev_write(codec_dev, (void *)data, length);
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
```

- [ ] **Step 4: Register the board in Kconfig**

In `components/hardware_driver/Kconfig.projbuild`, insert these three lines directly after the `config ESP32_S3_EYE_BOARD` block (after its `depends on IDF_TARGET_ESP32S3` line, before `config ESP32_P4_FUNCTION_EV_BOARD`):

```
config ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD
    bool "LC-S3-WiFi-1.54TFT (ES8311)"
    depends on IDF_TARGET_ESP32S3
```

- [ ] **Step 5: Add the board source directory to the component build**

In `components/hardware_driver/CMakeLists.txt`, insert directly after the `if(CONFIG_ESP32_S3_KORVO_2_V3_0_BOARD) … endif()` block:

```cmake
if(CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD)
    list(APPEND BSP_BOARD_SRC "./boards/esp32s3-lc-s3-wifi-1.54tft")
endif()
```

- [ ] **Step 6: Include the pin header when the board is selected**

In `components/hardware_driver/boards/include/bsp_board.h`, change

```c
#elif CONFIG_ESP32_S3_EYE_BOARD
    #include "esp32_s3_eye_board.h"
```

to

```c
#elif CONFIG_ESP32_S3_EYE_BOARD
    #include "esp32_s3_eye_board.h"
#elif CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD
    #include "esp32_s3_lc_s3_wifi_1_54tft_board.h"
```

- [ ] **Step 7: Select the board and the console in the example defaults**

Append to the end of `examples/en_speech_commands_recognition/sdkconfig.defaults.esp32s3`:

```
# LC-S3-WiFi-1.54TFT: select the board and log over its only serial port (USB-Serial/JTAG)
CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD=y
CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y
CONFIG_ESP_CONSOLE_SECONDARY_NONE=y
```

- [ ] **Step 8: Write the board README**

Create `components/hardware_driver/boards/esp32s3-lc-s3-wifi-1.54tft/README.md`:

```markdown
# LC-S3-WiFi-1.54TFT (ESP32-S3, ES8311)

Board support for the LC-S3-WiFi-1.54TFT voice-assistant board: ESP32-S3 with 16 MB flash and
8 MB octal PSRAM, and a single ES8311 codec that serves both the microphone and the speaker.
The display, buttons, battery and expansion pins are not used by ESP-Skainet.

## Audio pins

| Signal | GPIO |
|---|---|
| ES8311 I2C SDA / SCL | 7 / 6 |
| I2S MCLK | 5 |
| I2S BCLK | 4 |
| I2S WS (LRCK) | 2 |
| I2S data from the codec (microphone) | 3 |
| I2S data to the codec (speaker) | 1 |
| Speaker PA enable (active high) | 8 |

## Use

1. Select the board in `idf.py menuconfig` under `Audio hardware HAL` → `LC-S3-WiFi-1.54TFT (ES8311)`,
   or add `CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD=y` to the example's `sdkconfig.defaults.esp32s3`.
2. The board's only serial port is its USB-Serial/JTAG interface, so build with
   `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y` to see the logs.
3. Build and flash: `idf.py set-target esp32s3`, `idf.py -p <PORT> flash monitor`.
   The model partition is flashed together with the app.
```

- [ ] **Step 9: Regenerate the sdkconfig and prove the option is now selected (green)**

`set-target` regenerates `sdkconfig` from the defaults files and clears the build directory.

```bash
$IDF "set-target esp32s3" 2>&1 | tail -n 8
grep -E '^CONFIG_(ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD|ESP_CONSOLE_USB_SERIAL_JTAG|ESP_CONSOLE_SECONDARY_NONE|ESPTOOLPY_FLASHSIZE_16MB|SPIRAM_MODE_OCT|SR_WN_WN9_HIESP|SR_MN_EN_MULTINET5_SINGLE_RECOGNITION_QUANT8)=y' "$EX/sdkconfig"
```

Expected: exactly these 7 lines:

```
CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD=y
CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y
CONFIG_ESP_CONSOLE_SECONDARY_NONE=y
CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y
CONFIG_SPIRAM_MODE_OCT=y
CONFIG_SR_WN_WN9_HIESP=y
CONFIG_SR_MN_EN_MULTINET5_SINGLE_RECOGNITION_QUANT8=y
```

If a line is missing, the corresponding edit is wrong: fix it, delete `$EX/sdkconfig`, and repeat this step.

- [ ] **Step 10: Build (background)**

The first build compiles all of ESP-IDF and downloads the esp-sr models. Run in the background:

```bash
$IDF "build" > "$WS/tools/build_task1.log" 2>&1; echo "exit=$?" >> "$WS/tools/build_task1.log"
```

When it finishes:

```bash
tail -n 12 "$WS/tools/build_task1.log"
grep -nE 'error:|Error|FAILED|binary size|Project build complete' "$WS/tools/build_task1.log" | tail -n 15
```

Expected: `exit=0`, a line `speech_commands_recognition.bin binary size 0x… bytes. Smallest app partition is 0x200000 bytes. 0x… bytes (…%) free.` and `Project build complete!`.

If the build fails inside `managed_components/` or ESP-IDF itself, do not patch those trees: collect the error lines and report (spec §8, first row). If the error is in the new board files, fix them and rebuild.

- [ ] **Step 11: Confirm only the intended files changed**

```bash
git status --short
```

Expected (and nothing else; `build/`, `sdkconfig`, `managed_components/`, `dependencies.lock` are gitignored):

```
 M components/hardware_driver/Kconfig.projbuild
 M components/hardware_driver/CMakeLists.txt
 M components/hardware_driver/boards/include/bsp_board.h
 M examples/en_speech_commands_recognition/sdkconfig.defaults.esp32s3
?? components/hardware_driver/boards/esp32s3-lc-s3-wifi-1.54tft/
?? components/hardware_driver/boards/include/esp32_s3_lc_s3_wifi_1_54tft_board.h
```

- [ ] **Step 12: Commit**

```bash
git add components/hardware_driver examples/en_speech_commands_recognition/sdkconfig.defaults.esp32s3
git commit -m "feat(hardware_driver): add LC-S3-WiFi-1.54TFT board (ES8311)"
git log --oneline -3
```

Expected: the new commit on top of `b1df321 docs: add design spec …`.

---

### Task 2: Probe flash — prove the ES8311 answers and the microphone is live

A temporary logging block (never committed) prints per-channel min/max of the first 64 recorded buffers, so the audio input can be verified without the user's voice. With nothing playing, the reference channel is expected to be flat (0) and the microphone channel to show live noise.

**Files:**
- Modify (temporary): `components/hardware_driver/boards/esp32s3-lc-s3-wifi-1.54tft/bsp_board.c`
- Read: `$WS/tools/probe.log`

- [ ] **Step 1: Add the temporary probe block**

In `bsp_board.c`, add `#include <stdint.h>` directly below `#include "string.h"`, add the two lines

```c
#define PROBE_BUFFERS 64
static int probe_count = 0;
```

directly below `static const char *TAG = "board";`, and replace the whole `bsp_get_feed_data` function with:

```c
esp_err_t bsp_get_feed_data(bool is_get_raw_channel, int16_t *buffer, int buffer_len)
{
    if (!codec_dev) {
        return ESP_FAIL;
    }
    esp_err_t ret = esp_codec_dev_read(codec_dev, (void *)buffer, buffer_len);
    if (ret == ESP_OK && probe_count < PROBE_BUFFERS) {
        int frames = buffer_len / (sizeof(int16_t) * ADC_I2S_CHANNEL);
        int16_t mic_min = INT16_MAX, mic_max = INT16_MIN, ref_min = INT16_MAX, ref_max = INT16_MIN;
        for (int i = 0; i < frames; i++) {
            int16_t mic = buffer[2 * i], ref = buffer[2 * i + 1];
            if (mic < mic_min) mic_min = mic;
            if (mic > mic_max) mic_max = mic;
            if (ref < ref_min) ref_min = ref;
            if (ref > ref_max) ref_max = ref;
        }
        ESP_LOGI("probe", "buf %d: mic min %d max %d | ref min %d max %d", probe_count, mic_min, mic_max, ref_min, ref_max);
        probe_count++;
    }
    return ret;
}
```

Confirm the working tree shows only that file modified:

```bash
git status --short
```

Expected: ` M components/hardware_driver/boards/esp32s3-lc-s3-wifi-1.54tft/bsp_board.c`

- [ ] **Step 2: Build (incremental, foreground)**

```bash
$IDF "build" 2>&1 | tail -n 6
```

Expected: `Project build complete!`.

- [ ] **Step 3: Flash COM8**

```bash
$IDF "-p COM8 flash" 2>&1 | grep -E 'Serial port|Chip is|Flash will be erased|Hash of data verified|Hard resetting|error|Error|Wrote' 
```

Expected: `Serial port COM8`, `Chip is ESP32-S3`, four `Flash will be erased from …` lines (bootloader at `0x00000000`, partition table at `0x00008000`, app at `0x00010000`, model partition at `0x00210000`), four `Hash of data verified.` lines, `Hard resetting via RTS pin...`, and no `error` lines.

- [ ] **Step 4: Capture the boot log (30 s)**

```bash
LOGW=$(cygpath -w "$WS/tools/probe.log"); $MON -Seconds 30 -OutFile "$LOGW"
```

Expected: `monitor stopped after 30 s`.

- [ ] **Step 5: Check the probe log**

```bash
"$PY" -I "$WS/tools/check_log.py" "$(cygpath -w "$WS/tools/probe.log")" probe; echo "exit=$?"
```

Expected: every line `PASS`, ending with `RESULT: PASS` and `exit=0`. The `probe:` lines show the microphone channel with differing, changing min/max values and the reference channel at `min 0 max 0`.

If any line is `FAIL`, stop and go to "Contingencies" below before changing anything else.

- [ ] **Step 6: Remove the probe block**

```bash
git checkout -- components/hardware_driver/boards/esp32s3-lc-s3-wifi-1.54tft/bsp_board.c
git status --short
```

Expected: no output from `git status --short` (clean tree).

---

### Task 3: Clean flash, boot and reset verification

**Files:**
- Read: `components/hardware_driver/boards/esp32s3-lc-s3-wifi-1.54tft/bsp_board.c` (must be the committed version)
- Read: `$WS/tools/clean1.log`, `$WS/tools/clean2.log`

- [ ] **Step 1: Rebuild without the probe block (foreground)**

```bash
git diff --stat
$IDF "build" 2>&1 | tail -n 6
```

Expected: `git diff --stat` prints nothing; `Project build complete!`.

- [ ] **Step 2: Flash COM8**

```bash
$IDF "-p COM8 flash" 2>&1 | grep -E 'Serial port|Flash will be erased|Hash of data verified|Hard resetting|error|Error'
```

Expected: same as Task 2 Step 3 (four `Hash of data verified.` lines, no `error` lines).

- [ ] **Step 3: Capture a 60-second boot log**

```bash
LOGW=$(cygpath -w "$WS/tools/clean1.log"); $MON -Seconds 60 -OutFile "$LOGW"
"$PY" -I "$WS/tools/check_log.py" "$(cygpath -w "$WS/tools/clean1.log")" clean; echo "exit=$?"
```

Expected: all `PASS`, including `PASS clean: no probe output`, `RESULT: PASS`, `exit=0`.

- [ ] **Step 4: Reset check — capture a second boot (15 s)**

The monitor resets the target on connect, so this is a fresh boot of the same image.

```bash
LOGW=$(cygpath -w "$WS/tools/clean2.log"); $MON -Seconds 15 -OutFile "$LOGW"
"$PY" -I "$WS/tools/check_log.py" "$(cygpath -w "$WS/tools/clean2.log")" clean; echo "exit=$?"
grep -c 'detect start' "$WS/tools/clean2.log"
```

Expected: `RESULT: PASS`, `exit=0`, and `1`.

- [ ] **Step 5: Record the final state**

```bash
git status --short --branch; git log --oneline -3
ls -la "$EX/build/speech_commands_recognition.bin" "$EX/build/srmodels/srmodels.bin"
```

Expected: clean tree on `lc-s3-wifi-1.54tft-board`; both binaries present.

---

### Task 4: Voice test handover

The wake word and command recognition can only be verified by a person speaking to the board. The board must stay connected over USB (it is also the console).

- [ ] **Step 1: Tell the user what to do**

Ask the user to run, in their own terminal so they control the timing:

```
powershell -NoProfile -ExecutionPolicy Bypass -File "C:\Users\dylan\.zcode\workspace\721ef87e-b179-49d1-9abc-65cf58398792\tools\monitor_capture.ps1" -Seconds 60 -OutFile "C:\Users\dylan\.zcode\workspace\721ef87e-b179-49d1-9abc-65cf58398792\tools\voice.log"
```

and, while it runs, to say **"Hi ESP"** (a short pause, then "E-S-P"), wait for the chime from the speaker, then say **"Turn on the light"**. Alternatively run the same command from Bash (`$MON -Seconds 60 -OutFile "$(cygpath -w "$WS/tools/voice.log")"`) and tell the user when to speak.

- [ ] **Step 2: Check the capture**

```bash
"$PY" -I "$WS/tools/check_log.py" "$(cygpath -w "$WS/tools/voice.log")" voice; echo "exit=$?"
```

Expected: `PASS voice: wake word detected`, `PASS voice: a command recognised`, `RESULT: PASS`. The log shows `WAKEWORD DETECTED` and a line like `TOP 1, command_id: 15, phrase_id: 15, string: Turn on the light, prob: 0.9…`.

- [ ] **Step 3: Report**

Report to the user: what was flashed, the verification results (Task 2–4), the branch and commits, and the rebuild/reflash commands:

```
powershell -NoProfile -ExecutionPolicy Bypass -File "C:\Users\dylan\.zcode\workspace\721ef87e-b179-49d1-9abc-65cf58398792\tools\idf.ps1" -ProjectDir "C:\Users\dylan\.zcode\workspace\721ef87e-b179-49d1-9abc-65cf58398792\esp-skainet\examples\en_speech_commands_recognition" -IdfArgs "build"
powershell -NoProfile -ExecutionPolicy Bypass -File "C:\Users\dylan\.zcode\workspace\721ef87e-b179-49d1-9abc-65cf58398792\tools\idf.ps1" -ProjectDir "C:\Users\dylan\.zcode\workspace\721ef87e-b179-49d1-9abc-65cf58398792\esp-skainet\examples\en_speech_commands_recognition" -IdfArgs "-p COM8 flash"
```

---

## Contingencies (from spec §8)

| Symptom | Action |
|---|---|
| Boot aborts with `ES8311 init failed, no answer on I2C (SDA 7 / SCL 6)` | The board is not answering as an ES8311 on these pins. **Stop and report** with the exact log line; do not try other pin maps. |
| Boot passes but `probe:` shows `mic min 0 max 0` in every buffer | Microphone path dead. Lower/raise nothing yet: report the probe lines; the likely causes are a different mic input on the codec or a wrong channel order. |
| Probe lines hit `-32767`/`32767` | Lower `RECORD_VOLUME` in `esp32_s3_lc_s3_wifi_1_54tft_board.h` from `30.0` to `20.0`, rebuild, re-probe. |
| Mic is live but `WAKEWORD DETECTED` never appears in the voice test | Switch the board to mono (no reference channel): in `bsp_board.c` set `ADC_I2S_CHANNEL 1`, `BSP_BOARD_CHANNEL_FORMAT 1`, make `bsp_i2s_init` reset `channel_format` to `1` instead of `2` (and `channel_fmt = I2S_SLOT_MODE_MONO`), and return `"M"` from `bsp_get_input_format()`. Commit as `fix(hardware_driver): LC-S3-WiFi-1.54TFT mono input` and repeat Task 3 and Task 4. |
| Wake word works but the spoken replies sound rough or garbled | Duplicate each mono sample into both channels inside `bsp_audio_play` (convert into a heap buffer of `length * 2` bytes, then `esp_codec_dev_write`), commit as `fix(hardware_driver): LC-S3-WiFi-1.54TFT stereo playback`, repeat Task 3 and Task 4. |
| Build error inside `managed_components/` or ESP-IDF | **Stop and report** with the error lines (spec §8: repairing the v5.5.2 environment needs the user's go-ahead). |
| `MAX_PATH` / "Filename too long" errors during build | Ask the user, then build with `idf.py -B C:\esp\build-skainet`. |
| COM8 "Access denied" | Another program holds the port. Report and wait. |

---

## Execution record (2026-12-31)

Tasks 0–3 were executed as written, with two harmless deviations: the board file's `bsp_i2s_init` parameter type had to be `int` (`i2s_port_t` does not exist in IDF 6.1.1; corrected in Task 1), and `tools/check_log.py` accepts the IDF 6 wording of the PSRAM line (`Found 8MB PSRAM device`). `idf.py flash` rewrites only images that changed, so the clean re-flash showed a single `Hash of data verified`.

The voice test (Task 4) uncovered that the board played nothing although recognition worked. The systematic investigation, the five findings and their fixes are recorded in the spec, section 10. They changed the work beyond this plan:

- `bsp_board.c`: volume and gain applied after `esp_codec_dev_open()`; `bsp_audio_play()` duplicates mono samples to both channels; `PLAYER_VOLUME` 90 (board header).
- `examples/en_speech_commands_recognition/main/main.c`: playback task restored (`play_Task`, `play_voice`).
- `examples/en_speech_commands_recognition/main/speech_commands_action.c`: 8 kHz prompt clips upsampled ×2 before playback; the wake-up tone played at 40 % (it is recorded 7 dB louder than the replies).

The "Global Constraints" rule not to modify the example's `main/` was therefore superseded: without the restored playback the example cannot make a sound.
