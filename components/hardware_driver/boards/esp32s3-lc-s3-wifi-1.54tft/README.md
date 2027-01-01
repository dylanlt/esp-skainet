# LC-S3-WiFi-1.54TFT (ESP32-S3, ES8311)

Board support for the LC-S3-WiFi-1.54TFT voice-assistant board: ESP32-S3 with 16 MB flash and
8 MB octal PSRAM, and a single ES8311 codec that serves both the microphone and the speaker.
The buttons, battery and expansion pins are not used by ESP-Skainet. The display is used by the
`en_speech_commands_recognition` example (see "Screen" below).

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

## Display pins

| Signal | GPIO |
|---|---|
| SPI MOSI | 15 |
| SPI clock | 14 |
| Panel chip select | 13 |
| Panel data/command | 10 |
| Panel reset | 16 |
| Backlight (active high) | 21 |

The panel is a 1.54" 240x240 ST7789 on `SPI3_HOST` at 40 MHz. Its pin definitions are in the board
header for the example's screen code; the board support itself only handles audio.

## Screen

The `en_speech_commands_recognition` example uses the 1.54" ST7789 panel: a splash screen at boot,
then the recognised phrases (blue, right) and the words the speaker plays as the reply (grey, left)
as a conversation. The example's reply clips are recordings of the recognised phrases, so the reply
bubble repeats the phrase, in its short form for the colour and temperature commands ("Red color",
"Twenty three degrees"). The status bar shows `Listening...` after the wake word and returns to
`Say "Hi ESP"` on a timeout, when nothing is spoken and no bubble is added. The screen code lives in
the example (`main/ui.c`, `main/ui_display.c`) and only builds for this board.

To check the panel, enable *English speech commands example → Run the screen self-test at boot*
in `idf.py menuconfig`, flash and watch the serial log. It fills the screen with red, green, blue
and white, then shows the splash and a sample conversation, and writes a snapshot of each stage
to the log between `SNAP <n> BEGIN` and `SNAP <n> END` (half-resolution RGB565, base64).

## WiFi command link

The `en_speech_commands_recognition` example joins a 2.4 GHz WiFi network as a station and sends
one UDP datagram per recognised command, `CMD <id> <phrase>` (for example `CMD 13 Turn on the light`),
to a configured destination. The status bar shows `WiFi...` while connecting, `WiFi` when connected
and `no WiFi` when no network is configured.

Settings (example menu in `idf.py menuconfig`, values kept only in the local `sdkconfig`):
`EXAMPLE_WIFI_SSID`, `EXAMPLE_WIFI_PASSWORD`, `EXAMPLE_WIFI_UDP_HOST` (default `255.255.255.255`,
broadcast) and `EXAMPLE_WIFI_UDP_PORT` (default 5000). To listen on a PC on the same network, run a
UDP listener on port 5000 (for example `python udp_listen.py 60 5000`) and allow Python through the
firewall (on Windows: an inbound rule for UDP 5000; loopback tests do not exercise the firewall).

The app partition is 3072k and a 24 KB `nvs` partition was added for the WiFi driver; the model
partition follows the app, so flash the whole image (`idf.py -p <PORT> flash`).

Notes: the first association attempt often fails with a handshake or auth timeout on some access
points; the driver retries once a second and connects within a few seconds to half a minute. With
WiFi connected about 55 KB of internal heap stays free (WiFi buffers are at their minimums and
LVGL's memory comes from PSRAM), so the audio pipeline and the screen keep working unchanged.

