/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#ifndef _UI_H_
#define _UI_H_

#include "esp_err.h"
#include "sdkconfig.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Who said what: recognised phrases on the right, spoken replies on the left */
typedef enum {
    UI_ROLE_USER = 0,
    UI_ROLE_ASSISTANT,
} ui_role_t;

/* Status bar text, shared by the screen and the speech task */
#define UI_STATUS_IDLE      "Say \"Hi ESP\""
#define UI_STATUS_LISTENING "Listening..."

/** Bring up the screen and show the splash; the conversation opens by itself afterwards. */
esp_err_t ui_init(void);

/** Replace the splash with the conversation. */
void ui_show_chat(void);

/** Queue one bubble. Safe from any task: copies the text and returns at once. */
void ui_add_message(ui_role_t role, const char *text);

/** Queue a status bar text. Safe from any task: copies the text and returns at once. */
void ui_set_status(const char *text);

/** Queue the WiFi indicator text shown on the right of the status bar. Safe from any task. */
void ui_set_wifi(const char *text);

#if !CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD
/* Other boards have no screen here: keep the calls valid and free */
static inline esp_err_t ui_init(void) { return ESP_ERR_NOT_SUPPORTED; }
static inline void ui_show_chat(void) {}
static inline void ui_add_message(ui_role_t role, const char *text) { (void) role; (void) text; }
static inline void ui_set_status(const char *text) { (void) text; }
static inline void ui_set_wifi(const char *text) { (void) text; }
#endif

#ifdef __cplusplus
}
#endif

#endif
