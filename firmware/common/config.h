#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* Shared clock and communication settings. */
#define SYSTEM_CLOCK_HZ             32000000UL
#define UART_BAUD_RATE              38400UL
#define UART_BRG_VALUE              ((SYSTEM_CLOCK_HZ+(2UL*UART_BAUD_RATE))/\
                                     (4UL*UART_BAUD_RATE)-1UL)
#define UART_RX_BUFFER_SIZE         32u
#define UART_FRAME_TIMEOUT_MS       30u

/* Supported melody and playback range. */
#define NOTE_MIN_MIDI               72u
#define NOTE_MAX_MIDI               96u
#define PLAY_MIN_DURATION_MS        40u
#define PLAY_MAX_DURATION_MS        5000u

/* Controller sampling and pitch validation. */
#define AUDIO_SAMPLE_RATE_HZ        8000UL
#define AUDIO_SAMPLE_COUNT          256u
#define AUDIO_MIN_AMPLITUDE         24u
#define AUDIO_CLIP_LOW              3u
#define AUDIO_CLIP_HIGH             252u
#define PITCH_CROSSING_HYSTERESIS   6u
#define PITCH_MIN_CROSSINGS         8u
#define PITCH_MIN_HZ10              4900u
#define PITCH_MAX_HZ10              22000u

/* Game timing and scoring. */
#define BUTTON_DEBOUNCE_MS          30u
#define SYNC_TIMEOUT_MS             500u
#define PLAY_REPLY_GRACE_MS         1000u
#define QUIET_TIME_MS               250u
#define ANSWER_TIMEOUT_MS           3000u
#define FEEDBACK_TIME_MS            600u
#define PITCH_TOLERANCE_PERCENT     2u
#define REQUIRED_STABLE_WINDOWS     5u
#define SCORE_PER_NOTE              10u

#if NOTE_MIN_MIDI > NOTE_MAX_MIDI
#error Invalid MIDI note range
#endif
#if NOTE_MIN_MIDI != 72u || NOTE_MAX_MIDI != 96u
#error notes.c currently provides only the C5 to C7 frequency table
#endif
#if PLAY_MIN_DURATION_MS > PLAY_MAX_DURATION_MS
#error Invalid playback duration range
#endif
#if UART_RX_BUFFER_SIZE == 0 || (UART_RX_BUFFER_SIZE & (UART_RX_BUFFER_SIZE - 1u)) != 0
#error UART_RX_BUFFER_SIZE must be a power of two
#endif
#if UART_BRG_VALUE > 65535UL
#error UART baud generator value does not fit BRG16
#endif
#if PITCH_TOLERANCE_PERCENT == 0 || PITCH_TOLERANCE_PERCENT >= 100
#error Invalid pitch tolerance
#endif
#if AUDIO_SAMPLE_COUNT != 256u
#error pitch.c currently requires a 256-sample analysis window
#endif

#endif
