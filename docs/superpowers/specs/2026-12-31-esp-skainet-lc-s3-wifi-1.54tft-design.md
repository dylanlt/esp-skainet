# esp-skainet on the LC-S3-WiFi-1.54TFT board (ES8311)

- Date: 2026-12-31
- Status: implemented on branch `lc-s3-wifi-1.54tft-board`; design approved by the user (flash backup explicitly declined); changes made during bring-up are recorded in section 10
- Target: the board on **COM8** (a second Espressif device on COM7 must never be touched)
- Branch: `lc-s3-wifi-1.54tft-board` in the local clone of `espressif/esp-skainet` (master @ `97885d4`, 2026-10-10)

## 1. Goal

Install esp-skainet's **English speech-commands demo** (`examples/en_speech_commands_recognition`: wake word "Hi ESP", ~30 English commands with spoken replies) on the LC-S3-WiFi-1.54TFT board, by adding that board to esp-skainet's `hardware_driver` component as a first-class selectable board.

## 2. Board identification (evidence)

| Evidence | Finding |
|---|---|
| esptool `flash-id` on COM8 | ESP32-S3 (QFN56) rev v0.2, 16 MB flash (GigaDevice), **8 MB in-package octal PSRAM**, USB-Serial/JTAG, MAC `1c:db:d4:48:32:14` |
| Flash dump of the installed app | Project `esp_sdr` ("ESP-SDR", revision `1e8715f`, built 2026-12-28), a XiaoZhi derivative. It identifies itself as board **`lc-s3-wifi-1.54tft`** (`serverInfo.name`, `./main/boards/lc-s3-wifi-1.54tft/…`) and compiles `es8311_audio_codec.cc` (`Es8311AudioCodec::CreateDuplexChannels`) with no codec-less audio path. Its partition table: `nvs` 0x9000, `phy_init` 0xF000, `factory` 0x10000 (1 MB). |
| Product page | "Built in ES8311" |
| Upstream firmware reference | `78/xiaozhi-esp32` `main/boards/lc-s3-wifi-1.54tft/{config.h,lc-s3-wifi-1.54tft.cc}`: I2C0 master bus with internal pull-ups, `Es8311AudioCodec` duplex with MCLK, PA active high |

**Not this board:** `zhengchen-1.54tft-wifi` is a different, codec-less board (digital I2S mic + I2S amplifier) that also has a 1.54" screen. The pin numbers in the original request came from that profile and are wrong for this board.

### Audio pin map (from the upstream `config.h`)

| Function | GPIO |
|---|---|
| ES8311 I2C SDA / SCL | 7 / 6 |
| I2S MCLK | 5 |
| I2S BCLK | 4 |
| I2S WS (LRCK) | 2 |
| I2S data from the codec (mic → S3) | 3 |
| I2S data to the codec (S3 → speaker) | 1 |
| Speaker PA enable (active high) | 8 |

Other pins (unused by esp-skainet): LCD DC 10, CS 13, CLK 14, MOSI 15, RST 16, backlight 21; buttons BOOT 0, Vol+ 40, Vol− 39; LED 46; battery ADC on GPIO 9, charging detect GPIO 38; expansion relay LED GPIO 17.

## 3. Non-goals

Display, buttons, battery/charging, Wi-Fi or chat features, custom commands or wake words, an upstream pull request, and a backup of the currently installed firmware (declined by the user — it will be overwritten and not recoverable).

## 4. Toolchain

- **ESP-IDF v6.1.1** at `C:\esp\v6.1.1\esp-idf`, installed with the ESP-IDF Installation Manager (EIM): tools in `C:\Espressif\tools`, Python venv `C:\Espressif\tools\python\v6.1.1\venv` (Python 3.14.2, esptool 5.7.0). Activated by dot-sourcing `C:\Espressif\tools\Microsoft.v6.1.1.PowerShell_profile.ps1` in PowerShell with the `MSYSTEM` variable unset (otherwise IDF warns about MSys/Mingw).
- The other local install (v5.5.2) is unusable: its venv points at a removed Scoop Python interpreter.
- esp-skainet's CI builds against IDF `release-v5.5` and `release-v6.0` (`.gitlab/ci/build.yml`); v6.1.1 is the nearest working install.
- Build-time downloads by the component manager: `espressif/esp-sr ~2.4.7` (code + WakeNet/MultiNet models), `espressif/led_strip ^3.0.0`, `esp_codec_dev ^1.5.0` (resolves to the newest 1.x). Internet access is required.
- Windows long paths are enabled (`LongPathsEnabled=1`) and the clone uses `core.longpaths=true`. If the build still hits `MAX_PATH` errors, build with `idf.py -B <short directory>`.

## 5. Design

### 5.1 New files (in `components/hardware_driver/`)

1. `boards/include/esp32_s3_lc_s3_wifi_1_54tft_board.h` — pin map and audio constants, in the style of `esp32_p4_function_ev_board.h`:
   - `I2C_NUM 0`, `I2C_CLK 100000` (the speed the upstream XiaoZhi board uses), SCL = GPIO 6, SDA = GPIO 7
   - I2S: LRCK 2, MCLK 5, SCLK 4, SDIN 3, DOUT 1
   - `RECORD_VOLUME 30.0` (dB), `PLAYER_VOLUME 50`
   - `GPIO_PWR_CTRL GPIO_NUM_8`, `GPIO_PWR_ON_LEVEL 1`
   - `FUNC_SDMMC_EN 0`, `FUNC_SDSPI_EN 0`
   - `I2S_CONFIG_DEFAULT(...)`: 16 kHz, 16-bit Philips slots, stereo, MCLK/BCLK/WS/DOUT/DIN from the defines above
2. `boards/esp32s3-lc-s3-wifi-1.54tft/bsp_board.c` — adapted from `boards/esp32p4-function-ev/bsp_board.c`, which is the existing board in this repo that drives a **single ES8311 for both record and playback**:
   - I2C master bus (`driver/i2c_master.h`), then a duplex I2S channel on `I2S_NUM_0` (TX and RX handles from one `i2s_new_channel`, 16 kHz, stereo, 16-bit, `auto_clear = true`), then the ES8311 through `esp_codec_dev`: `es8311_codec_cfg_t` with `ESP_CODEC_DEV_WORK_MODE_BOTH`, `pa_pin = GPIO 8`, `use_mclk = true`; one device of type `ESP_CODEC_DEV_TYPE_IN_OUT` opened with `{16 kHz, 2 channels, 16 bits}`; input gain 30 dB, output volume 50.
   - `#error` guard for ESP-IDF older than v5.3 (the file uses the new I2C master and I2S drivers only, like the P4 board file).
   - Unlike the upstream board files, `bsp_board_init()` checks and propagates the return values of the I2C, I2S and codec-open steps, so a codec that does not answer on I2C aborts boot through the example's `ESP_ERROR_CHECK(esp_board_init())` with a clear error instead of failing silently. On success it logs one info line, `ES8311 ready (I2C SDA 7 / SCL 6, I2S0 MCLK 5 BCLK 4 WS 2 DIN 3 DOUT 1, PA 8)`, which the boot verification looks for.
   - Unlike the upstream board files, the output volume and input gain are applied **after** `esp_codec_dev_open()` (see finding 1 in section 10). Input gain 30 dB, output volume 90 (= −5 dB on the codec).
   - `bsp_audio_play()` duplicates each mono sample into both channels of the stereo-opened codec before writing (finding 2 in section 10).

### 5.2 Edits to existing files

| File | Change |
|---|---|
| `components/hardware_driver/Kconfig.projbuild` | Add choice option `ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD` "LC-S3-WiFi-1.54TFT (ES8311)", `depends on IDF_TARGET_ESP32S3` |
| `components/hardware_driver/CMakeLists.txt` | Append `./boards/esp32s3-lc-s3-wifi-1.54tft` to `BSP_BOARD_SRC` when the option is set |
| `components/hardware_driver/boards/include/bsp_board.h` | Add the `#elif CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD` → `#include "esp32_s3_lc_s3_wifi_1_54tft_board.h"` branch |
| `examples/en_speech_commands_recognition/sdkconfig.defaults.esp32s3` | Append `CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD=y`, `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y`, `CONFIG_ESP_CONSOLE_SECONDARY_NONE=y` (the board's only serial port is its USB-Serial/JTAG; the installed firmware is silent there because it logs to UART0) |

Unchanged: `partitions.csv` (factory 2 MB at 0x10000, model 5168 KB — fits the 16 MB flash) and the rest of `sdkconfig.defaults.esp32s3` (16 MB QIO flash, octal PSRAM at 80 MHz, 240 MHz CPU, `SR_WN_WN9_HIESP`, `SR_VADN_VADNET1_MEDIUM`, `SR_MN_EN_MULTINET5_SINGLE_RECOGNITION_QUANT8`).

Changed after the design was approved (reasons in section 10): the example's `main/main.c` regained the playback task that calls `wake_up_action()` and `speech_commands_action()`, and `main/speech_commands_action.c` resamples its 8 kHz prompt clips to the 16 kHz playback rate before calling `esp_audio_play()`.

### 5.3 BSP contract implemented by the new board

| Function | Behaviour |
|---|---|
| `bsp_board_init` | I2C → duplex I2S0 → ES8311 open; returns the first error |
| `bsp_get_feed_channel` | `2` |
| `bsp_get_input_format` | `"MR"` — channel 0 is the microphone, channel 1 is the codec's playback loopback used as the AEC reference (same layout as the P4-Function-EV board) |
| `bsp_get_feed_data` | `esp_codec_dev_read()` straight into the caller's buffer |
| `bsp_audio_play` | Duplicates each 16-bit mono sample into both stereo slots (256 frames per chunk), then `esp_codec_dev_write()` of each chunk |
| `bsp_audio_set_play_vol` / `bsp_audio_get_play_vol` | `esp_codec_dev_set_out_vol()` / `esp_codec_dev_get_out_vol()` |
| `bsp_get_player_format` | 2 channels, 16000 Hz, 16 bits |
| `bsp_sdcard_init` / `bsp_sdcard_deinit` | `ESP_ERR_NOT_SUPPORTED` (no SD card on the board) |

Audio pipeline, as configured by the unchanged example: `afe_config_init("MR", models, AFE_TYPE_SR, AFE_MODE_LOW_COST)` → WakeNet9 `wn9_hiesp` ("Hi ESP") with VADNet and AEC, then MultiNet5 English (quant8) command recognition.

### 5.4 Flash layout and models

`idf.py flash` writes the bootloader, partition table, app, and the `model` partition: esp-sr's CMake adds the model image to the `flash` target by partition name (`esptool_py_flash_to_partition(flash "model" …)`), so the model download and flashing need no extra steps.

## 6. Procedure

1. On branch `lc-s3-wifi-1.54tft-board`, commit this spec.
2. Add the two board files and the four edits above. Commit the clean board port.
3. Build: activate IDF v6.1.1, then in `examples/en_speech_commands_recognition` run `idf.py set-target esp32s3` and `idf.py build`. Fix any small IDF 6.1.1 incompatibility that appears; stop and report if it is not small.
4. **Probe build** (temporary, never committed): add a short block to `bsp_get_feed_data` that logs the per-channel min/max of the first 64 recorded buffers, then flashes with `idf.py -p COM8 flash`. This proves the ES8311 answers on I2C and that the microphone carries live audio without needing the user's voice. Capture about 30 s of the USB-Serial/JTAG output after a reset.
5. **Clean build**: discard the probe block (`git checkout -- components/hardware_driver/boards/esp32s3-lc-s3-wifi-1.54tft/bsp_board.c`), rebuild, flash again, capture about 60 s of output.
6. Reset the board once more (esptool hard reset) and confirm it boots to `detect start` again.
7. Hand over for the user's voice test (section 7, step 6).

Serial capture is done by running `idf.py -p COM8 monitor` for a fixed number of seconds with its output redirected to a file (a helper script outside the repository), because the monitor is the tool that reliably resets the board and shows the log from the first boot line, and it is interactive when run directly.

## 7. Verification

| # | Check | Pass criteria |
|---|---|---|
| 1 | Build | `idf.py build` succeeds; binary fits the 2 MB factory partition; `sdkconfig` contains the board option and the USB-Serial/JTAG console |
| 2 | Flash | `idf.py -p COM8 flash` reports the app and the `model` partition written |
| 3 | Probe boot | Log shows 8 MB PSRAM, the `ES8311 ready` line, both models loaded (`multinet:…`), `------------detect start------------`; probe lines show the microphone channel's min and max differing and changing between buffers (live audio, not flat), never pinned at ±32767 |
| 4 | Clean boot | No `Guru Meditation`/abort over 60 s; reaches `detect start`; probe code absent from the flashed source (`git diff` clean for the board file) |
| 5 | Reset | After an esptool hard reset the board boots to `detect start` again |
| 6 | Voice test (user) | Saying "Hi ESP" logs `WAKEWORD DETECTED` and the speaker plays the wake-up tone; saying "Turn on the light" logs a line with `string: Turn on the light` and the speaker plays the reply |

## 8. Risks and fallbacks

| Risk | Response |
|---|---|
| IDF v6.1.1 breaks esp-sr 2.4.x / esp_codec_dev (CI uses v6.0) | Fix small breakages in the board port or build config. If the fix would touch upstream library code, stop and report; repairing the v5.5.2 Python environment is the fallback and needs the user's go-ahead |
| ES8311 does not answer on I2C (different board revision) | Boot aborts with a clear codec error at step 4. Stop and report with the options; do not guess other pin maps |
| Microphone data flat (all zeros) or clipped | Flat: check the codec gain and the "MR" channel order. Clipped: lower `RECORD_VOLUME` |
| Wake word never detected although the mic is live | The example only accepts multi-channel wake-ups in the `WAKENET_CHANNEL_VERIFIED` state. Switch the board to mono: `bsp_get_input_format()` → `"M"`, feed channel 1, codec opened with 1 channel |
| Prompt audio sounds rough (mono demo data written to a stereo-opened codec) | Duplicate each sample into both channels inside `bsp_audio_play` — **done, see finding 2** |
| Windows path-length errors in the deep workspace directory | Build with `idf.py -B` pointing at a short directory outside the workspace (for example `C:\esp\build-skainet`), after asking the user |
| Component or model download blocked | Report; nothing can be built offline |
| COM8 busy or the wrong port | Always pass `-p COM8`; never operate on COM7 |

## 9. Deliverables

- Branch `lc-s3-wifi-1.54tft-board` with commits for this spec, the implementation plan and the board port on top of master `97885d4`.
- The board on COM8 running the English "Hi ESP" speech-commands demo, with logs visible on COM8.
- Instructions for rebuilding (`idf.py build`) and reflashing (`idf.py -p COM8 flash`).

## 10. Bring-up findings (2026-12-31)

The first voice test passed recognition (wake word and "Turn on the light" logged) but the board stayed silent. Following the evidence (instrumented builds, codec register read-back, the playback library sources, offline analysis of the prompt clips and the user's listening tests) led to three independent defects on the playback path, all pre-existing upstream, plus the volume level:

1. **Volume and gain were set before the codec was opened.** `esp_codec_dev` 1.6.2 rejects `esp_codec_dev_set_out_vol()` / `esp_codec_dev_set_in_gain()` while the codec is closed (`WRONG_STATE`), and `esp_codec_dev_open()` then applies its stored value 0, which the volume curve maps to −96 dB — a muted DAC; the mic ran at 0 dB instead of +30 dB. Every upstream board file has the same order. *Fix:* apply both after `esp_codec_dev_open()` in `bsp_codec_init()`. *Evidence:* ES8311 register 0x32 reads 0x00 → 0x94 after the change; with the gain applied, MultiNet recognises commands (`command_id 13, prob 0.87`).
2. **The example never called its own playback functions.** `wake_up_action()` and `speech_commands_action()` are defined but have had no caller since the upstream commit "examples: fix the bugs in examples" (2025-03-10) dropped the `play_music` task; the linker even stripped the prompt audio (app 733 KB → 1387 KB once restored). *Fix:* restore the playback task in `main.c` after the original design (a `play_Task` that calls the action functions on wake and on a recognised command). *Evidence:* no `bsp_audio_play()` call was logged on wake until the change; the tone plays afterwards.
3. **Mono audio written to a stereo-opened codec plays at double speed.** The codec is opened with 2 channels for the "MR" input, so the demo's mono samples must be duplicated into both slots; written as-is the DAC outputs every second sample. *Fix:* `bsp_audio_play()` duplicates each sample. *Evidence:* A/B playback logged per clip — "as-is" unintelligible, "duplicated" correct speed.
4. **The prompt clips are 8 kHz PCM, the boards play at 16 kHz** (all boards in this repo use `BSP_BOARD_SAMPLE_RATE 16000`), so the replies played at double speed and pitch. *Fix:* `speech_commands_action.c` upsamples the clips ×2 (linear interpolation) before `esp_audio_play()`. *Evidence:* measured clip pitch 370–530 Hz at a 16 kHz assumption (≈ 185–265 Hz at 8 kHz), no energy above 4 kHz, phrase durations half their natural length; the user confirms natural, intelligible speech afterwards.
5. **Output levels.** With `PLAYER_VOLUME 50` the library maps the volume to −25 dB and the clips peak near −10 dBFS, which the user found too quiet. Tuned by ear on the board: 100 (0 dB) makes the spoken replies distort slightly, 80 (−10 dB) is too quiet, so `PLAYER_VOLUME` is **90** (−5 dB). The wake-up tone is recorded about 7 dB louder than the replies (RMS −14 dBFS vs −21 dBFS, a sustained 780 Hz tone) and still distorted at that level, so `speech_commands_action.c` plays it at **40 %** amplitude. The user confirms clean speech and a clean chime.

Deviations from the approved design: `main.c` and `speech_commands_action.c` of the example are modified (the design had kept the example untouched); `bsp_audio_play` no longer passes data straight through; `PLAYER_VOLUME` is 90 instead of 50 and the wake-up tone is attenuated. The volume-up/down buttons of the board are not used by this example.
