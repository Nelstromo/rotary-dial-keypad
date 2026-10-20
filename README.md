# Rotary Dial Keypad

A Bluetooth number pad driven by a vintage rotary telephone dial. Dial a digit and the keypad types it on your computer. Flip the Shift switch and the same dial positions send operators instead: `+ − × ÷ . Enter`.

Computer Architecture group project.

**Team:** Nelson, Noah, Aurora, Serge

> **Status:** Parts are ordered and assembly is in progress. There's no code yet. See [Issues](../../issues) and [Milestones](../../milestones) for what's planned and when it's due.

## How it works

1. **Dial:** the AT&T Trimline rotary dial opens its pulse contact N times for digit N (10 pulses = 0).
2. **Count:** a Raspberry Pi Pico W counts the pulses. A short pause after the last pulse marks the end of a digit.
3. **Decode:** the count becomes a digit 0–9, or an operator if the Shift switch is on.
4. **Show:** a single-digit 7-segment display shows the entry, and 9 red LEDs mirror it. The Shift switch has its own built-in light.
5. **Send:** the Pico W's on-board Bluetooth sends the keypress to a computer, tablet or phone, which sees an ordinary keyboard.

The keypad runs on a rechargeable LiPo battery that charges over the Pico W's micro-USB port. It sits in a 3D-printed case, tilted like a rotary phone, about 4–5 in × 6–7 in.

We're building two keypads: one for Nelson, and one shared by Noah and Aurora.

## Block diagram

![Block diagram](docs/block-diagram.png)

An SVG version is in [`docs/`](docs).

## Hardware (per keypad)

| Part | Qty |
|---|---|
| Raspberry Pi Pico W (RP2040 + CYW43439 Bluetooth radio) | 1 |
| AT&T Trimline rotary dial assembly | 1 |
| Pimoroni Pico LiPo SHIM (charger, battery protection, power button) | 1 |
| LiPo battery, 3.7 V 1200 mAh | 1 |
| Illuminated toggle switch with cover, red (Shift) | 1 |
| Single-digit 7-segment LED display, common cathode | 1 |
| Red 5 mm LEDs | 9 |
| 470 Ω resistors | 17 |
| Micro switch with lever | 1 |
| Perma-Proto half-size PCBs | 2 |
| Nylon M2 and M3 screws and standoffs | 4 each |

## Software (planned)

Firmware for the Pico W, most likely in Arduino-Pico (C++). Each input and output has its own issue:

- Inputs: rotary dial ([#8](../../issues/8)), Shift switch ([#9](../../issues/9)), micro switch ([#10](../../issues/10))
- Outputs: 7-segment display ([#11](../../issues/11)), indicator LEDs ([#12](../../issues/12)), Bluetooth keyboard ([#13](../../issues/13))

Setup, build and flashing instructions will go here once there's code.
