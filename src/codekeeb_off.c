/*
 * SPDX-License-Identifier: MIT
 *
 * CODEKEEB: power off / power on without a hardware switch.
 *
 * OFF: &ckoff (Adjust layer, ESC position). Held for CKOFF_HOLD_MS it
 * tells the right half to show "Off" and power down (the internal relay
 * behavior `ckoffr`), then powers the left half down too. Released
 * earlier, nothing happens.
 *
 * Both halves use ZMK soft off (System OFF): LEDs, screens and radio are
 * cut, the battery only feeds the chip's wake-up logic. The only wake
 * source left armed is one key per half, the inner thumb (Space on the
 * left, Enter on the right). Both sit on the same matrix pins on each
 * half: row 3 (pro_micro 7) and the column wired to pro_micro 14. See the
 * wakeup nodes in corne.keymap.
 *
 * ON: pressing that key wakes the chip, but a bump in a bag would too, so
 * right after reset (before anything is powered) the firmware checks the
 * key is still held for CKON_HOLD_MS. If it is let go earlier the half
 * goes straight back to sleep. Once confirmed, boot waits for the key to
 * be released so the wake press does not type a Space/Enter.
 *
 * The check only runs after a power off done here: a magic value in
 * GPREGRET2 (kept through System OFF) marks it. Waking from the idle
 * deep sleep (any key), the reset button and plugging the USB cable all
 * boot normally.
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <soc.h>
#include <hal/nrf_gpio.h>

#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/pm.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#define CKOFF_HOLD_MS 2000
#define CKOFF_NOTICE_MS 1200
#define CKON_HOLD_MS 1500
#define CKON_RELEASE_WAIT_MS 10000

#define CKOFF_MAGIC 0xC0

#define WAKER_NODE DT_NODELABEL(ck_waker)
#define WAKE_ROW_NODE DT_PHANDLE(WAKER_NODE, trigger)
#define WAKE_ROW_PIN NRF_DT_GPIOS_TO_PSEL(WAKE_ROW_NODE, gpios)
#define WAKE_COL_PIN NRF_DT_GPIOS_TO_PSEL_BY_IDX(WAKER_NODE, extra_gpios, 0)

static void codekeeb_power_off(void) {
    NRF_POWER->GPREGRET2 = CKOFF_MAGIC;
    zmk_pm_soft_off();
}

/* ---- power on: confirm the wake key is held ---- */

static bool wake_key_down(void) { return nrf_gpio_pin_read(WAKE_ROW_PIN) != 0; }

/* Released for more than ~40 ms in a row counts as let go (switch bounce
 * is a few ms). */
static bool wake_key_held_for(uint32_t ms) {
    uint32_t up = 0;

    for (uint32_t t = 0; t < ms; t += 5) {
        up = wake_key_down() ? 0 : up + 5;
        if (up > 40) {
            return false;
        }
        k_busy_wait(5000);
    }
    return true;
}

static int codekeeb_wake_check(void) {
    /* RESETREAS bits are sticky: they pile up until someone writes them
     * back. Nothing else clears them, so the RESETPIN bit left by the
     * double-tap reset used to flash stayed set forever and made every
     * wake look like a reset-button boot (the hold check never ran).
     * Read them, clear them, and only trust a reset-pin bit that did
     * not come together with a wake from System OFF. */
    uint32_t reason = NRF_POWER->RESETREAS;
    NRF_POWER->RESETREAS = reason;

    bool woke_from_off = (reason & POWER_RESETREAS_OFF_Msk) != 0;
    bool reset_button = (reason & POWER_RESETREAS_RESETPIN_Msk) != 0 && !woke_from_off;
    bool from_off = NRF_POWER->GPREGRET2 == CKOFF_MAGIC;
    bool usb = (NRF_POWER->USBREGSTATUS & POWER_USBREGSTATUS_VBUSDETECT_Msk) != 0;

    if (!from_off || usb || reset_button) {
        NRF_POWER->GPREGRET2 = 0;
        return 0;
    }

    nrf_gpio_cfg_output(WAKE_COL_PIN);
    nrf_gpio_pin_set(WAKE_COL_PIN);
    nrf_gpio_cfg_input(WAKE_ROW_PIN, NRF_GPIO_PIN_PULLDOWN);
    k_busy_wait(100);

    if (!wake_key_held_for(CKON_HOLD_MS)) {
        /* A bump, not a deliberate hold: back to System OFF with the same
         * wake key armed (column driven high, row sensing high). */
        nrf_gpio_cfg_sense_input(WAKE_ROW_PIN, NRF_GPIO_PIN_PULLDOWN, NRF_GPIO_PIN_SENSE_HIGH);
        NRF_POWER->SYSTEMOFF = 1;
        for (;;) {
            __WFE();
        }
    }

    NRF_POWER->GPREGRET2 = 0;

    for (uint32_t t = 0; t < CKON_RELEASE_WAIT_MS && wake_key_down(); t += 10) {
        k_busy_wait(10000);
    }

    nrf_gpio_cfg_default(WAKE_COL_PIN);
    return 0;
}

SYS_INIT(codekeeb_wake_check, PRE_KERNEL_1, 0);

/* ---- right half: ckoffr, sent by the left half ---- */

#if IS_ENABLED(CONFIG_NICE_OLED_TOAST)
#include <nice_oled/toast.h>
#endif

static void off_now_cb(struct k_work *work) { codekeeb_power_off(); }
static K_WORK_DELAYABLE_DEFINE(off_now_work, off_now_cb);

#define DT_DRV_COMPAT zmk_behavior_codekeeb_off_relay
#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

static int ckoffr_pressed(struct zmk_behavior_binding *binding,
                          struct zmk_behavior_binding_event event) {
#if IS_ENABLED(CONFIG_NICE_OLED_TOAST)
    nice_oled_toast_show("", "Off", CKOFF_NOTICE_MS);
#endif
    k_work_reschedule(&off_now_work, K_MSEC(CKOFF_NOTICE_MS));
    return ZMK_BEHAVIOR_OPAQUE;
}

static int ckoffr_released(struct zmk_behavior_binding *binding,
                           struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api ckoffr_driver_api = {
    .binding_pressed = ckoffr_pressed,
    .binding_released = ckoffr_released,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &ckoffr_driver_api);

#endif
#undef DT_DRV_COMPAT

/* ---- left half: ckoff, the key ---- */

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)

#include <zmk/split/central.h>

static void hold_done_cb(struct k_work *work) {
    struct zmk_behavior_binding binding = {.behavior_dev = "ckoffr"};
    struct zmk_behavior_binding_event event = {.position = 0, .timestamp = k_uptime_get()};

    LOG_INF("codekeeb: power off");
    for (uint8_t source = 0; source < ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT; source++) {
        zmk_split_central_invoke_behavior(source, &binding, event, true);
    }
    /* Give the right half time to get the message and show it. */
    k_work_reschedule(&off_now_work, K_MSEC(CKOFF_NOTICE_MS + 300));
}
static K_WORK_DELAYABLE_DEFINE(hold_work, hold_done_cb);

#define DT_DRV_COMPAT zmk_behavior_codekeeb_off
#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

static int ckoff_pressed(struct zmk_behavior_binding *binding,
                         struct zmk_behavior_binding_event event) {
    k_work_reschedule(&hold_work, K_MSEC(CKOFF_HOLD_MS));
    return ZMK_BEHAVIOR_OPAQUE;
}

static int ckoff_released(struct zmk_behavior_binding *binding,
                          struct zmk_behavior_binding_event event) {
    k_work_cancel_delayable(&hold_work);
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api ckoff_driver_api = {
    .binding_pressed = ckoff_pressed,
    .binding_released = ckoff_released,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &ckoff_driver_api);

#endif
#undef DT_DRV_COMPAT

#endif /* CONFIG_ZMK_SPLIT_ROLE_CENTRAL */
