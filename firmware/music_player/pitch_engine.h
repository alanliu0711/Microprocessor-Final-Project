#ifndef PITCH_ENGINE_H
#define PITCH_ENGINE_H
#include <stdint.h>
#include <stdbool.h>
#include "config.h"
#define PITCH_MAX_LAG ((PITCH_SAMPLE_RATE + PITCH_MIN_HZ - 1U) / PITCH_MIN_HZ + 1U)
#define PITCH_MIN_LAG (PITCH_SAMPLE_RATE / PITCH_MAX_HZ)
#if PITCH_COMPARE_COUNT + PITCH_MAX_LAG > PITCH_SAMPLE_COUNT
#error Pitch buffer too small
#endif
typedef struct {
    uint32_t cumulative, sum;
    uint16_t left, center, hz;
    uint8_t lag, index, low, high, status;
} PitchEngine;
/* status: 0 working, 1 pitch, 2 silent, 3 clip, 4 no pitch. */
void pitch_begin(PitchEngine *p, const uint8_t *audio);
bool pitch_step(PitchEngine *p, const uint8_t *audio);
#endif
