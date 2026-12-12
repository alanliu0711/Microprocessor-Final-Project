#ifndef GAME_CORE_H
#define GAME_CORE_H
#include <stdint.h>
#include <stdbool.h>
#include "config.h"
typedef struct {
    uint32_t started_ms, last_sample_ms, credit_ms;
    uint16_t score, targets, passed, hits;
    uint16_t target_hz, heard_hz, generation;
    uint8_t target_note;
    int8_t feedback; /* -1 low, 0 match, 1 high, 2 no pitch, 3 rest/out of range */
} GameState;
uint8_t game_effective_note(uint8_t note, int8_t transpose);
uint8_t game_middle_note(const uint8_t notes[PLAYER_CHANNELS], int8_t transpose);
uint16_t game_note_hz(uint8_t note);
uint8_t game_recorder_note(uint8_t note);
#define GAME_LANE_LOW_NOTE 54U
#define GAME_LANE_HIGH_NOTE 99U
uint8_t game_pitch_lane_half_steps(uint16_t hz);
void game_reset(GameState *g);
void game_target(GameState *g, uint8_t note, uint32_t now);
void game_observe(GameState *g, uint16_t hz, uint32_t captured_ms, uint16_t generation);
void game_finish(GameState *g, uint32_t now);
bool game_valid_header(const uint8_t event[4]);
bool game_valid_event(const uint8_t event[4]);
uint32_t game_event_delay(const uint8_t event[4]);
#endif
