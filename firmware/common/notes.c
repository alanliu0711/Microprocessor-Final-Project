#include "core.h"
/* Equal temperament, A4=440 Hz; tenths of Hz, no runtime floating point. */
static const uint16_t frequencies[] = {
    5233,5544,5873,6223,6593,6985,7400,7840,8306,8800,9323,9878,
    10465,11087,11747,12445,13185,13969,14800,15680,16612,17600,18647,19755,20930
};
uint16_t note_hz10(uint8_t n) {
    return n>=NOTE_MIN && n<=NOTE_MAX ? frequencies[n-NOTE_MIN] : 0;
}
