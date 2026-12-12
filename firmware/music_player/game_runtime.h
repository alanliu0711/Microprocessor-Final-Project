#ifndef GAME_RUNTIME_H
#define GAME_RUNTIME_H
#include <string.h>
/* Integration adapter; included once after player and TFT functions.
   Pure scoring / pitch code and display / capture hardware live in .c modules. */
GameState game_debug;
PitchEngine pitch_debug;
volatile uint16_t game_debug_frames;
volatile uint16_t game_debug_max_late_ms;
volatile uint16_t game_debug_max_analysis_ms;
volatile uint16_t game_debug_capture_timeouts;
static uint32_t capture_ms;
static uint16_t capture_generation;
static uint8_t analyzing;

static void game_score_write(uint16_t value) {
    score_display_write(value);
#if TFT_UART_MIRROR
    mirror_score(value);
#endif
}

static bool game_rc0_down(void) {
#if TFT_UART_MIRROR
    mirror_poll();
    return (mirror_buttons & 8U) != 0;
#else
    return !PORTCbits.RC0;
#endif
}

static uint32_t game_now(void) {
    uint32_t now;
    uint8_t enabled=INTCONbits.GIEL;
    INTCONbits.GIEL=0;
    now=game_elapsed_ms;
    INTCONbits.GIEL=enabled;
    return now;
}

#if TFT_UART_MIRROR
/* Demo input: the PIC writes a clean target tone into the sample buffer, so the
   real pitch engine, scoring and screen run without a microphone. */
static const int8_t demo_sine[64] = {
    0,6,12,18,23,28,33,38,42,46,49,52,55,57,58,59,60,59,58,57,55,52,49,46,42,38,33,28,23,18,12,6,
    0,-6,-12,-18,-23,-28,-33,-38,-42,-46,-49,-52,-55,-57,-58,-59,-60,-59,-58,-57,-55,-52,-49,-46,
    -42,-38,-33,-28,-23,-18,-12,-6
};
static uint16_t demo_phase;
static void demo_fill(void){
    uint16_t inc=(uint16_t)(((uint32_t)game_debug.target_hz<<16)/PITCH_SAMPLE_RATE);
    for(uint16_t i=0;i<PITCH_SAMPLE_COUNT;++i){
        audio_samples[i]=(uint8_t)(128+(game_debug.target_hz?demo_sine[demo_phase>>10]:0));
        demo_phase+=inc;
    }
    audio_low=game_debug.target_hz?272U:512U;
    audio_high=game_debug.target_hz?752U:512U;
}
#endif

static void game_capture_start(void) {
    capture_ms=game_now();
    capture_generation=game_debug.generation;
    analyzing=0;
#if TFT_UART_MIRROR
    if (mirror_demo_tone) { audio_stop(); return; }
#endif
    audio_start();
}

static void game_pitch_service(void) {
    uint32_t duration;
#if TFT_UART_MIRROR
    if (mirror_demo_tone && !audio_ready && !analyzing) {
        if (game_now()-capture_ms < PITCH_SAMPLE_COUNT*1000UL/PITCH_SAMPLE_RATE) return;
        demo_fill(); audio_ready=1;
    }
#endif
    if (!audio_ready) {
        if(game_now()-capture_ms>PITCH_CAPTURE_TIMEOUT_MS) {
            ++game_debug_capture_timeouts;
            game_debug.heard_hz=0;game_debug.feedback=2;
            game_capture_start();
            pitch_debug.status=5;
        }
        return;
    }
    if(!analyzing){
#if TFT_UART_MIRROR
        if(!mirror_demo_tone&&audio_finish()){ game_capture_start(); return; }
#else
        if(audio_finish()){ game_capture_start(); return; }
#endif
        pitch_begin_range(&pitch_debug,audio_low,audio_high);
        analyzing=1;
    }
    if (!pitch_step(&pitch_debug,audio_samples)) return;
    ++game_debug_frames;
    duration=game_now()-capture_ms;
    if (duration>game_debug_max_analysis_ms)
        game_debug_max_analysis_ms=(duration>65535UL)?65535U:(uint16_t)duration;
    /* Reject windows crossing a target transition. Timestamp the window midpoint.
       Analysis time earns no extra credit; only fresh completed windows count. */
    game_observe(&game_debug,pitch_debug.hz,
                 capture_ms+(PITCH_SAMPLE_COUNT*1000UL/PITCH_SAMPLE_RATE)/2U,
                 capture_generation);
    game_capture_start();
}

static void game_number(char out[6],uint16_t value) {
    uint8_t i;
    out[5]=0;
    for(i=5;i>0;i--) {out[i-1]=(char)('0'+value%10U);value/=10U;}
}

/* Karaoke lane: upcoming targets scroll from the right toward the "now" line.
   Only the two ends of each bar are redrawn per frame, so SPI time stays small.
   Times on the lane are kept in scroll ticks (one pixel each) to save RAM. */
#define KARA_NOW_X 30U
#define KARA_RIGHT 127U
#define KARA_TOP 26U
#define KARA_BOTTOM 124U
#define KARA_BASE_Y 121U
#define KARA_SPAN (GAME_RECORDER_HIGH_NOTE - GAME_RECORDER_LOW_NOTE)
#if KARA_SPAN <= 23
#define KARA_SEMI_PX 4
#else
#define KARA_SEMI_PX 3
#endif
#if KARA_SPAN > 30
#error Karaoke lane fits at most 31 semitones; narrow the recorder range
#endif
#define KARA_HORIZON_MS ((uint32_t)(KARA_RIGHT - KARA_NOW_X) * GAME_SCROLL_MS_PER_PX)
#define KARA_LIT 0x80U /* Flag in kara_note: drawn green. */
#define KARA_SLOTS 32U /* Longest 5 s window in the repo songs has 22 targets. */
#define KARA_HIDDEN 255U
#define GAME_NAME_UNSET 255U
static uint16_t kara_start[KARA_SLOTS];
static uint8_t kara_note[KARA_SLOTS], kara_x0[KARA_SLOTS], kara_x1[KARA_SLOTS];
static uint8_t kara_head, kara_count;
/* Look-ahead reader: a second cursor over the same song, a few seconds ahead. */
static uint16_t la_offset;
static uint32_t la_time;
static uint8_t la_notes[PLAYER_CHANNELS], la_last;
static bool la_done;
static uint8_t heard_y, heard_lit, target_name_note, heard_name_note;

static uint8_t kara_note_y(uint8_t note) {
    return (uint8_t)(KARA_BASE_Y - KARA_SEMI_PX * (note - GAME_RECORDER_LOW_NOTE));
}
static uint8_t kara_heard_y(uint16_t hz) {
    int16_t rel2, y;
    if (!hz) return KARA_HIDDEN;
    rel2 = (int16_t)game_pitch_lane_half_steps(hz) - 2 * (int16_t)(GAME_RECORDER_LOW_NOTE - GAME_LANE_LOW_NOTE);
    y = (int16_t)KARA_BASE_Y - KARA_SEMI_PX * rel2 / 2;
    if (y < (int16_t)KARA_TOP + 1) y = KARA_TOP + 1;
    if (y > (int16_t)KARA_BOTTOM - 1) y = KARA_BOTTOM - 1;
    return (uint8_t)y;
}
static uint16_t kara_tick(uint32_t ms) { return (uint16_t)(ms / GAME_SCROLL_MS_PER_PX); }
static uint8_t kara_x(uint16_t tick, uint16_t now) {
    uint16_t dx;
    if (tick <= now) return KARA_NOW_X + 1U;
    dx = tick - now;
    if (dx >= (uint16_t)(KARA_RIGHT - KARA_NOW_X)) return KARA_RIGHT + 1U;
    return (uint8_t)(KARA_NOW_X + 1U + dx);
}
static void kara_span(int16_t x0, int16_t x1, uint8_t y, uint16_t color) {
    if (x0 <= x1) tft_fill_rect((uint8_t)x0, y - 1U, (uint8_t)(x1 - x0 + 1), 3, color);
}
static void kara_push(uint32_t start, uint8_t note) {
    uint8_t i = (uint8_t)((kara_head + kara_count) & (KARA_SLOTS - 1U));
    kara_start[i] = kara_tick(start); kara_note[i] = note;
    kara_x0[i] = 1; kara_x1[i] = 0;
    ++kara_count;
}
/* Same target rule as the game loop, applied once per timestamp. */
static void la_commit(void) {
    uint8_t note = game_recorder_note(game_middle_note(la_notes, transpose_offset));
    if (note != la_last) { kara_push(la_time, note); la_last = note; }
}
static bool la_step(void) {
    uint8_t event[4];
    uint32_t delay;
    if (la_done || kara_count + 2U > KARA_SLOTS) return false;
    if ((uint32_t)la_offset + 4UL > selected_bytes || !read_song_event(la_offset, event) ||
        !game_valid_event(event)) { la_done = true; return false; }
    la_offset += 4;
    delay = game_event_delay(event);
    if (delay) { la_commit(); la_time += delay; }
    if (event[2] == 0xFE || event[2] == 0xFF) {
        la_commit();
        if (la_last) { kara_push(la_time, 0); la_last = 0; }
        la_done = true;
    } else if (event[2] >= 1U && event[2] <= PLAYER_CHANNELS) {
        la_notes[event[2] - 1U] = event[3] <= 127U ? event[3] : 0;
    }
    return true;
}
/* Read in bursts so the two cursors swap SD sectors at most about once a second. */
static void la_refill(uint32_t now) {
    if (la_done || la_time >= now + KARA_HORIZON_MS) return;
    while (la_time < now + KARA_HORIZON_MS + 1500UL && la_step()) { }
}
static void kara_draw(uint32_t now_ms) {
    uint8_t k, i, next, y, note;
    int16_t ox0, ox1, nx0, nx1;
    uint16_t end, now = kara_tick(now_ms);
    /* Retire bars that have fully passed the now line. */
    while (kara_count >= 2U && kara_start[(kara_head + 1U) & (KARA_SLOTS - 1U)] <= now) {
        i = kara_head;
        note = kara_note[i] & (uint8_t)~KARA_LIT;
        if (note) kara_span(kara_x0[i], kara_x1[i], kara_note_y(note), BLACK);
        kara_head = (uint8_t)((kara_head + 1U) & (KARA_SLOTS - 1U));
        --kara_count;
    }
    for (k = 0; k < kara_count; ++k) {
        uint8_t lit;
        i = (uint8_t)((kara_head + k) & (KARA_SLOTS - 1U));
        note = kara_note[i] & (uint8_t)~KARA_LIT;
        if (!note) continue;
        next = (uint8_t)((i + 1U) & (KARA_SLOTS - 1U));
        end = (k + 1U < kara_count) ? kara_start[next] : kara_tick(la_time);
        y = kara_note_y(note);
        ox0 = kara_x0[i]; ox1 = kara_x1[i];
        nx0 = kara_x(kara_start[i], now);
        nx1 = (int16_t)kara_x(end, now) - 2;
        if (nx1 > (int16_t)KARA_RIGHT) nx1 = KARA_RIGHT;
        /* The bar on the now line lights up while the player is in tune. */
        lit = (kara_start[i] <= now && current_state == STATE_PLAY_MUSIC && game_debug.feedback == 0) ? KARA_LIT : 0U;
        if (ox0 <= ox1) {
            kara_span(ox0, ox1 < nx0 - 1 ? ox1 : nx0 - 1, y, BLACK);
            kara_span(ox0 > nx1 + 1 ? ox0 : nx1 + 1, ox1, y, BLACK);
        }
        if (lit != (kara_note[i] & KARA_LIT) || ox0 > ox1) kara_span(nx0, nx1, y, lit ? GREEN : CYAN);
        else {
            kara_span(nx0, nx1 < ox0 - 1 ? nx1 : ox0 - 1, y, CYAN);
            kara_span(nx0 > ox1 + 1 ? nx0 : ox1 + 1, nx1, y, CYAN);
        }
        kara_note[i] = (uint8_t)(note | lit);
        if (nx0 <= nx1) { kara_x0[i] = (uint8_t)nx0; kara_x1[i] = (uint8_t)nx1; }
        else { kara_x0[i] = 1; kara_x1[i] = 0; }
    }
}
static void kara_heard(void) {
    uint8_t y = current_state == STATE_PAUSED ? KARA_HIDDEN : kara_heard_y(game_debug.heard_hz);
    uint8_t lit = game_debug.feedback == 0 ? 1U : 0U;
    if (y == heard_y && lit == heard_lit) return;
    if (heard_y != KARA_HIDDEN) tft_fill_rect(KARA_NOW_X - 9U, heard_y - 1U, 8, 3, BLACK);
    if (y != KARA_HIDDEN) tft_fill_rect(KARA_NOW_X - 9U, y - 1U, 8, 3, lit ? GREEN : YELLOW);
    heard_y = y; heard_lit = lit;
}

/* Note name above the lane, redrawn only when the note changes. */
static void game_name(uint8_t x,uint8_t *current,uint8_t next,uint16_t color) {
    char text[GAME_NOTE_NAME_LEN+1U];
    if (*current==next) return;
    *current=next;
    game_note_name(next,text);
    tft_text(x,14,text,color,BLACK,1);
}

static void game_screen(const char *name) {
    char label[3];
    tft_fill(BLACK);
    tft_text(2,3,name,WHITE,BLACK,1);
    tft_fill_rect(KARA_NOW_X,KARA_TOP,1,KARA_BOTTOM-KARA_TOP+1U,WHITE);
    /* C of each octave on the left scale. */
    for (uint8_t note=GAME_RECORDER_LOW_NOTE;note<=GAME_RECORDER_HIGH_NOTE;++note) {
        if (note%12U) continue;
        label[0]='C'; label[1]=(char)('0'+note/12U-1U); label[2]=0;
        tft_text(1,kara_note_y(note)-3U,label,WHITE,BLACK,1);
    }
    tft_text(2,148,"RC0 PAUSE / STOP",WHITE,BLACK,1);
    heard_y=KARA_HIDDEN; heard_lit=0;
    target_name_note=heard_name_note=GAME_NAME_UNSET;
}

static void game_screen_field(uint8_t field,uint32_t now) {
    char number[6];
    if(field==0) {
        kara_draw(now);
        kara_heard();
        game_name(2,&target_name_note,game_debug.target_note,CYAN);
    } else if(field==1) {
        game_name(68,&heard_name_note,
                  current_state==STATE_PAUSED?0:game_hz_to_note(game_debug.heard_hz),YELLOW);
    } else if(field==2) {
        const char *state;
        char ready[11];
        if(current_state==STATE_PAUSED) state="PAUSED    ";
        else if(now<GAME_LEAD_IN_MS) {
            uint8_t left=(uint8_t)((GAME_LEAD_IN_MS-now+999UL)/1000UL);
            memcpy(ready,"READY     ",11); ready[6]=(char)('0'+(left>9U?9U:left));
            state=ready;
        }
        else if(!game_debug.target_hz) state="REST/RANGE";
        else if(pitch_debug.status==5) state="ADC WAIT  ";
        else if(pitch_debug.status==3) state="CLIP      ";
        else if(pitch_debug.status==2) state="SILENT    ";
        else if(game_debug.feedback==2) state="NO PITCH  ";
        else if(game_debug.feedback<0) state="TOO LOW   ";
        else if(game_debug.feedback>0) state="TOO HIGH  ";
        else state="IN TUNE   ";
        tft_text(2,134,state,YELLOW,BLACK,1);
    } else {
        game_number(number,game_debug.score);
        tft_text(96,134,number,WHITE,BLACK,1);
    }
}

/* Nonblocking button handling. Song clock freezes on pause, wall-clock hold
   duration remains based on the shared 20 ms tick. */
static void game_buttons(uint8_t *held_ticks,bool *long_stop) {
    if (!tick_20ms_flag) return;
    tick_20ms_flag=0;
    if (game_rc0_down()) {
        if (*held_ticks<250U) ++*held_ticks;
        if ((uint16_t)*held_ticks*20U>=GAME_STOP_HOLD_MS && !*long_stop) {
            *long_stop=true; is_playing=false;
        }
    } else {
        if(*held_ticks>=2U && !*long_stop) {
            if(current_state==STATE_PLAY_MUSIC) {
                current_state=STATE_PAUSED;
                audio_stop();
                AUDIO_TICK_IE=0;
                LATD|=0x1F;
            } else {
                current_state=STATE_PLAY_MUSIC;
                Update_All_Channels_Pitch();
                AUDIO_TICK_IF=0;
                AUDIO_TICK_IE=1;
                game_debug.last_sample_ms=game_now();
                game_debug.heard_hz=0;
                game_debug.feedback=game_debug.target_hz ? 2 : 3;
                game_capture_start();
            }
            game_screen_field(2,game_now());
        }
        *held_ticks=0;
    }
}

/* High score per catalog slot in data EEPROM: [start lo, start hi, score lo, score hi].
   The song start sector is the signature, so a rewritten catalog resets the slot. */
#define GAME_BEST_BASE 0x10U
static uint8_t ee_read(uint8_t address) {
    EEADR=address; EECON1bits.EEPGD=0; EECON1bits.CFGS=0; EECON1bits.RD=1;
    return EEDATA;
}
static void ee_write(uint8_t address,uint8_t value) {
    uint8_t gie;
    if (ee_read(address)==value) return;
    EEADR=address; EEDATA=value;
    EECON1bits.EEPGD=0; EECON1bits.CFGS=0; EECON1bits.WREN=1;
    gie=INTCONbits.GIE;
    INTCONbits.GIE=0;
    EECON2=0x55; EECON2=0xAA; EECON1bits.WR=1;
    INTCONbits.GIE=gie;
    while (EECON1bits.WR) { }
    EECON1bits.WREN=0;
}
static uint16_t game_best_read(uint8_t index) {
    uint8_t a=(uint8_t)(GAME_BEST_BASE+4U*index);
    if (index>=MAX_SONGS) return 0;
    if (ee_read(a)!=(uint8_t)selected_start || ee_read(a+1U)!=(uint8_t)(selected_start>>8)) return 0;
    return (uint16_t)ee_read(a+2U) | ((uint16_t)ee_read(a+3U)<<8);
}
static void game_best_write(uint8_t index,uint16_t score) {
    uint8_t a=(uint8_t)(GAME_BEST_BASE+4U*index);
    if (index>=MAX_SONGS) return;
    ee_write(a,(uint8_t)selected_start); ee_write(a+1U,(uint8_t)(selected_start>>8));
    ee_write(a+2U,(uint8_t)score); ee_write(a+3U,(uint8_t)(score>>8));
}

static bool game_read_next(uint16_t *offset,uint8_t event[4],uint32_t *deadline) {
    if ((uint32_t)*offset+4UL>selected_bytes) {sd_music_status=16;return false;}
    if (!read_song_event(*offset,event)) return false;
    *offset+=4;
    if(!game_valid_event(event)) {
        sd_music_status=16;return false;
    }
    *deadline+=game_event_delay(event);
    return true;
}

static void game_stat_row(uint8_t y,const char *label,uint16_t val){
    char value[6];
    tft_text(4,y,label,WHITE,BLACK,1);
    game_number(value,val);
    tft_text(65,y,value,WHITE,BLACK,1);
}

static void game_round(const char *name,uint8_t index) {
    uint16_t offset=0,last_score=65535U;
    uint8_t event[4],held=0,field=1;
    uint32_t deadline=GAME_LEAD_IN_MS,now,last_ui=0,last_target_ui=0,late;
#if TFT_UART_MIRROR
    uint32_t last_watch=0;
#endif
    bool long_stop=false,ended=false;
    loaded_song_sector=0xFFFFFFFFUL;
    sd_music_status=0;
    game_reset(&game_debug);
    game_debug_frames=game_debug_max_late_ms=game_debug_max_analysis_ms=0;
    game_debug_capture_timeouts=0;
    pitch_debug.status=0;
    game_screen(name);
    game_score_write(0);
    menu_reset_buttons();
    /* Game offsets are 16-bit; v2.0 Bluetooth songs may be longer, so play the first 64 KB. */
    if(selected_bytes>65532UL) selected_bytes=65532UL;
    if(selected_bytes<8 || !read_song_event(0,event)) {sd_music_status=16;return;}
    if(!game_valid_header(event)) {sd_music_status=16;return;}
    offset=4;
    if(!game_read_next(&offset,event,&deadline)) return;
    /* Fill the look-ahead before the clock starts so the first bars are on screen. */
    la_offset=4; la_time=GAME_LEAD_IN_MS; la_last=0; la_done=false;
    memset(la_notes,0,sizeof(la_notes));
    kara_head=kara_count=0;
    la_refill(0);
    game_screen_field(0,0);
    All_Buzzers_Off();
    INTCONbits.GIEL=0;game_elapsed_ms=0;INTCONbits.GIEL=1;
    current_state=STATE_PLAY_MUSIC;game_active=true;is_playing=true;
    game_capture_start();
    while(is_playing) {
        game_buttons(&held,&long_stop);
        if(!is_playing) break;
        if(current_state==STATE_PAUSED) continue;
        now=game_now();
        /* Apply simultaneous events as a group before choosing the middle voice. */
        while(now>=deadline && is_playing) {
            late=now-deadline;
            if(late>game_debug_max_late_ms)
                game_debug_max_late_ms=late>65535UL?65535U:(uint16_t)late;
            if(event[2]==0xFE || event[2]==0xFF) {ended=true;is_playing=false;break;}
            if(event[2]) Execute_Packet(event[2],event[3]);
            if(!game_read_next(&offset,event,&deadline)) {is_playing=false;break;}
        }
        if(!is_playing) break;
        la_refill(now);
        game_target(&game_debug,
                    game_recorder_note(game_middle_note(base_notes,transpose_offset)),now);
        game_pitch_service();
#if TFT_UART_MIRROR
        if(now-last_watch>=500U) {
            last_watch=now;
            mirror_byte(MIRROR_SYNC); mirror_byte('W');
            mirror_word(game_debug.target_hz); mirror_word(game_debug.heard_hz);
            mirror_word(game_debug.score); mirror_word(game_debug.targets);
            mirror_word(game_debug_frames); mirror_word(game_debug_max_analysis_ms);
            mirror_word(game_debug_max_late_ms);
            mirror_byte(pitch_debug.status); mirror_byte((uint8_t)game_debug.feedback);
        }
#endif
        if(game_debug.score!=last_score) {
            last_score=game_debug.score;game_score_write(last_score);
        }
        if(now-last_target_ui>=GAME_TARGET_UI_MS) {
            last_target_ui=now;game_screen_field(0,now);
        } else if(now-last_ui>=GAME_UI_INTERVAL_MS) {
            last_ui=now;game_screen_field(field,now);field=(field>=3U)?1U:(uint8_t)(field+1U);
        }
    }
    audio_stop();
    now=ended?deadline:game_now();game_active=false;
    game_finish(&game_debug,now);
    All_Buzzers_Off();AUDIO_TICK_IE=0;current_state=STATE_IDLE;
    game_score_write(game_debug.score);
    if(!sd_music_status) {
        char value[6],grade[2];
        uint16_t best=game_best_read(index);
        bool record=ended && game_debug.score>best;
        if (record) game_best_write(index,game_debug.score);
        grade[0]=game_grade(game_debug.score,game_debug.targets);grade[1]=0;
        tft_fill(BLACK);
        tft_text(4,15,ended?"FINISHED":"STOPPED",CYAN,BLACK,2);
        game_number(value,game_debug.score);tft_text(4,48,value,YELLOW,BLACK,2);
        tft_text(96,40,grade,grade[0]=='S'?YELLOW:WHITE,BLACK,4);
        game_stat_row(80,"TARGETS",game_debug.targets);
        game_stat_row(96,"SCORED",game_debug.passed);
        game_stat_row(108,"BEST",record?game_debug.score:best);
        if (record) tft_text(100,108,"NEW!",YELLOW,BLACK,1);
        tft_text(4,124,"RB2 REPLAY",YELLOW,BLACK,1);
        tft_text(4,143,"RC0 BACK",YELLOW,BLACK,1);
    }
}

static void play_game(const char *name,uint8_t index) {
    int8_t saved_transpose=transpose_offset;
    bool saved_vibrato=vibrato_enabled;
    uint8_t saved_duty=duty_mode,key;
    transpose_offset=GAME_TRANSPOSE;vibrato_enabled=false;duty_mode=0;
    for(;;) {
        game_round(name,index);
        if(sd_music_status) break;
        menu_reset_buttons();
        do {key=menu_event();} while(!(key&12U));
        menu_reset_buttons();
        if(key&8U) break;
    }
    audio_stop();game_active=false;is_playing=false;current_state=STATE_IDLE;
    All_Buzzers_Off();AUDIO_TICK_IE=0;
    transpose_offset=saved_transpose;vibrato_enabled=saved_vibrato;duty_mode=saved_duty;
}
#endif
