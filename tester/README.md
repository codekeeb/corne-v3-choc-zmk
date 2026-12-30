# LED and key tester for the Corne v3 Choc

Diagnostic firmware, not for daily use. Lives in the `led-tester` branch only.

Each half works on its own from its USB port: no split link, no Bluetooth,
nothing is typed and nothing is written to flash, so pairings and keymaps
are still there when the normal firmware goes back.

* All 27 LEDs on from boot: white, red, green, blue, 2 s each.
* Then a walk: LEDs come on one by one in chain order, the new one white and
  the ones before it dim green. The OLED shows its number, PCB reference and key.
* Press any key for the key test: dim blue = not pressed yet, white = held,
  green = passed. It goes back to the LED cycle 15 s after the last key.
* The blue LED on the controller blinks while the firmware is running.
