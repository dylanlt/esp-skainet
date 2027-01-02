/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_board_init.h"
#include "wake_up_prompt_tone.h"
#include "speech_commands_action.h"

extern int detect_flag;

#if defined CONFIG_ESP32_S3_KORVO_1_V4_0_BOARD
#include "led_strip.h"
#define EXAMPLE_CHASE_SPEED_MS (10)
led_strip_handle_t strip = NULL;
void led_Task(void *arg)
{
    const led_strip_config_t led_config = {
        .strip_gpio_num = 19,
        .max_leds = 12,
        .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB,
        .led_model = LED_MODEL_WS2812,
    };
    const led_strip_rmt_config_t rmt_config = {}; // default
    led_strip_new_rmt_device(&led_config, &rmt_config, &strip);
    if (!strip) {
        printf("install WS2812 driver failed\n");
    }
    // Clear LED strip (turn off all LEDs)
    ESP_ERROR_CHECK(led_strip_clear(strip));
    for (int j = 0; j < 12; j += 1) {
        ESP_ERROR_CHECK(led_strip_set_pixel(strip, j, 50, 50, 50));
    }
    // Flush RGB values to LEDs
    ESP_ERROR_CHECK(led_strip_refresh(strip));
    while (1) {
        for (int i = 0; i < 100; i++) {
            for (int j = 0; j < 12; j += 1) {
                // Build RGB values
                ESP_ERROR_CHECK(led_strip_set_pixel(strip, j, 100 * detect_flag, 0.5 * i * 0, 0.5 * i * (1 - detect_flag)));
                // Flush RGB values to LEDs
                ESP_ERROR_CHECK(led_strip_refresh(strip));
            }
            vTaskDelay(pdMS_TO_TICKS(EXAMPLE_CHASE_SPEED_MS));
        }

        for (int i = 100; i > 0; i--) {
            for (int j = 0; j < 12; j += 1) {
                // Build RGB values
                ESP_ERROR_CHECK(led_strip_set_pixel(strip, j, 100 * detect_flag, 0.5 * i * 0, 0.5 * i * (1 - detect_flag)));
                ESP_ERROR_CHECK(led_strip_refresh(strip));
            }
            vTaskDelay(pdMS_TO_TICKS(EXAMPLE_CHASE_SPEED_MS));
        }
        vTaskDelay(pdMS_TO_TICKS(EXAMPLE_CHASE_SPEED_MS));
    }
}
#endif

/* The rover phrases. `phrase` is what the recogniser is given and what goes into the UDP
   datagram (lower-case letters); `text` is what the screen shows. The index is the command id. */
static const struct {
    const char *phrase;
    const char *text;
} commands[] = {
    {"go forward", "Go forward"},
    {"go back", "Go back"},
    {"move left", "Move left"},      /* strafe is not recognised by the model; "move" slides */
    {"move right", "Move right"},
    {"spin left", "Spin left"},
    {"spin right", "Spin right"},
    {"stop", "Stop"},
};
#define COMMAND_COUNT ((int)(sizeof(commands) / sizeof(commands[0])))

/* What the screen shows as the reply to every command; the speaker plays a tone instead */
#define REPLY_TEXT "OK"

/* The wake-up clip is 8 kHz mono 16-bit PCM while the boards play at 16 kHz, so it is upsampled
   by two (linear interpolation) to play at natural speed. gain is in percent: the clip is
   recorded about 7 dB louder than a spoken reply would be, so it is attenuated to keep small
   amplifiers clean. */
static void play_prompt(const uint16_t *data, int length, int gain)
{
    static int16_t out[1024];
    const int16_t *in = (const int16_t *)data;
    int samples = length / sizeof(int16_t);
    for (int i = 0; i < samples; i += 512) {
        int n = samples - i < 512 ? samples - i : 512;
        for (int j = 0; j < n; j++) {
            int16_t cur = in[i + j];
            int16_t prev = (i + j) > 0 ? in[i + j - 1] : cur;
            out[2 * j] = (int16_t)((prev + ((int)cur - prev) / 2) * gain / 100);
            out[2 * j + 1] = (int16_t)(cur * gain / 100);
        }
        esp_audio_play(out, n * 2 * sizeof(int16_t), portMAX_DELAY);
    }
}

void wake_up_action(void)
{
    play_prompt((const uint16_t *)wake_up_prompt_tone, sizeof(wake_up_prompt_tone), 40);
}

/* Reply to every rover command: a two-note confirmation tone synthesised here, so there is no
   clip to record, convert or license. The board plays 16 kHz mono 16-bit. Each note gets an
   8 ms attack and release so it does not click; TONE_PEAK is the peak in percent of full scale. */
#define TONE_RATE 16000
#define TONE_PEAK 30
#define TONE_PI   3.14159265f
static void play_confirm_tone(void)
{
    static const struct { int freq; int ms; } notes[] = { {880, 80}, {1319, 110} };
    static int16_t out[512];
    const int ramp = TONE_RATE * 8 / 1000;
    for (int n = 0; n < (int)(sizeof(notes) / sizeof(notes[0])); n++) {
        int total = TONE_RATE * notes[n].ms / 1000;
        float step = 2.0f * TONE_PI * notes[n].freq / TONE_RATE;
        for (int i = 0; i < total; i += 512) {
            int count = total - i < 512 ? total - i : 512;
            for (int j = 0; j < count; j++) {
                int k = i + j;
                float env = 1.0f;    /* raised cosine attack and release, flat in between */
                if (k < ramp) {
                    env = 0.5f - 0.5f * cosf(TONE_PI * k / ramp);
                } else if (k > total - ramp) {
                    env = 0.5f - 0.5f * cosf(TONE_PI * (total - k) / ramp);
                }
                out[j] = (int16_t)(sinf(step * k) * env * 32767 * TONE_PEAK / 100);
            }
            esp_audio_play(out, count * sizeof(int16_t), portMAX_DELAY);
        }
    }
}

int speech_command_count(void)
{
    return COMMAND_COUNT;
}

const char *speech_command_phrase(int command_id)
{
    return command_id >= 0 && command_id < COMMAND_COUNT ? commands[command_id].phrase : "unknown";
}

const char *speech_command_text(int command_id)
{
    return command_id >= 0 && command_id < COMMAND_COUNT ? commands[command_id].text : "Unknown command";
}

const char *speech_command_reply(int command_id)
{
    return command_id >= 0 && command_id < COMMAND_COUNT ? REPLY_TEXT : "Unknown command";
}

void speech_commands_action(int command_id)
{
    if (command_id < 0 || command_id >= COMMAND_COUNT) {
        printf("No reply for command %d\n", command_id);
        return;
    }
    play_confirm_tone();
}
