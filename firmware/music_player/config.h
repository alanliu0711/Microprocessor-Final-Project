#ifndef PROJECT_CONFIG_H
#define PROJECT_CONFIG_H

/* Shared settings for the integrated player/game. Rebuild after editing. */
#define _XTAL_FREQ 32000000UL
#define PLAYER_CHANNELS 5U
#define PLAYER_LOW_NOTE_LIMIT 51U
#define PLAYER_FIRST_PERIOD_NOTE 40U
#define PLAYER_LAST_PERIOD_NOTE 107U
#define PLAYER_FOLD_CONFLICT_SEMITONES 2U
#define AUDIO_TICK_IE PIE1bits.TMR2IE
#define AUDIO_TICK_IF PIR1bits.TMR2IF
#if PLAYER_CHANNELS != 5 || PLAYER_LOW_NOTE_LIMIT + 1U < PLAYER_FIRST_PERIOD_NOTE || PLAYER_LOW_NOTE_LIMIT + 12U > PLAYER_LAST_PERIOD_NOTE
#error Invalid channel count or playback range for the waveform engine
#endif
/* 1: play the song in flash_song_data.h instead of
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


#define GAME_TRANSPOSE 0
/* Each selection spans two octaves. Only targets are moved into that range. */
#define GAME_HIGH_LOW_NOTE 72U  /* C5 .. B6: soprano recorder */
#define GAME_LOW_LOW_NOTE 60U   /* C4 .. B5: lower voice */
#define GAME_LOWER_LOW_NOTE 48U /* C3 .. B4 */
#define GAME_LOWEST_LOW_NOTE 36U /* C2 .. B3 */
#define GAME_RANGE_SPAN 23U
#ifndef GAME_TEMPO_PERCENT
#define GAME_TEMPO_PERCENT 100U /* Delay multiplier; 200 = half speed. */
#endif
#define GAME_MIN_TARGET_MS 180U
#define GAME_ONSET_GRACE_MS 120U
#define GAME_POINTS_PER_TARGET 10U
#define GAME_MAX_SCORE 9999U
/* Frequency ratio 1.044 is approximately 75 cents in either direction. */
#define GAME_TOLERANCE_PERMILLE 44U
#define GAME_MAX_CREDIT_MS 80U /* A stale detection cannot earn unlimited credit. */
#define GAME_UI_INTERVAL_MS 60U /* Status is redrawn only when it changes. */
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
#define GAME_MIN_INPUT_SPAN 12U /* Game input gate, in 10-bit ADC counts. */
#define PITCH_MIN_AMPLITUDE 12U /* Peak-to-peak, 10-bit ADC units. */
#define PITCH_CLIP_LOW 2U
#define PITCH_CLIP_HIGH 1021U
#define PITCH_YIN_THRESHOLD 51U /* Q8, approximately 0.20. */
#define PITCH_HIGH_GAIN_EXIT 200U
#define PITCH_HIGH_GAIN_ENTER 150U
#define PITCH_DC_MIN 128U
#define PITCH_DC_MAX 896U
#define PITCH_WORK_CHUNK 32U /* Differences processed per main-loop service. */
#define PITCH_CAPTURE_TIMEOUT_MS 100U

#define GAME_PERSIST_BEST 0

#if GAME_TEMPO_PERCENT < 40 || GAME_TEMPO_PERCENT > 200
#error GAME_TEMPO_PERCENT must be 40..200
#endif
#if GAME_HIGH_LOW_NOTE + GAME_RANGE_SPAN > PLAYER_LAST_PERIOD_NOTE
#error Game ranges must fit the MIDI pitch table
#endif
#if GAME_ONSET_GRACE_MS >= GAME_MIN_TARGET_MS
#error Onset grace must be shorter than minimum target
#endif
#if GAME_TOLERANCE_PERMILLE > 200
#error Invalid scoring settings
#endif
#if GAME_STOP_HOLD_MS < 100 || GAME_STOP_HOLD_MS > 5000
#error Stop hold must be 100..5000 ms
#endif
#if GAME_POINTS_PER_TARGET < 1 || GAME_POINTS_PER_TARGET > 100 || GAME_MAX_SCORE > 9999
#error Invalid score range
#endif
#endif
