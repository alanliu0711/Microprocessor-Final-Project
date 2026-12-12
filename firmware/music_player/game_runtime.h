#ifndef GAME_RUNTIME_H
#define GAME_RUNTIME_H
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

static uint32_t game_now(void) {
    uint32_t now;
    uint8_t enabled=INTCONbits.GIEL;
    INTCONbits.GIEL=0;
    now=game_elapsed_ms;
    INTCONbits.GIEL=enabled;
    return now;
}

static void game_capture_start(void) {
    capture_ms=game_now();
    capture_generation=game_debug.generation;
    analyzing=0;
    audio_start();
}

static void game_pitch_service(void) {
    uint32_t duration;
    if (!audio_ready) {
        if(game_now()-capture_ms>PITCH_CAPTURE_TIMEOUT_MS) {
            ++game_debug_capture_timeouts;
            game_debug.heard_hz=0;game_debug.feedback=2;
            game_capture_start();
            pitch_debug.status=5;
        }
        return;
    }
    if (!analyzing) { pitch_begin(&pitch_debug,audio_samples); analyzing=1; }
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

/* Both markers share a semitone scale. Keep them in separate lanes so
   erasing either marker never clears the other marker or the octave ticks. */
#define GAME_LANE_BOTTOM 124U
#define GAME_MARKER_HIDDEN 255U
static uint8_t target_marker_y, heard_marker_y;
static uint8_t target_name_note, heard_name_note;
#define GAME_NAME_UNSET 255U

static void game_ruler(void) {
    tft_fill_rect(63,33,1,93,WHITE);
    /* Mark octaves on the common ruler between the two lanes. */
    for (uint8_t note=60;note<=96;note+=12) {
        uint8_t y=GAME_LANE_BOTTOM-2U*(note-GAME_LANE_LOW_NOTE);
        tft_fill_rect(58,y,11,1,WHITE);
    }
}

/* Note name above each lane, redrawn only when the note changes. */
static void game_name(uint8_t x,uint8_t *current,uint8_t next,uint16_t color) {
    char text[GAME_NOTE_NAME_LEN+1U];
    if (*current==next) return;
    *current=next;
    game_note_name(next,text);
    tft_text(x,18,text,color,BLACK,1);
}

static uint8_t game_pitch_y(uint16_t hz) {
    if (!hz) return GAME_MARKER_HIDDEN;
    return (uint8_t)(GAME_LANE_BOTTOM - game_pitch_lane_half_steps(hz));
}

static void game_marker(uint8_t x,uint8_t width,uint8_t *current,uint8_t next,uint16_t color) {
    if (*current==next) return;
    if (*current!=GAME_MARKER_HIDDEN) tft_fill_rect(x,*current-1U,width,3,BLACK);
    if (next!=GAME_MARKER_HIDDEN) tft_fill_rect(x,next-1U,width,3,color);
    *current=next;
}

static void game_screen(const char *name) {
    tft_fill(BLACK);
    tft_text(4,4,name,WHITE,BLACK,1);
    game_ruler();
    tft_text(4,148,"RC0 PAUSE / STOP",WHITE,BLACK,1);
    target_marker_y=heard_marker_y=GAME_MARKER_HIDDEN;
    target_name_note=heard_name_note=GAME_NAME_UNSET;
}

/* 3-2-1 in the middle of the empty lanes before the accompaniment starts. */
static void game_countdown(void) {
    char digit[2]={0,0};
    for (uint8_t n=3;n>0;--n) {
        digit[0]=(char)('0'+n);
        tft_text(52,62,digit,WHITE,BLACK,4);
        tick_20ms_flag=0;
        for (uint8_t t=0;t<50U;) if (tick_20ms_flag) {tick_20ms_flag=0;++t;}
    }
    tft_fill_rect(52,62,24,32,BLACK);
    game_ruler();
}

static void game_screen_field(uint8_t field) {
    char number[6];
    if(field==0) {
        game_marker(12,44,&target_marker_y,
                    game_pitch_y(game_note_hz(game_debug.target_note)),CYAN);
        game_marker(71,44,&heard_marker_y,game_pitch_y(game_debug.heard_hz),YELLOW);
        game_name(4,&target_name_note,game_debug.target_note,CYAN);
    } else if(field==1) {
        game_name(68,&heard_name_note,
                  current_state==STATE_PAUSED?0:game_hz_to_note(game_debug.heard_hz),YELLOW);
    } else if(field==2) {
        const char *state;
        if(current_state==STATE_PAUSED) state="PAUSED    ";
        else if(!game_debug.target_hz) state="REST/RANGE";
        else if(pitch_debug.status==5) state="ADC WAIT  ";
        else if(pitch_debug.status==3) state="CLIP      ";
        else if(pitch_debug.status==2) state="SILENT    ";
        else if(game_debug.feedback==2) state="NO PITCH  ";
        else if(game_debug.feedback<0) state="TOO LOW   ";
        else if(game_debug.feedback>0) state="TOO HIGH  ";
        else state="IN TUNE   ";
        tft_text(4,132,state,YELLOW,BLACK,1);
    } else {
        game_number(number,game_debug.score);
        tft_text(94,132,number,WHITE,BLACK,1);
    }
}

/* Nonblocking button handling. Song clock freezes on pause, wall-clock hold
   duration remains based on the shared 20 ms tick. */
static void game_buttons(uint8_t *held_ticks,bool *long_stop) {
    if (!tick_20ms_flag) return;
    tick_20ms_flag=0;
    if (!PORTCbits.RC0) {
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
            game_screen_field(2);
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

static void game_round(const char *name,uint8_t index) {
    uint16_t offset=0,last_score=65535U;
    uint8_t event[4],held=0,field=1;
    uint32_t deadline=0,now,last_ui=0,last_target_ui=0,late;
    bool long_stop=false,ended=false;
    loaded_song_sector=0xFFFFFFFFUL;
    sd_music_status=0;
    game_reset(&game_debug);
    game_debug_frames=game_debug_max_late_ms=game_debug_max_analysis_ms=0;
    game_debug_capture_timeouts=0;
    pitch_debug.status=0;
    game_screen(name);
    score_display_write(0);
    menu_reset_buttons();
    if(selected_bytes<8 || !read_song_event(0,event)) {sd_music_status=16;return;}
    if(!game_valid_header(event)) {sd_music_status=16;return;}
    offset=4;
    if(!game_read_next(&offset,event,&deadline)) return;
    game_countdown();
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
        game_target(&game_debug,
                    game_recorder_note(game_middle_note(base_notes,transpose_offset)),now);
        game_pitch_service();
        if(game_debug.score!=last_score) {
            last_score=game_debug.score;score_display_write(last_score);
        }
        if(now-last_target_ui>=GAME_TARGET_UI_MS) {
            last_target_ui=now;game_screen_field(0);
        } else if(now-last_ui>=GAME_UI_INTERVAL_MS) {
            last_ui=now;game_screen_field(field);field=(field>=3U)?1U:(uint8_t)(field+1U);
        }
    }
    audio_stop();
    now=ended?deadline:game_now();game_active=false;
    game_finish(&game_debug,now);
    All_Buzzers_Off();AUDIO_TICK_IE=0;current_state=STATE_IDLE;
    score_display_write(game_debug.score);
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
        tft_text(4,80,"TARGETS",WHITE,BLACK,1);
        game_number(value,game_debug.targets);tft_text(65,80,value,WHITE,BLACK,1);
        tft_text(4,96,"SCORED",WHITE,BLACK,1);
        game_number(value,game_debug.passed);tft_text(65,96,value,WHITE,BLACK,1);
        tft_text(4,108,"BEST",WHITE,BLACK,1);
        game_number(value,record?game_debug.score:best);tft_text(65,108,value,WHITE,BLACK,1);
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
