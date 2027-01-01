/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#include "ui.h"

#if CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD

#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "ui_display.h"

static const char *TAG = "ui";

void ui_show_chat(void) {}

void ui_add_message(ui_role_t role, const char *text) { (void) role; (void) text; }

void ui_set_status(const char *text) { (void) text; }

esp_err_t ui_init(void)
{
    esp_err_t ret = ui_display_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "No screen: display init failed (%s)", esp_err_to_name(ret));
        return ret;
    }

    /* TEMPORARY panel probe: a solid blue screen, replaced by the splash in Task 3 */
    lvgl_port_lock(0);
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x0000FF), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lvgl_port_unlock();

    ESP_LOGI(TAG, "Panel probe: solid blue");
    return ESP_OK;
}

#endif /* CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD */
