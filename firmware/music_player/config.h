#ifndef PROJECT_CONFIG_H
#define PROJECT_CONFIG_H

/* Shared settings for the integrated player/game. Rebuild after editing. */
#define _XTAL_FREQ 32000000UL
#define PLAYER_CHANNELS 5U
#define PLAYER_LOW_NOTE_LIMIT 57U
#define AUDIO_TICK_IE PIE1bits.TMR2IE
#define AUDIO_TICK_IF PIR1bits.TMR2IF
#if PLAYER_CHANNELS != 5 || PLAYER_LOW_NOTE_LIMIT < 39
#error The unrolled five-voice 8-bit waveform engine requires five channels and a low-note limit >=39
#endif
/* 1: play the song in flash_song_data.h (tools/make_flash_song.py) instead of
   the SD card, for testing the game on a PIC without a card. */
#ifndef SONG_SOURCE_FLASH
#define SONG_SOURCE_FLASH 0
#endif

/* 1: also send every TFT draw over EUSART (RC6/RC7) to build/game_sim.html, which
   shows the screen and sends its buttons back. For testing on a bare PIC. */
#ifndef TFT_UART_MIRROR
#define TFT_UART_MIRROR 0
#endif
#define MIRROR_BAUD 115200UL

/* Bluetooth buffers share audio_samples (256 B): needed for RAM when the game is linked. */
#define BT_SHARE_AUDIO_BUFFER 1

/* Bluetooth upload/streaming needs the SD card and the EUSART, so it is left out of the
   no-SD and virtual-screen test builds. */
#ifndef BLUETOOTH_ENABLE
#if SONG_SOURCE_FLASH || TFT_UART_MIRROR
#define BLUETOOTH_ENABLE 0
#else
#define BLUETOOTH_ENABLE 1
#endif
#endif
/* MIC CHECK microphone test (about 2.4 KB). Game + Bluetooth + MIC CHECK do not all fit in
   32 KB, so by default it is only in builds without Bluetooth. */
#ifndef MIC_CHECK_ENABLE
#define MIC_CHECK_ENABLE (!BLUETOOTH_ENABLE)
#endif
#ifndef PLAYER_MODE_ENABLE
#define PLAYER_MODE_ENABLE (!SONG_SOURCE_FLASH)
#endif


#ifndef GAME_MEDIAN_UPPER
#define GAME_MEDIAN_UPPER 0
#endif
#define GAME_TRANSPOSE 0
/* Playable recorder range for targets only; the accompaniment is unchanged.
   Each target moves by whole octaves into this range (same note name).
   Soprano recorder: 72 (C5) .. 95 (B6). Alto: 65 (F4) .. 88 (E6).
   0 and 127 disable the fold. */
#ifndef GAME_RECORDER_LOW_NOTE
#define GAME_RECORDER_LOW_NOTE 72U
#endif
#ifndef GAME_RECORDER_HIGH_NOTE
#define GAME_RECORDER_HIGH_NOTE 95U
#endif
#ifndef GAME_TEMPO_PERCENT
#define GAME_TEMPO_PERCENT 100U /* Delay multiplier; 200 = half speed. */
#endif
#define GAME_MIN_TARGET_MS 180U
#define GAME_ONSET_GRACE_MS 60U
#define GAME_MIN_HITS 3U
#define GAME_POINTS_PER_TARGET 10U
#define GAME_MAX_SCORE 9999U
/* Ratio tolerance: 29 per thousand is approximately 50 cents. */
#define GAME_TOLERANCE_PERMILLE 29U
#define GAME_MAX_CREDIT_MS 80U /* A stale detection cannot earn unlimited credit. */
#define GAME_UI_INTERVAL_MS 200U /* Only one short field per update. */
#define GAME_TARGET_UI_MS 80U /* Target has priority over slower telemetry. */
#define GAME_STOP_HOLD_MS 2000U
/* Karaoke lane: ms per pixel of scroll (40 = 25 px/s, about 3.9 s visible ahead)
   and the silent lead-in that lets the first notes scroll in before the song. */
#define GAME_SCROLL_MS_PER_PX 40U
#define GAME_LEAD_IN_MS 3000U

#define PITCH_SAMPLE_RATE 16000UL
#define PITCH_SAMPLE_COUNT 256U
#define PITCH_COMPARE_COUNT 128U
#define PITCH_MIN_HZ 126U
#define PITCH_MAX_HZ 2400U
#define PITCH_MIN_AMPLITUDE 12U /* Peak-to-peak, 10-bit ADC units. */
#define PITCH_CLIP_LOW 2U
#define PITCH_CLIP_HIGH 1021U
#define PITCH_YIN_THRESHOLD 51U /* Q8, approximately 0.20. */
#define PITCH_HIGH_GAIN_EXIT 200U
#define PITCH_HIGH_GAIN_ENTER 150U
#define PITCH_DC_MIN 128U
#define PITCH_DC_MAX 896U
#define PITCH_WORK_CHUNK 16U /* Differences processed per main-loop service. */
#define PITCH_CAPTURE_TIMEOUT_MS 100U

#ifndef SCORE_DISPLAY_ENABLED
#define SCORE_DISPLAY_ENABLED 1
#endif
#define SCORE_DISPLAY_BRIGHTNESS 2U
/* TM1637: RA1 (DIP pin 3) CLK; RA2 (DIP pin 4) DIO. */
#define SCORE_CLK_LAT LATAbits.LATA1
#define SCORE_CLK_TRIS TRISAbits.TRISA1
#define SCORE_DIO_LAT LATAbits.LATA2
#define SCORE_DIO_TRIS TRISAbits.TRISA2
#define SCORE_DIO_PORT PORTAbits.RA2

#if GAME_TEMPO_PERCENT < 40 || GAME_TEMPO_PERCENT > 200
#error GAME_TEMPO_PERCENT must be 40..200
#endif
#if GAME_RECORDER_HIGH_NOTE > 127 || GAME_RECORDER_HIGH_NOTE < GAME_RECORDER_LOW_NOTE + 11
#error Recorder range must span at least one octave
#endif
#if GAME_MEDIAN_UPPER != 0 && GAME_MEDIAN_UPPER != 1
#error GAME_MEDIAN_UPPER must be zero or one
#endif
#if GAME_ONSET_GRACE_MS >= GAME_MIN_TARGET_MS
#error Onset grace must be shorter than minimum target
#endif
#if GAME_TOLERANCE_PERMILLE > 200 || GAME_MIN_HITS < 1
#error Invalid scoring settings
#endif
#if GAME_STOP_HOLD_MS < 100 || GAME_STOP_HOLD_MS > 5000
#error Stop hold must be 100..5000 ms
#endif
#if SCORE_DISPLAY_BRIGHTNESS > 7
#error TM1637 brightness must be 0..7
#endif
#if GAME_POINTS_PER_TARGET > 100 || GAME_MAX_SCORE > 9999
#error Invalid score range
#endif
#endif
