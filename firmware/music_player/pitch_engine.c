#include "pitch_engine.h"

void pitch_begin(PitchEngine *p, const uint8_t *audio) {
    uint16_t i;
    p->low = 255; p->high = 0; p->hz = 0; p->status = 0;
    p->cumulative = p->sum = 0; p->lag = 1; p->index = 0;
    p->left = p->center = 256U;
    for (i = 0; i < PITCH_SAMPLE_COUNT; ++i) {
        if (audio[i] < p->low) p->low = audio[i];
        if (audio[i] > p->high) p->high = audio[i];
    }
    if (p->high - p->low < PITCH_MIN_AMPLITUDE) p->status = 2;
    else if (p->low <= PITCH_CLIP_LOW || p->high >= PITCH_CLIP_HIGH) p->status = 3;
}

bool pitch_step(PitchEngine *p, const uint8_t *audio) {
    uint8_t work, a, b, d;
    uint32_t mean, normalized;
    uint16_t right;
    if (p->status) return true;
    for (work = 0; work < PITCH_WORK_CHUNK && p->index < PITCH_COMPARE_COUNT; ++work) {
        a = audio[p->index]; b = audio[(uint16_t)p->index + p->lag];
        d = a > b ? a-b : b-a;
        p->sum += (uint16_t)d * d;
        ++p->index;
    }
    if (p->index < PITCH_COMPARE_COUNT) return false;
    p->cumulative += p->sum;
    mean = p->cumulative / p->lag;
    normalized = mean ? (p->sum * 256UL + mean/2U) / mean : 256U;
    right = normalized > 65535UL ? 65535U : (uint16_t)normalized;
    if (p->lag > PITCH_MIN_LAG && p->center < PITCH_YIN_THRESHOLD &&
        p->center < p->left && p->center <= right) {
        int32_t curvature = (int32_t)p->left - 2L*p->center + right;
        int32_t offset = ((int32_t)p->left - right) * 128L / curvature;
        uint16_t period = (uint16_t)((int32_t)(p->lag-1U)*256L + offset);
        uint16_t hz = (uint16_t)((PITCH_SAMPLE_RATE*256UL + period/2U) / period);
        if (hz >= PITCH_MIN_HZ && hz <= PITCH_MAX_HZ) {
            p->hz = hz; p->status = 1; return true;
        }
    }
    p->left = p->center; p->center = right;
    p->sum = 0; p->index = 0;
    if (p->lag >= PITCH_MAX_LAG) { p->status = 4; return true; }
    ++p->lag;
    return false;
}
