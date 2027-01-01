/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "esp_check.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "lvgl.h"

#include "bsp_board.h"
#include "ui.h"
#include "ui_display.h"

#if CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD

#define UI_SPLASH_HOLD_MS   2500    /* splash time before the conversation opens */
#define UI_POLL_MS          50      /* how often the LVGL task drains the queue */
#define UI_QUEUE_DEPTH      8
#define UI_TEXT_MAX         96      /* longest text kept; more is cut off */
#define UI_MAX_MESSAGES     40      /* oldest bubble is dropped beyond this */
#define UI_LIST_PAD         6
#define UI_ROW_GAP          6
#define UI_BUBBLE_PAD       7
#define UI_BUBBLE_MAX_PCT   80      /* bubble width limit, percent of the list */
#define UI_STATUS_H         28

#define UI_COLOR_BG         lv_color_hex(0x101014)
#define UI_COLOR_BAR        lv_color_hex(0x1C1C22)
#define UI_COLOR_USER       lv_color_hex(0x2F6FED)
#define UI_COLOR_ASSISTANT  lv_color_hex(0x2A2A32)
#define UI_COLOR_TEXT       lv_color_hex(0xFFFFFF)
#define UI_COLOR_TEXT_DIM   lv_color_hex(0xB8B8C2)

#define UI_TEXT_GREETING    "Say \"Hi ESP\" to wake me."

typedef enum {
    UI_MSG_USER = 0,
    UI_MSG_ASSISTANT,
    UI_MSG_STATUS,
} ui_msg_kind_t;

typedef struct {
    ui_msg_kind_t kind;
    char text[UI_TEXT_MAX];
} ui_msg_t;

static const char *TAG = "ui";

static QueueHandle_t s_queue;     /* set once in ui_init, read by every task */
static lv_obj_t *s_list;          /* scrolling column of bubbles, NULL while the splash shows */
static lv_obj_t *s_status;        /* status bar label */

static lv_obj_t *label_create(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, color, 0);
    lv_label_set_text(label, text);
    return label;
}

/* Plain box without the default theme's card look (white, border, padding) or scrolling */
static lv_obj_t *box_create(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_radius(obj, 0, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    return obj;
}

/* One full-width row holding a bubble on the left (assistant) or the right (user) */
static void message_add(const char *text, ui_role_t role)
{
    lv_obj_t *row = box_create(s_list);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, role == UI_ROLE_USER ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *bubble = box_create(row);
    lv_obj_set_size(bubble, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(bubble, UI_BUBBLE_PAD, 0);
    lv_obj_set_style_radius(bubble, 10, 0);
    lv_obj_set_style_bg_color(bubble, role == UI_ROLE_USER ? UI_COLOR_USER : UI_COLOR_ASSISTANT, 0);
    lv_obj_set_style_bg_opa(bubble, LV_OPA_COVER, 0);

    /* Width of the text wrapped at the bubble limit: short texts hug, long ones wrap */
    int32_t max_text_w = (LCD_H_RES - 2 * UI_LIST_PAD) * UI_BUBBLE_MAX_PCT / 100 - 2 * UI_BUBBLE_PAD;
    lv_point_t size;
    lv_text_get_size(&size, text, &lv_font_montserrat_16, 0, 0, max_text_w, LV_TEXT_FLAG_NONE);
    lv_obj_t *label = label_create(bubble, &lv_font_montserrat_16, UI_COLOR_TEXT, text);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(label, size.x + 2);

    if (lv_obj_get_child_count(s_list) > UI_MAX_MESSAGES) {
        lv_obj_delete(lv_obj_get_child(s_list, 0));
    }
    lv_obj_update_layout(s_list);
    lv_obj_scroll_to_view(row, LV_ANIM_OFF);
}

static void splash_show(void)
{
    lv_obj_t *scr = lv_screen_active();
    lv_obj_clean(scr);
    lv_obj_set_style_bg_color(scr, UI_COLOR_BG, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = label_create(scr, &lv_font_montserrat_22, UI_COLOR_TEXT, "esp-skainet");
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -34);
    lv_obj_t *subtitle = label_create(scr, &lv_font_montserrat_16, UI_COLOR_TEXT_DIM, "offline voice control");
    lv_obj_align(subtitle, LV_ALIGN_CENTER, 0, -8);
    lv_obj_t *hint = label_create(scr, &lv_font_montserrat_16, UI_COLOR_TEXT, UI_STATUS_IDLE);
    lv_obj_align(hint, LV_ALIGN_CENTER, 0, 44);
}

/* Runs in the LVGL task, or in another task that holds the port lock */
static void chat_open(void)
{
    if (s_list) {
        return;
    }
    lv_obj_t *scr = lv_screen_active();
    lv_obj_clean(scr);    /* clears the splash */

    lv_obj_t *bar = box_create(scr);
    lv_obj_set_size(bar, lv_pct(100), UI_STATUS_H);
    lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_pad_hor(bar, UI_LIST_PAD, 0);
    lv_obj_set_style_bg_color(bar, UI_COLOR_BAR, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    s_status = label_create(bar, &lv_font_montserrat_16, UI_COLOR_TEXT_DIM, UI_STATUS_IDLE);
    lv_obj_center(s_status);

    s_list = box_create(scr);
    lv_obj_set_size(s_list, lv_pct(100), LCD_V_RES - UI_STATUS_H);
    lv_obj_align(s_list, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_pad_all(s_list, UI_LIST_PAD, 0);
    lv_obj_set_style_pad_row(s_list, UI_ROW_GAP, 0);
    lv_obj_add_flag(s_list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(s_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(s_list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scroll_dir(s_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_list, LV_SCROLLBAR_MODE_OFF);

    message_add(UI_TEXT_GREETING, UI_ROLE_ASSISTANT);
    ESP_LOGI(TAG, "Conversation open");
}

/* Runs in the LVGL task: everything the speech tasks queued goes to the widgets here */
static void poll_cb(lv_timer_t *timer)
{
    ui_msg_t msg;
    while (xQueueReceive(s_queue, &msg, 0) == pdTRUE) {
        chat_open();    /* anything to show ends the splash early */
        if (msg.kind == UI_MSG_STATUS) {
            lv_label_set_text(s_status, msg.text);
        } else {
            message_add(msg.text, msg.kind == UI_MSG_USER ? UI_ROLE_USER : UI_ROLE_ASSISTANT);
        }
    }
}

static void splash_hold_cb(lv_timer_t *timer)
{
    lv_timer_delete(timer);
    chat_open();
}

void ui_show_chat(void)
{
    if (!s_queue || !lvgl_port_lock(0)) {
        return;
    }
    chat_open();
    lvgl_port_unlock();
}

static void enqueue(ui_msg_kind_t kind, const char *text)
{
    if (!s_queue) {
        return;
    }
    ui_msg_t msg = { .kind = kind };
    snprintf(msg.text, sizeof(msg.text), "%s", text ? text : "");
    if (xQueueSend(s_queue, &msg, 0) != pdTRUE) {
        ESP_LOGW(TAG, "Screen queue full, '%s' dropped", msg.text);
    }
}

void ui_add_message(ui_role_t role, const char *text)
{
    enqueue(role == UI_ROLE_USER ? UI_MSG_USER : UI_MSG_ASSISTANT, text);
}

void ui_set_status(const char *text)
{
    enqueue(UI_MSG_STATUS, text);
}

esp_err_t ui_init(void)
{
    s_queue = xQueueCreate(UI_QUEUE_DEPTH, sizeof(ui_msg_t));
    ESP_RETURN_ON_FALSE(s_queue != NULL, ESP_ERR_NO_MEM, TAG, "queue alloc failed");

    esp_err_t ret = ui_display_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "No screen: display init failed (%s)", esp_err_to_name(ret));
        vQueueDelete(s_queue);
        s_queue = NULL;
        return ret;
    }

    /* Outside the LVGL task, widgets may only be touched under the port lock */
    lvgl_port_lock(0);
    splash_show();
    lv_timer_t *hold = lv_timer_create(splash_hold_cb, UI_SPLASH_HOLD_MS, NULL);
    lv_timer_set_repeat_count(hold, 1);
    lv_timer_create(poll_cb, UI_POLL_MS, NULL);
    lvgl_port_unlock();

    ESP_LOGI(TAG, "Splash shown, conversation opens in %d ms", UI_SPLASH_HOLD_MS);
    return ESP_OK;
}

#endif /* CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD */
