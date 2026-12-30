/* SPDX-License-Identifier: MIT
 * Runs the tester logic on a PC: checks it and writes each screen as a PBM. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tester_core.h"

#define CHECK(c)                                                                                   \
    do {                                                                                           \
        if (!(c)) {                                                                                \
            printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c);                                     \
            exit(1);                                                                               \
        }                                                                                          \
        checks++;                                                                                  \
    } while (0)

static int checks;
static struct t_rgb leds[T_LEDS];
static uint8_t fb[T_FB_SIZE];

/* As seen on the panel: 128x32, byte = 8 rows, bit 0 on top; then turned
 * back to portrait the way the keyboard shows it. */
static void save(const char *name) {
    char path[64];
    snprintf(path, sizeof(path), "%s.pbm", name);
    FILE *f = fopen(path, "w");
    fprintf(f, "P1\n32 128\n");
    for (int y = 0; y < 128; y++) {
        for (int x = 0; x < 32; x++) {
            int X = 127 - y, Y = x;
            fprintf(f, "%d ", (fb[X + (Y / 8) * 128] >> (Y % 8)) & 1);
        }
        fprintf(f, "\n");
    }
    fclose(f);
}

static int lit(void) {
    int n = 0;
    for (int i = 0; i < T_LEDS; i++) {
        n += leds[i].r || leds[i].g || leds[i].b;
    }
    return n;
}

/* key-pixels of the real firmware (config/corne_left|right.overlay). */
static const int real[2][42] = {
    {24, 23, 18, 17, 10, 9,  -1, -1, -1, -1, -1, -1, 25, 22, 19, 16, 11, 8,  -1, -1, -1,
     -1, -1, -1, 26, 21, 20, 15, 12, 7,  -1, -1, -1, -1, -1, -1, 14, 13, 6,  -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, 9,  10, 17, 18, 23, 24, -1, -1, -1, -1, -1, -1, 8,  11, 16,
     19, 22, 25, -1, -1, -1, -1, -1, -1, 7,  12, 15, 20, 21, 26, -1, -1, -1, 6,  13, 14}};

int main(void) {
    char name[32];

    for (int right = 0; right < 2; right++) {
        struct tester t;
        uint32_t t0 = 4294960000u; /* also crosses the 32 bit wrap */
        const char *h = right ? "right" : "left";

        t_init(&t, right, t0);
        for (uint32_t ms = 0; ms < 3 * T_CYCLE_MS; ms += 40) {
            uint32_t at = ms % T_CYCLE_MS;
            t_render(&t, t0 + ms, leds, fb);
            if (at < T_WALK_START) {
                CHECK(lit() == T_LEDS);
            } else {
                int want = (at - T_WALK_START) / T_STEP_MS + 1;
                CHECK(lit() == (want > T_LEDS ? T_LEDS : want));
            }
            /* Current: never above 60 mA with 12 mA per channel. */
            int sum = 0;
            for (int i = 0; i < T_LEDS; i++) {
                sum += leds[i].r + leds[i].g + leds[i].b;
            }
            CHECK(sum * 12 / 255 < 80);
        }
        for (int c = 0; c < 4; c++) {
            t_render(&t, t0 + 3 * T_CYCLE_MS + c * T_COLOR_MS, leds, fb);
            snprintf(name, sizeof(name), "%s_a%d", h, c);
            save(name);
        }
        for (int i = 0; i < T_LEDS; i++) {
            t_render(&t, t0 + 3 * T_CYCLE_MS + T_WALK_START + i * T_STEP_MS, leds, fb);
            CHECK(leds[i].r && leds[i].g && leds[i].b);
            snprintf(name, sizeof(name), "%s_b%02d", h, i + 1);
            save(name);
        }

        /* keys */
        uint32_t now = t0 + 4 * T_CYCLE_MS;
        int done = 0;
        for (int p = 0; p < 42; p++) {
            int led = t_led_of_position(right, p);
            CHECK(led == real[right][p]);
            t_key(&t, p, true, now);
            t_render(&t, now, leds, fb);
            if (led >= 0) {
                CHECK(leds[led].r); /* white while held */
                t_key(&t, p, false, now + 50);
                t_render(&t, now + 50, leds, fb);
                CHECK(leds[led].g && !leds[led].r && !leds[led].b);
                if (++done == 5) {
                    snprintf(name, sizeof(name), "%s_c1", h);
                    save(name);
                }
            }
            now += 100;
        }
        CHECK(done == T_KEYS && lit() == T_LEDS);
        CHECK(t_led_of_position(right, 42) == -1);
        snprintf(name, sizeof(name), "%s_c2", h);
        save(name);

        /* back to the cycle, and a stuck key */
        t_render(&t, now + T_KEYS_BACK_MS, leds, fb);
        CHECK(!t.keys_mode);
        t_key(&t, right ? 9 : 2, true, now);
        t_render(&t, now + 14999, leds, fb);
        CHECK(t.keys_mode);
        t.strip_error = true;
        t_render(&t, now + 15001, leds, fb);
        CHECK(!t.keys_mode && lit() == T_LEDS);
        snprintf(name, sizeof(name), "%s_d1", h);
        save(name);
    }
    printf("OK, %d checks\n", checks);
    return 0;
}
