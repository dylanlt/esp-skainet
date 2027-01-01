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
#include "freertos/task.h"

#include "me_tell_me_a_joke.h"
#include "me_sing_a_song.h"
#include "me_play_news_channel.h"
#include "me_turn_on_my_soundbox.h"
#include "me_turn_off_my_soundbox.h"
#include "me_highest_volume.h"
#include "me_lowest_volume.h"
#include "me_increase_volume.h"
#include "me_decrease_the_volume.h"
#include "me_turn_on_the_TV.h"
#include "me_turn_off_the_TV.h"
#include "me_make_me_a_tea.h"
#include "me_make_me_a_coffee.h"
#include "me_turn_on_the_light.h"
#include "me_turn_off_the_light.h"
#include "me_red_color.h"
#include "me_green_color.h"
#include "me_turn_on_all_the_light.h"
#include "me_turn_off_all_the_light.h"
#include "me_turn_on_the_air_conditioner.h"
#include "me_turn_off_the_air_conditioner.h"
#include "me_16_degress.h"
#include "me_17_degrees.h"
#include "me_18_degrees.h"
#include "me_19_degrees.h"
#include "me_20_degrees.h"
#include "me_21_degrees.h"
#include "me_22_degrees.h"
#include "me_23_degrees.h"
#include "me_24_degrees.h"
#include "me_25_degrees.h"
#include "me_26_degrees.h"
#include "esp_board_init.h"
#include "wake_up_prompt_tone.h"
#include "speech_commands_action.h"

extern int detect_flag;

typedef struct {
    char* name;
    const uint16_t* data;
    int length;
} dac_audio_item_t;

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

dac_audio_item_t playlist[] = {
    // {"ie_kaiji.h", (uint16_t*)ie_kaiji, sizeof(ie_kaiji)},
    {"wake_up_prompt_tone", (uint16_t*)wake_up_prompt_tone, sizeof(wake_up_prompt_tone)},
    {"me_tell_me_a_joke", (uint16_t*)me_tell_me_a_joke, sizeof(me_tell_me_a_joke)},
    {"me_sing_a_song", (uint16_t*)me_sing_a_song, sizeof(me_sing_a_song)},
    {"me_play_news_channel", (uint16_t*)me_play_news_channel, sizeof(me_play_news_channel)},
    {"me_turn_on_my_soundbox", (uint16_t*)me_turn_on_my_soundbox, sizeof(me_turn_on_my_soundbox)},
    {"me_turn_off_my_soundbox", (uint16_t*)me_turn_off_my_soundbox, sizeof(me_turn_off_my_soundbox)},
    {"me_highest_volume", (uint16_t*)me_highest_volume, sizeof(me_highest_volume)},
    {"me_lowest_volume", (uint16_t*)me_lowest_volume, sizeof(me_lowest_volume)},
    {"me_increase_volume", (uint16_t*)me_increase_volume, sizeof(me_increase_volume)},
    {"me_decrease_the_volume", (uint16_t*)me_decrease_the_volume, sizeof(me_decrease_the_volume)},
    {"me_turn_on_the_TV", (uint16_t*)me_turn_on_the_TV, sizeof(me_turn_on_the_TV)},
    {"me_turn_off_the_TV", (uint16_t*)me_turn_off_the_TV, sizeof(me_turn_off_the_TV)},
    {"me_make_me_a_tea", (uint16_t*)me_make_me_a_tea, sizeof(me_make_me_a_tea)},
    {"me_make_me_a_coffee", (uint16_t*)me_make_me_a_coffee, sizeof(me_make_me_a_coffee)},
    {"me_turn_on_the_light", (uint16_t*)me_turn_on_the_light, sizeof(me_turn_on_the_light)},
    {"me_turn_off_the_light", (uint16_t*)me_turn_off_the_light, sizeof(me_turn_off_the_light)},
    {"me_red_color", (uint16_t*)me_red_color, sizeof(me_red_color)},
    {"me_green_color", (uint16_t*)me_green_color, sizeof(me_green_color)},
    {"me_turn_on_all_the_light", (uint16_t*)me_turn_on_all_the_light, sizeof(me_turn_on_all_the_light)},
    {"me_turn_off_all_the_light", (uint16_t*)me_turn_off_all_the_light, sizeof(me_turn_off_all_the_light)},
    {"me_turn_on_the_air_conditioner", (uint16_t*)me_turn_on_the_air_conditioner, sizeof(me_turn_on_the_air_conditioner)},
    {"me_turn_off_the_air_conditioner", (uint16_t*)me_turn_off_the_air_conditioner, sizeof(me_turn_off_the_air_conditioner)},
    {"me_16_degress", (uint16_t*)me_16_degress, sizeof(me_16_degress)},
    {"me_17_degrees", (uint16_t*)me_17_degrees, sizeof(me_17_degrees)},
    {"me_18_degrees", (uint16_t*)me_18_degrees, sizeof(me_18_degrees)},
    {"me_19_degrees", (uint16_t*)me_19_degrees, sizeof(me_19_degrees)},
    {"me_20_degrees", (uint16_t*)me_20_degrees, sizeof(me_20_degrees)},
    {"me_21_degrees", (uint16_t*)me_21_degrees, sizeof(me_21_degrees)},
    {"me_22_degrees", (uint16_t*)me_22_degrees, sizeof(me_22_degrees)},
    {"me_23_degrees", (uint16_t*)me_23_degrees, sizeof(me_23_degrees)},
    {"me_24_degrees", (uint16_t*)me_24_degrees, sizeof(me_24_degrees)},
    {"me_25_degrees", (uint16_t*)me_25_degrees, sizeof(me_25_degrees)},
    {"me_26_degrees", (uint16_t*)me_26_degrees, sizeof(me_26_degrees)},
};

/* The prompt clips are 8 kHz mono 16-bit PCM while the boards play at 16 kHz, so
   they are upsampled by two (linear interpolation) to play at natural speed.
   gain is in percent: the wake-up tone is recorded about 7 dB louder than the
   spoken replies, so it is attenuated to keep small amplifiers clean. */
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
    play_prompt(playlist[0].data, playlist[0].length, 40);
}

/* Text for the screen, indexed by command ID. The replies are hand-written wording for what the
   recordings say; correct them here if a recording differs. */
static const struct {
    const char *command;
    const char *reply;
} command_text[] = {
    {"Tell me a joke", "OK, here's a joke for you."},
    {"Sing a song", "OK, let me sing you a song."},
    {"Play news channel", "OK, playing the news channel."},
    {"Turn on my soundbox", "OK, your soundbox is on."},
    {"Turn off my soundbox", "OK, your soundbox is off."},
    {"Highest volume", "OK, volume at maximum."},
    {"Lowest volume", "OK, volume at minimum."},
    {"Increase the volume", "OK, turning the volume up."},
    {"Decrease the volume", "OK, turning the volume down."},
    {"Turn on the TV", "OK, the TV is on."},
    {"Turn off the TV", "OK, the TV is off."},
    {"Make me a tea", "OK, your tea is coming."},
    {"Make me a coffee", "OK, your coffee is coming."},
    {"Turn on the light", "OK, the light is on."},
    {"Turn off the light", "OK, the light is off."},
    {"Change the color to red", "OK, changing the color to red."},
    {"Change the color to green", "OK, changing the color to green."},
    {"Turn on all the lights", "OK, all the lights are on."},
    {"Turn off all the lights", "OK, all the lights are off."},
    {"Turn on the air conditioner", "OK, the air conditioner is on."},
    {"Turn off the air conditioner", "OK, the air conditioner is off."},
    {"Set the temperature to 16 degrees", "OK, setting the temperature to 16 degrees."},
    {"Set the temperature to 17 degrees", "OK, setting the temperature to 17 degrees."},
    {"Set the temperature to 18 degrees", "OK, setting the temperature to 18 degrees."},
    {"Set the temperature to 19 degrees", "OK, setting the temperature to 19 degrees."},
    {"Set the temperature to 20 degrees", "OK, setting the temperature to 20 degrees."},
    {"Set the temperature to 21 degrees", "OK, setting the temperature to 21 degrees."},
    {"Set the temperature to 22 degrees", "OK, setting the temperature to 22 degrees."},
    {"Set the temperature to 23 degrees", "OK, setting the temperature to 23 degrees."},
    {"Set the temperature to 24 degrees", "OK, setting the temperature to 24 degrees."},
    {"Set the temperature to 25 degrees", "OK, setting the temperature to 25 degrees."},
    {"Set the temperature to 26 degrees", "OK, setting the temperature to 26 degrees."},
};

/* playlist[0] is the wake-up tone, so reply clip n is playlist[n + 1] */
#define REPLY_COUNT ((int)(sizeof(playlist) / sizeof(playlist[0]) - 1))
#define TEXT_COUNT ((int)(sizeof(command_text) / sizeof(command_text[0])))

/* The screen text must cover exactly the commands that have a reply clip */
_Static_assert(REPLY_COUNT == TEXT_COUNT, "command_text[] must have one entry per reply clip");

const char *speech_command_text(int command_id)
{
    return command_id >= 0 && command_id < TEXT_COUNT ? command_text[command_id].command : "Unknown command";
}

const char *speech_command_reply(int command_id)
{
    return command_id >= 0 && command_id < TEXT_COUNT ? command_text[command_id].reply : "Unknown command";
}

void speech_commands_action(int command_id)
{
    /* The recogniser can be given more commands than there are reply clips for */
    if (command_id < 0 || command_id >= REPLY_COUNT) {
        printf("No reply clip for command %d\n", command_id);
        return;
    }
    play_prompt(playlist[command_id + 1].data, playlist[command_id + 1].length, 100);
}