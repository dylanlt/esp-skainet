/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#include "wifi_link.h"

#if CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esp_wifi_default.h"
#include "lwip/sockets.h"
#include "nvs_flash.h"

#include "ui.h"

#define WIFI_RETRY_MS        1000
#define WIFI_TEXT_CONNECTING "WiFi..."
#define WIFI_TEXT_UP         "WiFi"
#define WIFI_TEXT_OFF        "no WiFi"

static const char *TAG = "wifi_link";

static volatile int s_sock = -1;            /* UDP socket, -1 while the link is down */
static struct sockaddr_in s_dest;           /* where datagrams go */
static esp_timer_handle_t s_retry_timer;    /* one-shot reconnect timer */

static void retry_cb(void *arg)
{
    (void) arg;
    ESP_LOGI(TAG, "Reconnecting");
    esp_wifi_connect();
}

static void udp_open(void)
{
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "UDP socket failed (errno %d)", errno);
        return;
    }
    int one = 1;
    setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &one, sizeof(one));
    s_sock = sock;
}

static void udp_close(void)
{
    int sock = s_sock;
    s_sock = -1;
    if (sock >= 0) {
        close(sock);
    }
}

static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void) arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        ESP_LOGI(TAG, "Joining %s", CONFIG_EXAMPLE_WIFI_SSID);
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *event = data;
        ESP_LOGW(TAG, "Disconnected (reason %d), retrying in %d ms", event->reason, WIFI_RETRY_MS);
        udp_close();
        ui_set_wifi(WIFI_TEXT_CONNECTING);
        if (s_retry_timer) {
            esp_timer_start_once(s_retry_timer, WIFI_RETRY_MS * 1000);
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = data;
        udp_open();
        ui_set_wifi(WIFI_TEXT_UP);
        ESP_LOGI(TAG, "WiFi connected, IP " IPSTR ", free internal heap %u bytes, free PSRAM %u bytes",
                 IP2STR(&event->ip_info.ip), (unsigned) heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned) heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    }
}

static esp_err_t wifi_link_init(void)
{
    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "netif init failed");

    esp_err_t ret = esp_event_loop_create_default();
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "event loop init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_RETURN_ON_FALSE(esp_netif_create_default_wifi_sta() != NULL, ESP_FAIL, TAG, "station netif failed");

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&init_cfg), TAG, "esp_wifi_init failed");
    ESP_RETURN_ON_ERROR(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL),
                        TAG, "WIFI_EVENT handler failed");
    ESP_RETURN_ON_ERROR(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL),
                        TAG, "IP_EVENT handler failed");

    const esp_timer_create_args_t timer_args = {
        .callback = retry_cb,
        .name = "wifi_retry",
    };
    ESP_RETURN_ON_ERROR(esp_timer_create(&timer_args, &s_retry_timer), TAG, "retry timer failed");

    wifi_config_t wifi_cfg = {0};
    strlcpy((char *) wifi_cfg.sta.ssid, CONFIG_EXAMPLE_WIFI_SSID, sizeof(wifi_cfg.sta.ssid));
    strlcpy((char *) wifi_cfg.sta.password, CONFIG_EXAMPLE_WIFI_PASSWORD, sizeof(wifi_cfg.sta.password));
    wifi_cfg.sta.threshold.authmode = strlen(CONFIG_EXAMPLE_WIFI_PASSWORD) ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    wifi_cfg.sta.pmf_cfg.capable = true;
    wifi_cfg.sta.pmf_cfg.required = false;

    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG, "set mode failed");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &wifi_cfg), TAG, "set config failed");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "start failed");
    ESP_RETURN_ON_ERROR(esp_wifi_set_ps(WIFI_PS_NONE), TAG, "set power save failed");
    return ESP_OK;
}

esp_err_t wifi_link_start(void)
{
    if (strlen(CONFIG_EXAMPLE_WIFI_SSID) == 0) {
        ESP_LOGW(TAG, "No WiFi SSID configured; WiFi link off");
        ui_set_wifi(WIFI_TEXT_OFF);
        return ESP_ERR_INVALID_STATE;
    }

    esp_ip4_addr_t dest;
    esp_err_t ret = esp_netif_str_to_ip4(CONFIG_EXAMPLE_WIFI_UDP_HOST, &dest);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "UDP destination '%s' is not an IPv4 address", CONFIG_EXAMPLE_WIFI_UDP_HOST);
        ui_set_wifi(WIFI_TEXT_OFF);
        return ret;
    }
    memset(&s_dest, 0, sizeof(s_dest));
    s_dest.sin_family = AF_INET;
    s_dest.sin_port = htons(CONFIG_EXAMPLE_WIFI_UDP_PORT);
    s_dest.sin_addr.s_addr = dest.addr;

    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS partition needs erasing (%s)", esp_err_to_name(ret));
        ret = nvs_flash_erase();
        if (ret == ESP_OK) {
            ret = nvs_flash_init();
        }
    }
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "NVS init failed: %s", esp_err_to_name(ret));
        ui_set_wifi(WIFI_TEXT_OFF);
        return ret;
    }

    ui_set_wifi(WIFI_TEXT_CONNECTING);
    ret = wifi_link_init();
    if (ret != ESP_OK) {
        ui_set_wifi(WIFI_TEXT_OFF);
        return ret;
    }
    return ESP_OK;
}

void wifi_link_send_command(int command_id, const char *text)
{
    int sock = s_sock;
    if (sock < 0) {
        return;     /* link down: the command is simply not sent */
    }
    char msg[128];
    int len = snprintf(msg, sizeof(msg), "CMD %d %s\n", command_id, text ? text : "");
    if (len <= 0) {
        return;
    }
    if (len >= (int) sizeof(msg)) {
        len = sizeof(msg) - 1;
    }
    int sent = sendto(sock, msg, len, MSG_DONTWAIT, (struct sockaddr *) &s_dest, sizeof(s_dest));
    if (sent < 0) {
        ESP_LOGW(TAG, "UDP send failed (errno %d)", errno);
    }
}

#endif /* CONFIG_ESP32_S3_LC_S3_WIFI_1_54TFT_BOARD */
