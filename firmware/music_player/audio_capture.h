#ifndef AUDIO_CAPTURE_H
#define AUDIO_CAPTURE_H
#include <stdint.h>
#include "config.h"
extern uint8_t audio_samples[PITCH_SAMPLE_COUNT];
extern volatile uint8_t audio_ready;
extern uint16_t audio_low;
extern uint16_t audio_high;
extern uint8_t audio_rate_shift;
void audio_start(void);
void audio_stop(void);
uint8_t audio_finish(void);
#endif
