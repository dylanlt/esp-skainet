/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "lvgl.h"

#include "bsp_board.h"
#include "ui.h"
#include "ui_display.h"

#if CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD

/* LVGL's memory hooks (LV_USE_CUSTOM_MALLOC): blocks come from PSRAM, with an internal-RAM
   fallback, so screen widgets and message bubbles never compete with the internal heap that
   the audio pipeline and the WiFi stack need. In custom mode LVGL leaves these to the
   application; only the malloc/realloc/free pair does real work. */
void lv_mem_init(void)
{
}

void lv_mem_deinit(void)
{
}

lv_mem_pool_t lv_mem_add_pool(void *mem, size_t bytes)
{
    (void) mem;
    (void) bytes;
    return NULL;
}

void lv_mem_remove_pool(lv_mem_pool_t pool)
{
    (void) pool;
}

void *lv_malloc_core(size_t size)
{
    void *mem = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return mem ? mem : heap_caps_malloc(size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}

void *lv_realloc_core(void *ptr, size_t new_size)
{
    if (ptr == NULL) {
        return lv_malloc_core(new_size);
    }
    void *mem = lv_malloc_core(new_size);
    if (mem != NULL) {
        size_t old_size = heap_caps_get_allocated_size(ptr);
        memcpy(mem, ptr, old_size < new_size ? old_size : new_size);
        heap_caps_free(ptr);
    }
    return mem;
}

void lv_free_core(void *ptr)
{
    heap_caps_free(ptr);
}

void lv_mem_monitor_core(lv_mem_monitor_t *mon)
{
    memset(mon, 0, sizeof(*mon));
}

lv_result_t lv_mem_test_core(void)
{
    return LV_RESULT_OK;
}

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

#if CONFIG_EXAMPLE_UI_SELFTEST
#define UI_MAYBE_UNUSED __attribute__((unused))
#else
#define UI_MAYBE_UNUSED
#endif

typedef enum {
    UI_MSG_USER = 0,
    UI_MSG_ASSISTANT,
    UI_MSG_STATUS,
    UI_MSG_WIFI,
} ui_msg_kind_t;

typedef struct {
    ui_msg_kind_t kind;
    char text[UI_TEXT_MAX];
} ui_msg_t;

static const char *TAG = "ui";

static QueueHandle_t s_queue;     /* set once in ui_init, read by every task */
static lv_obj_t *s_list;          /* scrolling column of bubbles, NULL while the splash shows */
static lv_obj_t *s_status;        /* status bar label */
static lv_obj_t *s_wifi;          /* WiFi indicator label, right side of the status bar */
static char s_wifi_text[16];      /* latest WiFi text, shown once the conversation is open */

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
    lv_obj_align(s_status, LV_ALIGN_LEFT_MID, 0, 0);
    s_wifi = label_create(bar, &lv_font_montserrat_16, UI_COLOR_TEXT_DIM, s_wifi_text);
    lv_obj_align(s_wifi, LV_ALIGN_RIGHT_MID, 0, 0);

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
        if (msg.kind == UI_MSG_WIFI) {
            /* WiFi updates never end the splash early; remember the text until the chat opens */
            snprintf(s_wifi_text, sizeof(s_wifi_text), "%s", msg.text);
            if (s_wifi) {
                lv_label_set_text(s_wifi, s_wifi_text);
            }
            continue;
        }
        chat_open();    /* anything to show ends the splash early */
        if (msg.kind == UI_MSG_STATUS) {
            lv_label_set_text(s_status, msg.text);
        } else {
            message_add(msg.text, msg.kind == UI_MSG_USER ? UI_ROLE_USER : UI_ROLE_ASSISTANT);
        }
    }
}

static void UI_MAYBE_UNUSED splash_hold_cb(lv_timer_t *timer)
{
    lv_timer_delete(timer);
    chat_open();
}

#if CONFIG_EXAMPLE_UI_SELFTEST
#define UI_TEST_PERIOD_MS   500
#define UI_SNAP_SCALE       2   /* snapshots are dumped at half resolution */

static lv_obj_t *s_fill;        /* full-screen object used for the colour probe */

/* Write the screen to the log: half-resolution RGB565 pixels, base64, 76 characters per line.
   Run the serial monitor while this runs; a blocking console slows the LVGL task down. */
static void snapshot_dump(int index)
{
    lv_obj_t *scr = lv_screen_active();
    lv_obj_update_layout(scr);
    lv_draw_buf_t *shot = lv_snapshot_take(scr, LV_COLOR_FORMAT_RGB565);
    if (!shot) {
        ESP_LOGW(TAG, "SNAP %d: snapshot failed", index);
        return;
    }
    int32_t w = shot->header.w / UI_SNAP_SCALE;
    int32_t h = shot->header.h / UI_SNAP_SCALE;
    uint8_t *sub = malloc(w * h * 2);
    if (!sub) {
        ESP_LOGW(TAG, "SNAP %d: out of memory", index);
        lv_draw_buf_destroy(shot);
        return;
    }
    for (int32_t y = 0; y < h; y++) {
        const uint8_t *line = shot->data + (y * UI_SNAP_SCALE) * shot->header.stride;
        for (int32_t x = 0; x < w; x++) {
            sub[(y * w + x) * 2] = line[x * UI_SNAP_SCALE * 2];
            sub[(y * w + x) * 2 + 1] = line[x * UI_SNAP_SCALE * 2 + 1];
        }
    }
    lv_draw_buf_destroy(shot);

    static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    printf("SNAP %d BEGIN %d %d\n", index, (int)w, (int)h);
    size_t total = (size_t)(w * h * 2);
    for (size_t i = 0; i < total; i += 57) {    /* 57 bytes make 76 characters */
        size_t n = total - i < 57 ? total - i : 57;
        for (size_t j = 0; j < n; j += 3) {
            uint8_t a = sub[i + j];
            uint8_t b = j + 1 < n ? sub[i + j + 1] : 0;
            uint8_t c = j + 2 < n ? sub[i + j + 2] : 0;
            putchar(b64[a >> 2]);
            putchar(b64[((a & 0x03) << 4) | (b >> 4)]);
            putchar(j + 1 < n ? b64[((b & 0x0F) << 2) | (c >> 6)] : '=');
            putchar(j + 2 < n ? b64[c & 0x3F] : '=');
        }
        putchar('\n');
    }
    printf("SNAP %d END\n", index);
    free(sub);
    ESP_LOGI(TAG, "SNAP %d: %dx%d written", index, (int)w, (int)h);
}

/* Every 500 ms: green, blue, white over the red that was set at start, then the splash,
   a conversation with the greeting, and a conversation with sample messages. */
static void selftest_cb(lv_timer_t *timer)
{
    static const uint32_t colors[] = {0x00FF00, 0x0000FF, 0xFFFFFF};
    static int step = 0;
    switch (step++) {
    case 0:
    case 1:
    case 2:
        lv_obj_set_style_bg_color(s_fill, lv_color_hex(colors[step - 1]), 0);
        break;
    case 3:
        lv_obj_delete(s_fill);
        splash_show();
        break;
    case 4:
        snapshot_dump(1);
        break;
    case 5:
        chat_open();
        break;
    case 6:
        snapshot_dump(2);
        break;
    case 7:
        /* Through the public queue, exactly as the speech task does it */
        ui_add_message(UI_ROLE_USER, "Turn on the light");
        ui_add_message(UI_ROLE_ASSISTANT, "Turn on the light");
        ui_add_message(UI_ROLE_USER, "Set the temperature to twenty three degrees");
        ui_add_message(UI_ROLE_ASSISTANT, "Twenty three degrees");
        ui_add_message(UI_ROLE_USER, "Change the color to red");
        ui_add_message(UI_ROLE_ASSISTANT, "Red color");
        ui_add_message(UI_ROLE_USER, "Sing a song");
        ui_set_status(UI_STATUS_LISTENING);
        break;
    case 8:
        snapshot_dump(3);
        lv_timer_delete(timer);
        break;
    default:
        break;
    }
}
#endif /* CONFIG_EXAMPLE_UI_SELFTEST */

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

void ui_set_wifi(const char *text)
{
    enqueue(UI_MSG_WIFI, text);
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
#if CONFIG_EXAMPLE_UI_SELFTEST
    /* Colour probe first: red now, the rest from the self-test timer */
    s_fill = box_create(lv_screen_active());
    lv_obj_set_size(s_fill, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(s_fill, lv_color_hex(0xFF0000), 0);
    lv_obj_set_style_bg_opa(s_fill, LV_OPA_COVER, 0);
    lv_timer_create(selftest_cb, UI_TEST_PERIOD_MS, NULL);
#else
    splash_show();
    lv_timer_t *hold = lv_timer_create(splash_hold_cb, UI_SPLASH_HOLD_MS, NULL);
    lv_timer_set_repeat_count(hold, 1);
#endif
    lv_timer_create(poll_cb, UI_POLL_MS, NULL);
    lvgl_port_unlock();

#if CONFIG_EXAMPLE_UI_SELFTEST
    ESP_LOGI(TAG, "Self-test running: colour probe, splash, snapshots");
#else
    ESP_LOGI(TAG, "Splash shown, conversation opens in %d ms", UI_SPLASH_HOLD_MS);
#endif
    return ESP_OK;
}

#endif /* CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD */
