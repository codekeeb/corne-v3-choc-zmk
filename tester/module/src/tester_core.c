/* SPDX-License-Identifier: MIT */
#include <string.h>

#include "tester_core.h"

/* Levels are low on purpose: all 27 LEDs hang from the controller. */
static const struct t_rgb WHITE = {20, 20, 20}, RED = {40, 0, 0}, GREEN = {0, 40, 0},
                          BLUE = {0, 0, 40}, DIM_GREEN = {0, 8, 0}, DIM_BLUE = {0, 0, 10},
                          DIM_WHITE = {4, 4, 4}, NEW = {40, 40, 40};

/* PCB reference of each LED in chain order, from the DOUT->DIN nets of the
 * corne-chocolate board. Both halves are the same PCB, turned over. */
static const uint8_t ref[T_LEDS] = {24, 23, 22, 25, 26, 27, 21, 18, 12, 6,  5,  11, 17, 20,
                                    19, 16, 10, 4,  3,  9,  15, 14, 8,  2,  1,  7,  13};

/* Chain index by row and column, outer column first. */
static const uint8_t led_at[3][6] = {
    {24, 23, 18, 17, 10, 9}, {25, 22, 19, 16, 11, 8}, {26, 21, 20, 15, 12, 7}};
static const uint8_t led_thumb[3] = {14, 13, 6};

/* Keycap legends, outer column first in both halves. */
static const char *const name_at[2][3][6] = {
    {{"TAB", "Q", "W", "E", "R", "T"},
     {"CTRL", "A", "S", "D", "F", "G"},
     {"SHIFT", "Z", "X", "C", "V", "B"}},
    {{"BKSP", "P", "O", "I", "U", "Y"},
     {"'", ";", "L", "K", "J", "H"},
     {"ESC", "/", ".", ",", "M", "N"}}};
static const char *const name_thumb[2][3] = {{"GUI", "LOWER", "SPACE"},
                                             {"ALT", "RAISE", "ENTER"}};

int t_led_of_position(bool right, uint32_t p) {
    if (p < 36) {
        uint32_t row = p / 12, col = p % 12;

        if ((col >= 6) != right) {
            return -1;
        }
        return led_at[row][right ? 11 - col : col];
    }
    if (p < 42 && (p >= 39) == right) {
        return led_thumb[right ? 41 - p : p - 36];
    }
    return -1;
}

static const char *led_name(bool right, int led) {
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 6; c++) {
            if (led_at[r][c] == led) {
                return name_at[right][r][c];
            }
        }
        if (led_thumb[r] == led) {
            return name_thumb[right][r];
        }
    }
    return "UNDER";
}

/* ---- drawing: 32 wide x 128 tall, turned into the panel's 128 x 32 ---- */

static void px(uint8_t *fb, int x, int y) {
    if (x < 0 || x > 31 || y < 0 || y > 127) {
        return;
    }
    fb[(127 - y) + (x / 8) * T_FB_W] |= 1 << (x % 8);
}

static void box(uint8_t *fb, int x, int y, int w, int h) {
    for (int i = 0; i < w; i++) {
        for (int j = 0; j < h; j++) {
            px(fb, x + i, y + j);
        }
    }
}

/* 5x7, one byte per column, bit 0 on top. */
static const struct {
    char c;
    uint8_t col[5];
} font[] = {
    {'0', {0x3E, 0x51, 0x49, 0x45, 0x3E}}, {'1', {0x00, 0x42, 0x7F, 0x40, 0x00}},
    {'2', {0x42, 0x61, 0x51, 0x49, 0x46}}, {'3', {0x21, 0x41, 0x45, 0x4B, 0x31}},
    {'4', {0x18, 0x14, 0x12, 0x7F, 0x10}}, {'5', {0x27, 0x45, 0x45, 0x45, 0x39}},
    {'6', {0x3C, 0x4A, 0x49, 0x49, 0x30}}, {'7', {0x01, 0x71, 0x09, 0x05, 0x03}},
    {'8', {0x36, 0x49, 0x49, 0x49, 0x36}}, {'9', {0x06, 0x49, 0x49, 0x29, 0x1E}},
    {'A', {0x7E, 0x11, 0x11, 0x11, 0x7E}}, {'B', {0x7F, 0x49, 0x49, 0x49, 0x36}},
    {'C', {0x3E, 0x41, 0x41, 0x41, 0x22}}, {'D', {0x7F, 0x41, 0x41, 0x22, 0x1C}},
    {'E', {0x7F, 0x49, 0x49, 0x49, 0x41}}, {'F', {0x7F, 0x09, 0x09, 0x09, 0x01}},
    {'G', {0x3E, 0x41, 0x49, 0x49, 0x7A}}, {'H', {0x7F, 0x08, 0x08, 0x08, 0x7F}},
    {'I', {0x00, 0x41, 0x7F, 0x41, 0x00}}, {'J', {0x20, 0x40, 0x41, 0x3F, 0x01}},
    {'K', {0x7F, 0x08, 0x14, 0x22, 0x41}}, {'L', {0x7F, 0x40, 0x40, 0x40, 0x40}},
    {'M', {0x7F, 0x02, 0x0C, 0x02, 0x7F}}, {'N', {0x7F, 0x04, 0x08, 0x10, 0x7F}},
    {'O', {0x3E, 0x41, 0x41, 0x41, 0x3E}}, {'P', {0x7F, 0x09, 0x09, 0x09, 0x06}},
    {'Q', {0x3E, 0x41, 0x51, 0x21, 0x5E}}, {'R', {0x7F, 0x09, 0x19, 0x29, 0x46}},
    {'S', {0x46, 0x49, 0x49, 0x49, 0x31}}, {'T', {0x01, 0x01, 0x7F, 0x01, 0x01}},
    {'U', {0x3F, 0x40, 0x40, 0x40, 0x3F}}, {'V', {0x1F, 0x20, 0x40, 0x20, 0x1F}},
    {'W', {0x3F, 0x40, 0x38, 0x40, 0x3F}}, {'X', {0x63, 0x14, 0x08, 0x14, 0x63}},
    {'Y', {0x07, 0x08, 0x70, 0x08, 0x07}}, {'Z', {0x61, 0x51, 0x49, 0x45, 0x43}},
    {'/', {0x20, 0x10, 0x08, 0x04, 0x02}}, {';', {0x00, 0x56, 0x36, 0x00, 0x00}},
    {'.', {0x00, 0x60, 0x60, 0x00, 0x00}}, {',', {0x00, 0x50, 0x30, 0x00, 0x00}},
    {'\'', {0x00, 0x05, 0x03, 0x00, 0x00}},
};

static void glyph(uint8_t *fb, int x, int y, char c, int scale) {
    for (unsigned int i = 0; i < sizeof(font) / sizeof(font[0]); i++) {
        if (font[i].c != c) {
            continue;
        }
        for (int cx = 0; cx < 5; cx++) {
            for (int cy = 0; cy < 7; cy++) {
                if (font[i].col[cx] & (1 << cy)) {
                    box(fb, x + cx * scale, y + cy * scale, scale, scale);
                }
            }
        }
    }
}

/* Centred line. */
static void text(uint8_t *fb, int y, const char *s, int scale) {
    int gap = scale == 1 ? 1 : 2;
    int n = strlen(s);
    int x = (32 - (n * 5 * scale + (n - 1) * gap)) / 2;

    for (int i = 0; i < n; i++) {
        glyph(fb, x + i * (5 * scale + gap), y, s[i], scale);
    }
}

/* [prefix]value, no leading zeros. */
static void number(uint8_t *fb, int y, const char *prefix, int value, int scale) {
    char s[8];
    int n = strlen(prefix);

    memcpy(s, prefix, n);
    if (value > 9) {
        s[n++] = '0' + value / 10;
    }
    s[n++] = '0' + value % 10;
    s[n] = 0;
    text(fb, y, s, scale);
}

/* ---- behaviour ---- */

static int count(uint32_t bits) {
    int n = 0;

    for (; bits; bits &= bits - 1) {
        n++;
    }
    return n;
}

void t_init(struct tester *t, bool right, uint32_t now) {
    memset(t, 0, sizeof(*t));
    t->right = right;
    t->cycle_start = now;
    t->last_led = -1;
}

void t_key(struct tester *t, uint32_t position, bool pressed, uint32_t now) {
    int led = t_led_of_position(t->right, position);

    if (led < 0) {
        return;
    }
    if (pressed) {
        t->held |= 1u << led;
        t->since[led] = now;
        t->last_led = led;
    } else if (t->held & (1u << led)) {
        t->held &= ~(1u << led);
        /* Passed only once it has also come back up. */
        t->passed |= 1u << led;
    }
    t->keys_mode = true;
    t->last_key = now;
}

static void fill(struct t_rgb *leds, struct t_rgb c) {
    for (int i = 0; i < T_LEDS; i++) {
        leds[i] = c;
    }
}

static void draw_led(uint8_t *fb, bool right, int led) {
    number(fb, 30, "", led + 1, 3);
    text(fb, 54, "/27", 1);
    number(fb, 72, "L", ref[led], 1);
    text(fb, 86, led_name(right, led), 1);
}

void t_render(struct tester *t, uint32_t now, struct t_rgb leds[T_LEDS], uint8_t fb[T_FB_SIZE]) {
    static const char *const color_name[4] = {"WHITE", "RED", "GREEN", "BLUE"};
    const struct t_rgb color[4] = {WHITE, RED, GREEN, BLUE};

    if (t->keys_mode && now - t->last_key >= T_KEYS_BACK_MS) {
        t->keys_mode = false;
        t->cycle_start = now;
    }

    memset(fb, 0, T_FB_SIZE);
    text(fb, 0, t->right ? "RIGHT" : "LEFT", 1);
    box(fb, 0, 10, 32, 1);

    if (t->keys_mode) {
        for (int i = 0; i < T_LEDS; i++) {
            uint32_t bit = 1u << i;

            leds[i] = i < T_FIRST_KEY_LED ? DIM_WHITE
                      : t->held & bit     ? NEW
                      : t->passed & bit   ? GREEN
                                          : DIM_BLUE;
        }
        text(fb, 16, "KEYS", 1);
        number(fb, 30, "", count(t->passed), 3);
        text(fb, 54, "/21", 1);
        if (t->last_led >= 0) {
            number(fb, 72, "L", ref[t->last_led], 1);
            text(fb, 86, led_name(t->right, t->last_led), 1);
        }
        if (count(t->passed) == T_KEYS) {
            text(fb, 102, "ALL", 1);
            text(fb, 112, "OK", 1);
        }
    } else {
        uint32_t at = (now - t->cycle_start) % T_CYCLE_MS;

        if (at < T_WALK_START) {
            int c = at / T_COLOR_MS;

            fill(leds, color[c]);
            text(fb, 16, color_name[c], 1);
            number(fb, 30, "", T_LEDS, 3);
            text(fb, 54, "LEDS", 1);
        } else {
            int led = (at - T_WALK_START) / T_STEP_MS;

            if (led >= T_LEDS) {
                led = T_LEDS - 1;
            }
            fill(leds, (struct t_rgb){0, 0, 0});
            for (int i = 0; i < led; i++) {
                leds[i] = DIM_GREEN;
            }
            leds[led] = NEW;
            text(fb, 16, "STEP", 1);
            draw_led(fb, t->right, led);
        }
        /* A key that never comes back up: shorted or jammed switch. */
        for (int i = T_FIRST_KEY_LED; i < T_LEDS; i++) {
            if ((t->held & (1u << i)) && now - t->since[i] >= T_STUCK_MS) {
                text(fb, 102, "STUCK", 1);
                text(fb, 112, led_name(t->right, i), 1);
                break;
            }
        }
    }

    if (t->strip_error) {
        text(fb, 121, "SPI", 1);
    }
}
