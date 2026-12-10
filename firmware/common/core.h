#ifndef CORE_H
#define CORE_H
#include <stdint.h>
#include "config.h"
#define FRAME_SIZE 7u
#define CMD_PLAY 1u
#define CMD_STOP 2u
#define MSG_DONE 0x81u
#define MSG_ERROR 0xE0u
#define SAMPLE_COUNT AUDIO_SAMPLE_COUNT
#define SAMPLE_HZ AUDIO_SAMPLE_RATE_HZ
#define NOTE_MIN NOTE_MIN_MIDI
#define NOTE_MAX NOTE_MAX_MIDI
typedef struct { uint8_t type, seq, note; uint16_t ms; } Packet;
typedef struct { uint8_t data[FRAME_SIZE], used; uint16_t last; } Parser;
typedef struct { uint8_t note; uint16_t ms; } SongNote;
uint8_t crc8(const uint8_t *p, uint8_t n);
void packet_encode(const Packet *p, uint8_t *out);
uint8_t packet_feed(Parser *p, uint8_t byte, uint16_t now, Packet *out);
uint16_t note_hz10(uint8_t note);
/* 0 means silence, clipping, irregular periods or outside C5..C7. */
uint16_t pitch_hz10(const uint8_t *samples);
typedef enum { GAME_IDLE, GAME_SYNC, GAME_DEMO, GAME_QUIET, GAME_LISTEN, GAME_FEEDBACK, GAME_FINISHED, GAME_FAULT } GameState;
typedef enum { NO_TONE, TOO_LOW, IN_TUNE, TOO_HIGH } Hint;
typedef struct {
    GameState state;
    Hint hint;
    const SongNote *song;
    uint16_t count, index, score, since;
    uint8_t seq, matches, won;
    Packet tx;
    uint8_t send;
} Game;
void game_init(Game *g, const SongNote *song, uint16_t count);
void game_step(Game *g, uint16_t now, uint8_t press, const Packet *rx,
               uint8_t has_pitch, uint16_t hz10);
#endif
