/* SPDX-License-Identifier: MIT
 * What the tester shows, with no Zephyr in it so it also runs on a PC
 * (tester/sim). */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define T_LEDS 27
#define T_KEYS 21
#define T_FIRST_KEY_LED 6 /* the first 6 of the chain are underglow */

#define T_COLOR_MS 2000
#define T_STEP_MS 600
#define T_END_MS 1800
#define T_WALK_START (4 * T_COLOR_MS)
#define T_CYCLE_MS (T_WALK_START + T_LEDS * T_STEP_MS + T_END_MS)
#define T_KEYS_BACK_MS 15000 /* key test -> LED cycle */
#define T_STUCK_MS 10000

#define T_FB_W 128
#define T_FB_SIZE (128 * 32 / 8)

struct t_rgb {
    uint8_t r, g, b;
};

struct tester {
    bool right;
    bool strip_error;
    bool keys_mode;
    uint32_t cycle_start;
    uint32_t last_key;
    int8_t last_led;            /* -1: none yet */
    uint32_t held, passed;      /* bit = LED index */
    uint32_t since[T_LEDS];     /* when each held key went down */
};

void t_init(struct tester *t, bool right, uint32_t now);
/* LED index of a ZMK key position, -1 if it is not on this half. */
int t_led_of_position(bool right, uint32_t position);
void t_key(struct tester *t, uint32_t position, bool pressed, uint32_t now);
/* fb: SSD1306 page layout (128x32), bit set = lit. Portrait, read upright. */
void t_render(struct tester *t, uint32_t now, struct t_rgb leds[T_LEDS], uint8_t fb[T_FB_SIZE]);
