# Buzzer volume listening experiment

Standalone PIC18F4520 / XC8 firmware. Do not add this main.c to the production music_player build.

## Wiring

Use the same known-good passive buzzer module and supply as the production player. For the original three-pin module: VCC -> 5 V, GND -> common GND, SIG -> RD0 (DIP-40 pin 19). The firmware assumes active-low drive (idle high). Verify the module pin labels and polarity before applying power; do not connect an unknown bare buzzer directly to a GPIO without verifying its current rating. Use the existing PIC board power, reset and programming circuit. No extra audio-control components, microphone, UART, TFT or SD card required.

## Build

Create a standalone MPLAB X project for PIC18F4520 with XC8, add only this main.c, build and program using the existing programming setup. The internal oscillator is configured for 32 MHz and Timer2 for 20 kHz (50 us). The Q8 period table and fractional carry match the original player. Build and physical validation are pending.

## Listening sequence

C4, C5, C6, C7 in order. For each note, seven 2-second tones separated by 0.5 seconds of silence:

1. Nominal 50% duty (reference).
2. Nominal 25% duty.
3. Nominal 12.5% duty.
4. Minimum pulse (one 50 us tick).
5. Nominal 50% duty, play one of two periods.
6. Nominal 50% duty, play one of four periods.
7. Nominal 50% duty (reference again).

The actual duty is quantized to integer ticks. The sequence pauses an extra 2 seconds between notes and 3 seconds before repeating all notes. Pulse skipping can change perceived pitch and timbre; it is included for comparison, not assumed to preserve pitch.

Listen at a comfortable fixed distance, and record relative loudness, perceived pitch and timbre versus the reference for each note. This is a subjective single-buzzer experiment, not a calibrated SPL measurement or validation of the five-channel ISR load. Keep the production main branch unchanged.
