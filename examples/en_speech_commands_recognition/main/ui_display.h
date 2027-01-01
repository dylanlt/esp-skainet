/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#pragma once

#include "esp_err.h"

/**
 * @brief SPI bus, ST7789 panel, backlight and the LVGL port of the LC-S3-WiFi-1.54TFT screen.
 *
 * @return ESP_OK or the first error of any step.
 */
esp_err_t ui_display_init(void);
