# Buzzer volume listening experiment

Standalone PIC18F4520 / XC8 firmware. Do not add this main.c to the production music_player build.

## Wiring

Use the same known-good passive buzzer module and supply as the production player. For the original three-pin module: VCC -> 5 V, GND -> common GND, SIG -> RD0 (DIP-40 pin 19). The firmware assumes active-low drive (idle high). Verify the module pin labels and polarity before applying power; do not connect an unknown bare buzzer directly to a GPIO without verifying its current rating. Use the existing PIC board power, reset and programming circuit. No extra audio-control components, microphone, UART, TFT or SD card required.

## Build

Create a standalone MPLAB X project for PIC18F4520 with XC8, add only this main.c, build and program using the existing programming setup. The internal oscillator is configured for 32 MHz and Timer2 for 20 kHz (50 us). The Q8 period table and fractional carry match the original player. Build and physical validation are pending.

## Single-tone listening test

Edit only `#define VOLUME_MODE 0` in main.c, then rebuild and program. Each build continuously emits a single test sound at a fixed nominal C5 period (523.25 Hz). There is no automatic cycling.

| Mode | Method | Active pulse width |
| --- | --- | --- |
| 0 | Nominal 50% duty (reference) | 950 us |
| 1 | Nominal 25% duty | 450 us |
| 2 | Nominal 12.5% duty | 200 us |
| 3 | Minimum pulse | 50 us |
| 4 | Play one of two periods | 950 us |
| 5 | Play one of four periods | 950 us |

Start with modes 0 through 3 to isolate duty-cycle changes. The actual duty is quantized to integer ticks. Modes 4 and 5 introduce subharmonics and may change perceived pitch. Compare at a comfortable fixed distance and turn off power between tests. Record relative loudness, pitch and timbre. This is a subjective single-buzzer test, not a calibrated SPL measurement or validation of five-channel ISR load.
