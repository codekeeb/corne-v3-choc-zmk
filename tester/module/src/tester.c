/* SPDX-License-Identifier: MIT
 * Corne v3 Choc tester: LEDs, OLED and keys of one half. */
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/kernel.h>

#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>

#include "tester_core.h"

#define STRIP_NODE DT_NODELABEL(led_strip)
#define OLED_NODE DT_NODELABEL(oled)

BUILD_ASSERT(DT_PROP(STRIP_NODE, chain_length) == T_LEDS, "wrong LED chain");

static const struct device *const strip = DEVICE_DT_GET(STRIP_NODE);
static const struct device *const oled = DEVICE_DT_GET(OLED_NODE);
static const struct gpio_dt_spec alive = GPIO_DT_SPEC_GET(DT_NODELABEL(blue_led), gpios);

static K_MUTEX_DEFINE(lock);
static struct tester tester;
static uint8_t frame[T_FB_SIZE];
static bool ready;

/* LEDs. Sent again and again, so an LED that gets contact when pressed
 * lights up at once. */
static void leds_thread(void) {
    struct t_rgb leds[T_LEDS];
    struct led_rgb out[T_LEDS];
    uint32_t tick = 0;

    k_mutex_lock(&lock, K_FOREVER);
    if (!ready) {
        t_init(&tester, IS_ENABLED(CONFIG_SHIELD_CORNE_RIGHT), k_uptime_get_32());
        ready = true;
    }
    k_mutex_unlock(&lock);

    if (gpio_is_ready_dt(&alive)) {
        gpio_pin_configure_dt(&alive, GPIO_OUTPUT_ACTIVE);
    }

    while (true) {
        k_mutex_lock(&lock, K_FOREVER);
        t_render(&tester, k_uptime_get_32(), leds, frame);
        k_mutex_unlock(&lock);

        /* The driver reorders the buffer in place: fill it every time. */
        memset(out, 0, sizeof(out));
        for (int i = 0; i < T_LEDS; i++) {
            out[i].r = leds[i].r;
            out[i].g = leds[i].g;
            out[i].b = leds[i].b;
        }
        bool failed = !device_is_ready(strip) || led_strip_update_rgb(strip, out, T_LEDS) != 0;

        k_mutex_lock(&lock, K_FOREVER);
        tester.strip_error = failed;
        k_mutex_unlock(&lock);

        /* Blue LED of the controller: the firmware is running. */
        if (++tick % 12 == 0) {
            gpio_pin_toggle_dt(&alive);
        }
        k_msleep(40);
    }
}

/* OLED, in its own thread: a missing or broken screen cannot stop the LEDs. */
static void oled_thread(void) {
    static uint8_t shown[T_FB_SIZE], buf[T_FB_SIZE];
    const struct display_buffer_descriptor desc = {
        .buf_size = T_FB_SIZE, .width = T_FB_W, .height = 32, .pitch = T_FB_W};
    const uint8_t flip = DT_PROP(OLED_NODE, inversion_on) ? 0xFF : 0;
    bool drawn = false;

    if (!device_is_ready(oled)) {
        return;
    }

    while (true) {
        k_msleep(60);
        k_mutex_lock(&lock, K_FOREVER);
        memcpy(buf, frame, sizeof(buf));
        k_mutex_unlock(&lock);

        if (drawn && memcmp(buf, shown, sizeof(buf)) == 0) {
            continue;
        }
        memcpy(shown, buf, sizeof(buf));
        for (int i = 0; i < T_FB_SIZE; i++) {
            buf[i] ^= flip;
        }
        bool ok = display_write(oled, 0, 0, &desc, buf) == 0;

        if (ok && !drawn) {
            display_blanking_off(oled);
        }
        drawn = ok;
    }
}

K_THREAD_DEFINE(tester_leds, 2048, leds_thread, NULL, NULL, NULL, 5, 0, 0);
K_THREAD_DEFINE(tester_oled, 2048, oled_thread, NULL, NULL, NULL, 7, 0, 100);

static int on_key(const zmk_event_t *eh) {
    const struct zmk_position_state_changed *ev = as_zmk_position_state_changed(eh);

    if (ev != NULL) {
        k_mutex_lock(&lock, K_FOREVER);
        if (ready) {
            t_key(&tester, ev->position, ev->state, k_uptime_get_32());
        }
        k_mutex_unlock(&lock);
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(codekeeb_tester, on_key);
ZMK_SUBSCRIPTION(codekeeb_tester, zmk_position_state_changed);
