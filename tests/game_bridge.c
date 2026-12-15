#include "game_core.h"
#include "pitch_engine.h"
#define EXPORT __declspec(dllexport)
EXPORT unsigned bridge_highest(const uint8_t *notes, int transpose) {
    return game_highest_note(notes,(int8_t)transpose);
}
EXPORT unsigned bridge_fold(unsigned note,unsigned low) {return game_fold_note((uint8_t)note,(uint8_t)low);}
EXPORT unsigned bridge_hz(unsigned note) {return game_note_hz((uint8_t)note);}
EXPORT unsigned bridge_valid(const uint8_t *event) {return game_valid_event(event);}
EXPORT unsigned bridge_delay(const uint8_t *event) {return game_event_delay(event);}
EXPORT unsigned bridge_score(unsigned note,unsigned duration,unsigned observed_hz) {
    GameState g;
    uint32_t t;
    game_reset(&g);game_target(&g,(uint8_t)note,0);
    for(t=20;t<=duration;t+=20) game_observe(&g,(uint16_t)observed_hz,t,g.generation);
    game_finish(&g,duration);
    return g.score;
}
