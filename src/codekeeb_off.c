/*
 * SPDX-License-Identifier: MIT
 *
 * CODEKEEB: power off without a hardware switch.
 *
 * OFF: &ckoff (Adjust layer, ESC position). Held for CKOFF_HOLD_MS it
 * tells the right half to show "Off" and power down (the internal relay
 * behavior `ckoffr`), then powers the left half down too. Released
 * earlier, nothing happens.
 *
 * Both halves use ZMK soft off (System OFF): LEDs, screens and radio are
 * cut. No key is armed as a wake source, so nothing pressed in a bag can
 * turn the keyboard on.
 *
 * ON: press the reset button on each half. Plugging in the USB cable
 * also wakes it.
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/pm.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#define CKOFF_HOLD_MS 2000
#define CKOFF_NOTICE_MS 1200

/* ---- right half: ckoffr, sent by the left half ---- */

#if IS_ENABLED(CONFIG_NICE_OLED_TOAST)
#include <nice_oled/toast.h>
#endif

static void off_now_cb(struct k_work *work) { zmk_pm_soft_off(); }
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
