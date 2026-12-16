#ifndef GAME_CORE_H
#define GAME_CORE_H
#include <stdint.h>
#include <stdbool.h>
#include "config.h"
typedef struct {
    uint32_t started_ms, last_sample_ms, credit_ms;
    uint16_t score, targets, passed;
    uint16_t target_hz, heard_hz, generation;
    uint8_t target_note;
    int8_t feedback; /* -1 low, 0 match, 1 high, 2 no pitch, 3 rest/out of range */
} GameState;
/* Resolve buzzer outputs across all channels: keep in-range notes, fold low notes unless conflicting. */
void player_output_notes(const uint8_t notes[PLAYER_CHANNELS], int8_t transpose,
                         const uint8_t active_notes[PLAYER_CHANNELS],
                         uint8_t out[PLAYER_CHANNELS]);
uint8_t game_target_note(const uint8_t notes[PLAYER_CHANNELS], int8_t transpose, uint8_t low_note);
uint16_t game_note_hz(uint8_t note);
#define GAME_LANE_LOW_NOTE 36U
#define GAME_LANE_HIGH_NOTE 99U
uint8_t game_pitch_lane_half_steps(uint16_t hz);
/* Nearest MIDI note on the lane scale (54..99); 0 for no pitch. */
uint8_t game_hz_to_note(uint16_t hz);
/* "C5 DO", "G#5 SOL#": always 8 characters, space padded; blank below C0. */
#define GAME_NOTE_NAME_LEN 8U
void game_note_name(uint8_t note, char out[GAME_NOTE_NAME_LEN + 1U]);
/* Result grade from score against the scored maximum: S A B C D, '-' if none. */
char game_grade(uint16_t score, uint16_t targets);
void game_reset(GameState *g);
uint8_t game_note_points(const GameState *g, uint32_t now);
void game_target(GameState *g, uint8_t note, uint32_t now);
void game_observe(GameState *g, uint16_t hz, uint32_t captured_ms, uint16_t generation);
void game_finish(GameState *g, uint32_t now);
bool game_valid_header(const uint8_t event[4]);
bool game_valid_event(const uint8_t event[4]);
uint32_t game_event_delay(const uint8_t event[4]);
#endif
