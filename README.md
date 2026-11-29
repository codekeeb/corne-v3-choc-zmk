# Corne Choc Wireless RGB — ZMK firmware · CODE/KEEB

ZMK firmware for the CODE/KEEB **Corne v3 Choc wireless RGB**: nice!nano v2,
OLED displays, 27 RGB LEDs per half (21 per-key + 6 underglow) and ZMK
Studio. Same RGB engine and screens as the CODE/KEEB Sofle Choc.

## Layers

| Layer | How | What |
| --- | --- | --- |
| CODE | — | QWERTY |
| Lower | hold left thumb | numbers, HJKL arrows, RGB controls |
| Raise | hold right thumb | Bluetooth profiles, mouse, symbols |
| Adjust | Lower + Raise | F1–F12, USB/BLE output |

### RGB (Lower layer, left half)

| Key | Function | Key | Function |
| --- | --- | --- | --- |
| A | RGB on/off | X | Speed − |
| S | Next effect | C | Brightness − |
| D | Hue − | V | Brightness + |
| F | Hue + | B | Speed + |
| G | Rotate 90° | Z | Unlock ZMK Studio |

Left thumb outer key: next WPM view (left screen). Space: next animation
(right screen). Adjust + X: previous effect.

Effects: Gradient, Static, Sunset, Solid, Matrix, Ripple, Sparkle, Fire,
Ocean, Gold, Pink, Heatmap. The last effect and its settings are kept
after power-off; brightness always starts at 10%.

The right screen briefly shows what you just did, under the animation:
RGB on/off, effect name, rotation, hue, brightness, speed, Bluetooth
profile, BT clear, USB/BLE, Caps Lock, Studio unlock.

## Install

Download the zip from [Releases](../../releases). Flash `settings_reset`
on each half, then `corne_left` on the left and `corne_right` on the right
(double-tap reset, copy the `.uf2` onto the drive), and pair again.
