# Buzzer volume listening experiment

Standalone PIC18F4520 / XC8 firmware. Do not add this main.c to the production music_player build.

## Wiring

Use the same known-good passive buzzer module and supply as the production player. For the original three-pin module: VCC -> 5 V, GND -> common GND, SIG -> RD0 (DIP-40 pin 19). The firmware assumes active-low drive (idle high). Verify the module pin labels and polarity before applying power; do not connect an unknown bare buzzer directly to a GPIO without verifying its current rating. Use the existing PIC board power, reset and programming circuit. No extra audio-control components, microphone, UART, TFT or SD card required.

## Build

Create a standalone MPLAB X project for PIC18F4520 with XC8, add only this main.c, build and program using the existing programming setup. The internal oscillator is configured for 32 MHz and Timer2 for 20 kHz (50 us). The Q8 period table and fractional carry match the original player. Build and physical validation are pending.

## Continuous volume sweep

Build and program main.c. The buzzer continuously plays C5 (approximately 523.25 Hz), with no skipped periods or intentional silence. Every 20,000 Timer2 ticks (nominally one second), the pulse width changes by one 50 us tick.

The sweep starts at 1 tick (50 us), increases to 19 ticks (950 us, approximately 50% duty), then decreases to 1 tick and repeats. A complete sweep takes 36 seconds. Width changes are applied only at waveform period boundaries; the Q8 period and fractional carry continue uninterrupted.

Observe whether perceived loudness rises and falls and whether pitch or timbre changes. Duty cycle is not a calibrated acoustic volume scale. Keep a comfortable listening distance and switch off after testing. XC8 compilation and hardware validation remain pending.
