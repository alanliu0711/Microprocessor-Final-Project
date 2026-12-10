#include "core.h"
#include <string.h>
static void enter(Game *g, GameState s, uint16_t now) {
    g->state=s; g->since=now; g->matches=0; g->hint=NO_TONE;
}
static void command(Game *g, uint8_t type, uint8_t note, uint16_t ms) {
    g->seq++; g->tx.type=type; g->tx.seq=g->seq;
    g->tx.note=note; g->tx.ms=ms; g->send=1;
}
static void next(Game *g, uint16_t now) {
    if(g->index>=g->count) { enter(g,GAME_FINISHED,now); return; }
    command(g,CMD_PLAY,g->song[g->index].note,g->song[g->index].ms);
    enter(g,GAME_DEMO,now);
}
static void fault(Game *g, uint16_t now) {
    command(g,CMD_STOP,0,0); enter(g,GAME_FAULT,now);
}
void game_init(Game *g, const SongNote *song, uint16_t count) {
    memset(g,0,sizeof(*g)); g->song=song; g->count=count;
}
void game_step(Game *g, uint16_t now, uint8_t press, const Packet *rx,
               uint8_t has_pitch, uint16_t hz10) {
    uint16_t elapsed, target, margin;
    g->send=0;
    if(press) {
        g->index=0; g->score=0; g->won=0;
        command(g,CMD_STOP,0,0); enter(g,GAME_SYNC,now); return;
    }
    elapsed=(uint16_t)(now-g->since);
    if((g->state==GAME_SYNC || g->state==GAME_DEMO) && rx && rx->seq==g->seq) {
        if(rx->type==MSG_ERROR) { fault(g,now); return; }
        if(rx->type==MSG_DONE && rx->note==g->tx.note && rx->ms==g->tx.ms) {
            if(g->state==GAME_SYNC) next(g,now);
            else enter(g,GAME_QUIET,now);
            return;
        }
    }
    switch(g->state) {
    case GAME_SYNC: if(elapsed>SYNC_TIMEOUT_MS) fault(g,now); break;
    case GAME_DEMO:
        if(elapsed>(uint16_t)(g->song[g->index].ms+PLAY_REPLY_GRACE_MS)) fault(g,now);
        break;
    case GAME_QUIET:
        if(elapsed>=QUIET_TIME_MS) {
            if(!g->song[g->index].note) { g->index++; next(g,now); }
            else enter(g,GAME_LISTEN,now);
        }
        break;
    case GAME_LISTEN:
        if(elapsed>=ANSWER_TIMEOUT_MS) { g->won=0; enter(g,GAME_FEEDBACK,now); break; }
        if(has_pitch) {
            target=note_hz10(g->song[g->index].note);
            margin=(uint16_t)(((uint32_t)target*PITCH_TOLERANCE_PERCENT)/100u);
            if(!hz10) { g->hint=NO_TONE; g->matches=0; }
            else if(hz10<target-margin) { g->hint=TOO_LOW; g->matches=0; }
            else if(hz10>target+margin) { g->hint=TOO_HIGH; g->matches=0; }
            else { g->hint=IN_TUNE; g->matches++; }
            if(g->matches>=REQUIRED_STABLE_WINDOWS) {
                g->score+=SCORE_PER_NOTE; g->won=1; enter(g,GAME_FEEDBACK,now);
            }
        }
        break;
    case GAME_FEEDBACK:
        if(elapsed>=FEEDBACK_TIME_MS) { g->index++; next(g,now); }
        break;
    default: break;
    }
}
