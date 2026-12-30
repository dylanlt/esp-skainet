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
