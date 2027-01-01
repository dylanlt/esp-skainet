/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#pragma once

#include "esp_err.h"
#include "sdkconfig.h"

/**
 * @brief Join the configured WiFi network as a station and keep the link up.
 *
 * Returns at once; the connection is made in the background and retried once a second.
 */
esp_err_t wifi_link_start(void);

/**
 * @brief Send one datagram "CMD <id> <phrase>\n" to the configured destination.
 *
 * Non-blocking. Does nothing while the link is down.
 */
void wifi_link_send_command(int command_id, const char *text);

#if !CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD
/* Other boards have no WiFi link here: keep the calls valid and free */
static inline esp_err_t wifi_link_start(void) { return ESP_ERR_NOT_SUPPORTED; }
static inline void wifi_link_send_command(int command_id, const char *text) { (void) command_id; (void) text; }
#endif
