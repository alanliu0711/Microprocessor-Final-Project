#include <xc.h>
#include <stdint.h>
#include <stdbool.h>
#include "config.h"
#include "game_core.h"
#include "pitch_engine.h"
#include "audio_capture.h"
#include "score_display.h"

// === PIC18F4520 Configuration Bits ===
#pragma config OSC = INTIO67    // ??????RA6/RA7 ???? I/O
#pragma config FCMEN = OFF
#pragma config IESO = OFF
#pragma config PWRT = ON        // ?????????
#pragma config BOREN = SBORDIS
#pragma config WDT = OFF        // ?????
#pragma config MCLRE = ON       // MCLR ?? (Pin 1 ?? 10k? ??? 5V)
#pragma config LPT1OSC = OFF
#pragma config PBADEN = OFF     // PORTB ??????? I/O
#pragma config LVP = OFF        // ??????? (?? RB5 ??? 6)
#pragma config XINST = OFF

#define MAX_HW_CHANNELS PLAYER_CHANNELS
#define ACTIVE_CHANNELS MAX_HW_CHANNELS
#define LOW_NOTE_LIMIT PLAYER_LOW_NOTE_LIMIT
#define NOTE_MAX_MS 400U
#define NOTE_GAP_MS 20U

// === ??????? ===
typedef enum {
    STATE_IDLE = 0,
    STATE_PLAY_MUSIC,
    STATE_PAUSED
} SystemState_t;

volatile SystemState_t current_state = STATE_PLAY_MUSIC;

// === ??????????? ===
static volatile uint8_t ch_period_floor[MAX_HW_CHANNELS];
static volatile uint8_t ch_period_fraction[MAX_HW_CHANNELS];
static volatile uint8_t ch_fraction_carry[MAX_HW_CHANNELS];
/* Requested pulse widths are latched by Timer2 at waveform boundaries. */
static volatile uint8_t ch_next_high_ticks[MAX_HW_CHANNELS];
static volatile uint8_t volume_dirty;
volatile uint8_t ch_full_period[MAX_HW_CHANNELS] = {0}; // ??????? (??: 50us)
volatile uint8_t ch_high_ticks[MAX_HW_CHANNELS] = {0};  // ??????? (?????????)
volatile uint8_t ch_counter[MAX_HW_CHANNELS] = {0};     // ??????
volatile uint16_t delay_ms_counter = 0;                  // ?????????
volatile uint16_t note_gate_ms_counter[MAX_HW_CHANNELS] = {0};
volatile uint8_t  tick_20ms_flag = 0;                    // 20ms ??????

uint8_t base_notes[MAX_HW_CHANNELS] = {0}; // ????? MIDI ??
int8_t  transpose_offset = 0;              // ????? (-12 ~ +12 ??)
uint8_t tempo_percent = 100;               // ??????? (40% ~ 200%, ????)
bool    vibrato_enabled = false;           // ??????
uint8_t vibrato_step = 0;                  // ?? LFO ??
uint8_t duty_mode = 0;                     // ????: 0=50%(??), 1=25%(??), 2=12.5%(?????)

bool is_playing = false;
static volatile bool game_active = false;
static volatile uint32_t game_elapsed_ms;
static bool bt_user_stop=false;

static void Reset_Playback_Effects(void) {
    transpose_offset=0;
    tempo_percent=100;
    vibrato_enabled=false;
    vibrato_step=0;
    duty_mode=0;
}

// === MIDI ?? (0~127) ??????????? (??: 50us, 20kHz??) ===
/* Q8 waveform period at 20 kHz for MIDI notes 40..107. The ISR
   alternates between adjacent integer periods using the fractional byte. */
#define FIRST_PERIOD_NOTE 40U
static const uint16_t midi_period_q8[] = {
    62131, 58644, 55352, 52246, 49313, 46545, 43933, 41467,
    39140, 36943, 34870, 32913, 31065, 29322, 27676, 26123,
    24657, 23273, 21967, 20734, 19570, 18472, 17435, 16456,
    15533, 14661, 13838, 13061, 12328, 11636, 10983, 10367,
    9785, 9236, 8717, 8228, 7766, 7330, 6919, 6531,
    6164, 5818, 5492, 5183, 4892, 4618, 4359, 4114,
    3883, 3665, 3460, 3265, 3082, 2909, 2746, 2592,
    2446, 2309, 2179, 2057, 1942, 1833, 1730, 1633,
    1541, 1455, 1373, 1296,
};

// ??????????
const int8_t vibrato_table[8] = {0, 1, 2, 1, 0, -1, -2, -1};

// === ?????????? 5 ??????? (?? 4-Byte ????) ===
// SD storage, TFT interface, and Bluetooth song transfer.
#include "sd_music_storage.h"
#include "tft_ui.h"
#include "bluetooth_stream.h"
/* Constant false when Bluetooth is left out, so its playback paths are not linked. */
#if BLUETOOTH_ENABLE
#define BT_PLAYBACK bluetooth_playback
#else
#define BT_PLAYBACK false
#endif

/* Main-loop only; Timer1 must be masked while active periods are inspected.
   Shortest Q8 period wins, including octave folding, transpose and vibrato.
   Equal periods prefer the lowest channel index. */
static void Refresh_Channel_Volumes(void) {
    uint8_t leader = MAX_HW_CHANNELS;
    uint8_t best_period = 255U, best_fraction = 255U;
    for (uint8_t i = 0; i < MAX_HW_CHANNELS; ++i) {
        if (ch_full_period[i]) {
            uint8_t p = ch_period_floor[i], f = ch_period_fraction[i];
            if (p < best_period || (p == best_period && f < best_fraction)) {
                leader = i; best_period = p; best_fraction = f;
            }
        }
    }
    for (uint8_t i = 0; i < MAX_HW_CHANNELS; ++i) {
        uint8_t width = 0;
        if (ch_full_period[i]) {
            uint8_t p = ch_period_floor[i];
            /* Preserve the existing duty effect on the melody. Background
               stays near 6.25%, with a minimum of one 50 us tick. */
            width = p >> 4;
            if (i == leader) {
                width = p >> 1;
                if (duty_mode) width >>= 1;
                if (duty_mode == 2U) width >>= 1;
            }
            if (!width) width = 1;
        }
        ch_next_high_ticks[i] = width;
    }
    volume_dirty = 0;
}

static void Service_Channel_Volumes(void) {
    if (volume_dirty) {
        uint8_t enabled = PIE1bits.TMR1IE;
        PIE1bits.TMR1IE = 0;
        Refresh_Channel_Volumes();
        PIE1bits.TMR1IE = enabled;
    }
}

void Update_All_Channels_Pitch(void) {
    int8_t vib_delta = vibrato_enabled ? vibrato_table[vibrato_step] : 0;
    uint8_t timer1_enabled = PIE1bits.TMR1IE;
    /* Prevent a gate expiry from racing the pitch/volume update. */
    PIE1bits.TMR1IE = 0;
    for (uint8_t i = 0; i < MAX_HW_CHANNELS; i++) {
        uint8_t note = base_notes[i];
        if (note == 0) {
            AUDIO_TICK_IE = 0;
            ch_period_floor[i] = 0;
            ch_full_period[i] = 0;
            ch_high_ticks[i] = 0;
            ch_next_high_ticks[i] = 0;
            ch_counter[i] = 0;
            AUDIO_TICK_IE = 1;
            continue;
        }

        // 1. ????? (Transpose)
        uint8_t actual_note = game_effective_note(note, transpose_offset);

        // 2. ????????????????
        uint16_t period_q8 = midi_period_q8[actual_note - FIRST_PERIOD_NOTE];
        int16_t adjusted_period = (int16_t)(period_q8 >> 8) + vib_delta;
        uint8_t fraction = (uint8_t)period_q8;
        if (adjusted_period < 5) {
            adjusted_period = 5;
            fraction = 0;
        }
        uint8_t period = (uint8_t)adjusted_period;

        AUDIO_TICK_IE = 0;
        if (!ch_full_period[i] || ch_period_floor[i] != period ||
            ch_period_fraction[i] != fraction) {
            ch_full_period[i] = period;
            ch_period_floor[i] = period;
            ch_period_fraction[i] = fraction;
            ch_fraction_carry[i] = 0;
            ch_counter[i] = 0;
            ch_high_ticks[i] = 1;
            ch_next_high_ticks[i] = 1;
            LATD |= (uint8_t)(1U << i);
        }
        AUDIO_TICK_IE = 1;
    }
    Refresh_Channel_Volumes();
    PIE1bits.TMR1IE = timer1_enabled;
}

// === ??????? (?????????) ===
void All_Buzzers_Off(void) {
    uint8_t timer1_enabled = PIE1bits.TMR1IE;
    PIE1bits.TMR1IE = 0;
    AUDIO_TICK_IE = 0;
    for (uint8_t i = 0; i < MAX_HW_CHANNELS; i++) {
        note_gate_ms_counter[i] = 0;
        base_notes[i] = 0;
        ch_full_period[i] = 0;
        ch_high_ticks[i] = 0;
        ch_next_high_ticks[i] = 0;
        ch_counter[i] = 0;
    }
    volume_dirty = 0;
    LATD |= 0x1F;
    AUDIO_TICK_IE = 1;
    PIE1bits.TMR1IE = timer1_enabled;
}

// === 7 ??????? (? 20ms ???????????????) ===
// Buttons are active low: RB0 pitch, RB1 tempo, RB2 effect, RC0 pause/stop.
// A second tap within 300 ms chooses the alternate action. A single tap
// is committed when that window expires. A hold on RC0 for 2 seconds stops.
static void ui_playback_status(bool force);
void Scan_All_Buttons(void) {
    static uint8_t previous = 0x07, stable = 0x07, debounce = 0;
    static uint8_t pending = 0, tap_age = 0;
    static uint8_t pause_previous = 1, pause_ticks = 0;
    static bool pause_held = false;
    uint8_t raw = PORTB & 0x07;
    uint8_t pause_now = PORTCbits.RC0;
    bool pitch_changed = false;
    int8_t old_transpose=transpose_offset;
    uint8_t old_tempo=tempo_percent, old_duty=duty_mode;
    bool old_vibrato=vibrato_enabled;
    SystemState_t old_state=current_state;

    if (raw == previous) {
        if (debounce < 2) debounce++;
    } else debounce = 0;
    previous = raw;
    if (debounce >= 2) {
        uint8_t pressed = stable & (uint8_t)~raw & 0x07;
        stable = raw;
        if (current_state == STATE_PLAY_MUSIC && pressed) {
            for (uint8_t bit = 0; bit < 3; bit++) {
                uint8_t mask = (uint8_t)(1U << bit);
                if (!(pressed & mask)) continue;
                if (pending == mask && tap_age < 15) {
                    pending = 0;
                    if (bit == 0 && transpose_offset > -12) { transpose_offset--; pitch_changed = true; }
                    if (bit == 1 && tempo_percent < 200) tempo_percent += 10;
                    if (bit == 2) { duty_mode = (duty_mode + 1) % 3; pitch_changed = true; }
                } else if (pending == 0) {
                    pending = mask;
                    tap_age = 0;
                }
            }
        }
    }
    if (pending && ++tap_age >= 15) {
        if (current_state == STATE_PLAY_MUSIC) {
            if (pending == 1 && transpose_offset < 12) { transpose_offset++; pitch_changed = true; }
            if (pending == 2 && tempo_percent > 40) tempo_percent -= 10;
            if (pending == 4) { vibrato_enabled = !vibrato_enabled; pitch_changed = true; }
        }
        pending = 0;
    }
    if (!pause_now) {
        if (pause_ticks < 100) pause_ticks++;
        if (pause_ticks >= 100 && !pause_held) {
            pause_held = true;
            current_state = STATE_IDLE;
            is_playing = false;
            if (BT_PLAYBACK) bt_user_stop=true;
            All_Buzzers_Off();
        }
    } else {
        if (!pause_previous && !pause_held && pause_ticks >= 2 && current_state != STATE_IDLE) {
            if (current_state == STATE_PLAY_MUSIC) {
                current_state = STATE_PAUSED;
                All_Buzzers_Off();
            } else {
                current_state = STATE_PLAY_MUSIC;
                Update_All_Channels_Pitch();
            }
        }
        pause_ticks = 0;
        pause_held = false;
    }
    pause_previous = pause_now;
    if (pitch_changed) Update_All_Channels_Pitch();
    if (old_transpose!=transpose_offset || old_tempo!=tempo_percent ||
        old_duty!=duty_mode || old_vibrato!=vibrato_enabled ||
        old_state!=current_state) ui_playback_status(false);
}

void __interrupt(low_priority) ISR(void) {
    // 1. Timer0 (50us ??)??? 5 ?????????????
    if (AUDIO_TICK_IE && AUDIO_TICK_IF) {
        AUDIO_TICK_IF = 0;
    

        // Fixed masks and 8-bit counters keep the 20 kHz ISR short.
#define VOICE_TICK(N, MASK) do { \
    if (ch_full_period[N]) { \
        if (++ch_counter[N] >= ch_full_period[N]) { \
            uint8_t accum=(uint8_t)(ch_fraction_carry[N]+ch_period_fraction[N]); \
            ch_full_period[N]=ch_period_floor[N]+(accum<ch_fraction_carry[N]); \
            ch_fraction_carry[N]=accum; \
            ch_high_ticks[N]=ch_next_high_ticks[N]; \
            ch_counter[N]=0; LATD &= (uint8_t)~(MASK); \
        } else if (ch_counter[N] == ch_high_ticks[N]) LATD |= (MASK); \
    } else LATD |= (MASK); \
} while (0)
        VOICE_TICK(0, 0x01U); VOICE_TICK(1, 0x02U); VOICE_TICK(2, 0x04U);
        VOICE_TICK(3, 0x08U); VOICE_TICK(4, 0x10U);
#undef VOICE_TICK

    }

    // 2. Timer1 (1ms ??)????? & 20ms ????
    if (PIE1bits.TMR1IE && PIR1bits.TMR1IF) {
        PIR1bits.TMR1IF = 0;
        TMR1H = 0xFC;
        TMR1L = 0x18;

        if (game_active && current_state == STATE_PLAY_MUSIC) ++game_elapsed_ms;

        // ??????????????????????????
        if (current_state == STATE_PLAY_MUSIC && delay_ms_counter > 0) {
            delay_ms_counter--;
        }
        if (current_state == STATE_PLAY_MUSIC && !game_active) {
            for (uint8_t i = 0; i < ACTIVE_CHANNELS; i++) {
                if (note_gate_ms_counter[i] > 0 && --note_gate_ms_counter[i] == 0) {
                    base_notes[i] = 0;
                    ch_full_period[i] = 0;
                    ch_high_ticks[i] = 0;
                    ch_next_high_ticks[i] = 0;
                    ch_counter[i] = 0;
                    LATD |= (1 << i);
                    volume_dirty = 1;
                }
            }
        }

        static uint8_t ms_sub_cnt = 0;
        if (++ms_sub_cnt >= 20) {
            ms_sub_cnt = 0;
            tick_20ms_flag = 1;
        }
    }
#if BLUETOOTH_ENABLE
    if (PIR1bits.RCIF || RCSTAbits.OERR) bt_uart_irq();
#endif
}

void System_Init(void) {
    INTCONbits.GIE=0;
    RCONbits.IPEN=1;
    IPR1bits.TMR2IP=0;
    IPR1bits.TMR1IP=0;
    IPR1bits.RCIP=0;            // Bluetooth UART uses the low-priority vector; ADC owns high.
    OSCCONbits.IRCF = 0b111;    // ????? 8MHz
    OSCTUNEbits.PLLEN = 1;      // ?? 4x PLL -> Fosc = 32MHz

    ADCON1 = 0x0F;              // ???????? I/O
    LATD |= 0xE0;               // Keep TFT CS, DC, RESET high before outputs are enabled.
    TRISD = 0x00;               // PORTD ???? (RD0~RD4 ????)
    LATD |= 0x1F;
    TRISB = 0xFF;               // RB0~RB5 ??????
    INTCON2bits.RBPU = 0;       // ?? PORTB ???????
    TRISCbits.TRISC0 = 1;       // RC0 ???????? (?? 10k? ??)
    // Timer2: hardware auto-reload at 50 us. Timer0 remains available.
    T0CON = 0;
    PR2 = 99; TMR2 = 0; T2CON = 0x05; // Fosc/4 / 4 / 100 = 20 kHz, hardware auto-reload.

    AUDIO_TICK_IF = 0;
    AUDIO_TICK_IE = 1;
    // Timer1: 16-bit, 1:8 Prescaler -> 1ms ??
    T1CON = 0b10110001;
    TMR1H = 0xFC;
    TMR1L = 0x18;
    PIR1bits.TMR1IF = 0;
    PIE1bits.TMR1IE = 1;
    INTCONbits.PEIE = 1;
    INTCONbits.GIE = 1;
}

void Execute_Packet(uint8_t ch_cmd, uint8_t note_data) {
    if (ch_cmd == 0xFE || ch_cmd == 0xFF) {
        All_Buzzers_Off();
        is_playing = false;
    } else if (ch_cmd >= 1 && ch_cmd <= MAX_HW_CHANNELS) {
        note_gate_ms_counter[ch_cmd - 1] = 0;
        base_notes[ch_cmd - 1] = (note_data <= 127) ? note_data : 0;
        Update_All_Channels_Pitch();
    }
}

// Menu mapping: RB0 previous, RB1 next, RB2 confirm, RC0 back.
// During playback the same pins keep their pitch/tempo/effect/pause functions.
static uint8_t menu_previous=0x0F, menu_stable=0x0F, menu_debounce=0;

static uint8_t menu_raw(void) {
#if TFT_UART_MIRROR
    /* Virtual-screen build: RC0 may be left unconnected, so only the PC drives it. */
    mirror_poll();
    return (uint8_t)(((PORTB & 0x07U) | 0x08U) & (uint8_t)~mirror_buttons);
#else
    return (PORTB & 0x07U) | (PORTCbits.RC0 ? 0x08U : 0U);
#endif
}

static void menu_reset_buttons(void) {
    while (menu_raw()!=0x0F) { if (tick_20ms_flag) tick_20ms_flag=0; }
    menu_previous=menu_stable=0x0F;
    menu_debounce=0;
    tick_20ms_flag=0;
}

static uint8_t menu_event(void) {
    while (!tick_20ms_flag) { }
    tick_20ms_flag=0;
    uint8_t raw=menu_raw();
    if (raw==menu_previous) {
        if (menu_debounce<2) menu_debounce++;
    } else menu_debounce=0;
    menu_previous=raw;
    if (menu_debounce<2 || raw==menu_stable) return 0;
    uint8_t pressed=menu_stable & (uint8_t)~raw & 0x0F;
    menu_stable=raw;
    return pressed;
}

static void ui_message(const char *heading, const char *line) {
    tft_fill(BLACK);
    tft_text(6,18,heading,CYAN,BLACK,2);
    tft_text(6,70,line,WHITE,BLACK,1);
    tft_text(6,135,"RC0 BACK",YELLOW,BLACK,1);
}

static void ui_welcome(void) {
    tft_fill(BLACK);
    tft_text(12,25,"WELCOME",CYAN,BLACK,2);
    tft_text(10,75,"PIC MUSIC PLAYER",WHITE,BLACK,1);
    tft_text(25,125,"RB2 START",YELLOW,BLACK,1);
    menu_reset_buttons();
    while (!(menu_event() & 0x04U)) { }
    menu_reset_buttons();
}

/* Mode menu: only the modes built into this firmware are listed. */
static const char *const mode_labels[]={"GAME",
#if BLUETOOTH_ENABLE
    "BLUETOOTH",
#endif
    "SD CARD",
#if MIC_CHECK_ENABLE
    "MIC CHECK",
#endif
};
static const uint8_t mode_ids[]={0,
#if BLUETOOTH_ENABLE
    1,
#endif
    2,
#if MIC_CHECK_ENABLE
    3,
#endif
};
#define MODE_COUNT ((uint8_t)sizeof(mode_ids))

static void ui_modes(uint8_t selected) {
    tft_fill(BLACK);
    tft_text(4,8,"SELECT MODE",CYAN,BLACK,1);
    for (uint8_t i=0;i<MODE_COUNT;i++) {
        uint8_t y=(uint8_t)(36U+i*24U);
        uint16_t bg=(i==selected)?BLUE:BLACK;
        tft_fill_rect(4,y-3,120,22,bg);
        tft_text(12,y,mode_labels[i],WHITE,bg,1);
    }
    tft_text(3,137,"RB0< RB1> RB2 OK",YELLOW,BLACK,1);
}

static uint8_t ui_select_mode(void) {
    uint8_t selected=0;
    ui_modes(selected);
    menu_reset_buttons();
    for (;;) {
        uint8_t key=menu_event();
        if (key&1U) { selected=(selected==0)?(uint8_t)(MODE_COUNT-1U):(uint8_t)(selected-1); ui_modes(selected); }
        else if (key&2U) { selected=(selected+1U==MODE_COUNT)?0:(uint8_t)(selected+1); ui_modes(selected); }
        else if (key&4U) { menu_reset_buttons(); return mode_ids[selected]; }
    }
}

static uint8_t name_length(const char *name) {
    uint8_t n=0; while (n<16 && name[n]) n++; return n;
}

static void ui_song_name(const char *name,uint8_t scroll) {
    char visible[11];
    uint8_t length=name_length(name);
    for (uint8_t i=0;i<10;i++) {
        uint8_t at=(uint8_t)(scroll+i);
        visible[i]=(at<length)?name[at]:' ';
    }
    visible[10]=0;
    tft_fill_rect(2,62,124,25,BLUE);
    tft_text(4,66,visible,WHITE,BLUE,2);
}

static void ui_song(uint8_t index,uint8_t count,const char *name,uint8_t scroll) {
    tft_fill(BLACK);
    tft_text(7,9,"SD SONGS",CYAN,BLACK,2);
    char position[6];
    position[0]=(char)('0'+(index+1)/10); position[1]=(char)('0'+(index+1)%10);
    position[2]='/'; position[3]=(char)('0'+count/10); position[4]=(char)('0'+count%10); position[5]=0;
    tft_text(48,40,position,WHITE,BLACK,1);
    ui_song_name(name,scroll);
    tft_text(7,108,"RB0 PREV RB1 NEXT",WHITE,BLACK,1);
    tft_text(7,126,"RB2 PLAY/HOLD DEL",YELLOW,BLACK,1);
    tft_text(7,143,"RC0 MODES",WHITE,BLACK,1);
}

static void ui_playing(const char *name) {
    tft_fill(BLACK);
    tft_text(7,7,"MUSIC",CYAN,BLACK,2);
    tft_text(7,32,name,WHITE,BLACK,1);
    ui_playback_status(true);
    tft_text(7,143,"RC0 PAUSE/HOLD STOP",YELLOW,BLACK,1);
}

static void ui_playback_status(bool force) {
    static int8_t shown_pitch=127;
    static uint8_t shown_speed=0, shown_duty=255, shown_vibrato=255, shown_state=255;
    char pitch[10]="PITCH +00";
    uint8_t amount=(transpose_offset<0)?(uint8_t)(-transpose_offset):(uint8_t)transpose_offset;
    pitch[6]=(transpose_offset<0)?'-':'+';
    pitch[7]=(char)('0'+amount/10);
    pitch[8]=(char)('0'+amount%10);
    char speed[11]="SPEED 000%";
    speed[6]=(char)('0'+tempo_percent/100);
    speed[7]=(char)('0'+(tempo_percent/10)%10);
    speed[8]=(char)('0'+tempo_percent%10);
    static const char *const duty_labels[3]={"LEAD 50%","LEAD 25%","LEAD 12%"};
    if (force || shown_pitch!=transpose_offset) {
        tft_fill_rect(4,53,120,10,BLACK); tft_text(7,55,pitch,WHITE,BLACK,1);
        shown_pitch=transpose_offset;
    }
    if (force || shown_speed!=tempo_percent) {
        tft_fill_rect(4,68,120,10,BLACK); tft_text(7,70,speed,WHITE,BLACK,1);
        shown_speed=tempo_percent;
    }
    if (force || shown_vibrato!=(uint8_t)vibrato_enabled) {
        tft_fill_rect(4,83,120,10,BLACK);
        tft_text(7,85,vibrato_enabled?"VIBRATO ON":"VIBRATO OFF",WHITE,BLACK,1);
        shown_vibrato=(uint8_t)vibrato_enabled;
    }
    if (force || shown_duty!=duty_mode) {
        tft_fill_rect(4,98,120,10,BLACK); tft_text(7,100,duty_labels[duty_mode],WHITE,BLACK,1);
        shown_duty=duty_mode;
    }
    if (force || shown_state!=(uint8_t)current_state) {
        tft_fill_rect(4,116,120,10,BLACK);
        tft_text(7,118,current_state==STATE_PAUSED?"PAUSED":"PLAYING",CYAN,BLACK,1);
        shown_state=(uint8_t)current_state;
    }
}

static void ui_error(uint8_t code) {
    char number[3]={(char)('0'+code/10),(char)('0'+code%10),0};
    ui_message("SD ERROR","CODE:");
    tft_text(48,70,number,RED,BLACK,1);
    menu_reset_buttons();
    while (!(menu_event() & (0x08U|0x04U))) { }
    menu_reset_buttons();
}

static bool ui_confirm_delete(const char *name) {
    tft_fill(BLACK);
    tft_text(5,14,"DELETE SONG?",RED,BLACK,2);
    tft_text(5,66,name,WHITE,BLACK,1);
    tft_text(5,112,"RB2 YES",YELLOW,BLACK,1);
    tft_text(5,135,"RC0 CANCEL",WHITE,BLACK,1);
    menu_reset_buttons();
    for (;;) {
        uint8_t key=menu_event();
        if (key&8U) { menu_reset_buttons(); return false; }
        if (key&4U) { menu_reset_buttons(); return true; }
    }
}

static bool sd_prepare(void) {
    sd_music_status=0;
#if SONG_SOURCE_FLASH
    return true; /* Song lives in program memory; no card to read. */
#else
    ui_message("SD CARD","READING CARD");
    PIE1bits.TMR1IE=0;
    OSCTUNEbits.PLLEN=0; // 8 MHz, SPI Fosc/64 = 125 kHz for card initialization.
    sd_spi_setup();
    bool ok=sd_initialize_card();
    if (!ok) sd_music_status=1;
    if (ok) { ok=sd_get_capacity(); if (!ok) sd_music_status=2; }
    if (ok) {
        if (!sd_read_block(0)) { sd_music_status=3; ok=false; }
        else if (previous_test_pattern()) {
            blank_catalog();
            ok=sd_write_block(0) && sd_read_block(0) && valid_catalog();
            if (!ok) sd_music_status=4;
        } else if (!valid_catalog()) { sd_music_status=4; ok=false; }
    }
    OSCTUNEbits.PLLEN=1; // 32 MHz; SPI Fosc/64 = 500 kHz for playback and TFT.
    TMR1H=0xFC; TMR1L=0x18; PIR1bits.TMR1IF=0;
    PIE1bits.TMR1IE=1;
    return ok;
#endif
}

static void play_selected_song(void);
static void play_game(const char *name, uint8_t index);

static void ui_sd_songs(bool for_game) {
    if (!sd_prepare()) { ui_error(sd_music_status); return; }
    uint8_t count;
    if (!sd_catalog_count(&count)) { ui_error(14); return; }
    if (!count) { ui_message("SD SONGS","NO SONGS"); menu_reset_buttons();
        while (!(menu_event() & (0x08U|0x04U))) { } menu_reset_buttons(); return; }
    uint8_t index=0, scroll=0, scroll_ticks=0;
    char name[17];
    if (!sd_catalog_entry(index,name)) { ui_error(14); return; }
    ui_song(index,count,name,scroll);
    menu_reset_buttons();
    for (;;) {
        uint8_t key=menu_event();
        if (key&8U) { menu_reset_buttons(); return; }
        if (key&1U) { index=(index==0)?(uint8_t)(count-1):(uint8_t)(index-1); scroll=0; }
        else if (key&2U) { index=(index+1U==count)?0:(uint8_t)(index+1); scroll=0; }
        else if (key&4U) {
            uint8_t hold_ticks=0;
            while (!(PORTB&0x04U) && hold_ticks<100U) {
                while (!tick_20ms_flag) { }
                tick_20ms_flag=0;
                hold_ticks++;
            }
            if (hold_ticks>=100U) {
                if (ui_confirm_delete(name)) {
                    ui_message("SD CARD","DELETING");
                    if (!sd_catalog_delete(index)) { ui_error(18); return; }
                    count--;
                    if (!count) { ui_message("SD SONGS","NO SONGS");
                        while (!(menu_event() & (0x08U|0x04U))) { }
                        menu_reset_buttons(); return; }
                    if (index>=count) index=count-1U;
                    scroll=scroll_ticks=0;
                    if (!sd_catalog_entry(index,name)) { ui_error(14); return; }
                }
                ui_song(index,count,name,scroll);
                continue;
            }
            if (!sd_catalog_select(index)) { ui_error(14); return; }
            menu_reset_buttons();
            if (for_game) play_game(name,index);
            else { ui_playing(name); play_selected_song(); }
            if (sd_music_status) ui_error(sd_music_status);
            menu_reset_buttons();
            return; // Playback finishes or long stop: return to mode menu.
        }
        if (key&3U) {
            if (!sd_catalog_entry(index,name)) { ui_error(14); return; }
            scroll_ticks=0; ui_song(index,count,name,scroll);
        } else if (++scroll_ticks>=20 && name_length(name)>10) {
            scroll_ticks=0;
            scroll++;
            if (scroll>name_length(name)-10+3) scroll=0;
            ui_song_name(name,scroll);
        }
    }
}

static void ui_bluetooth_mode(void) {
    if (!sd_prepare()) { ui_error(sd_music_status); return; }
    bt_active=bt_done=bt_failed=false;
    bt_user_stop=false;
    bt_received=bt_committed=0;
    bt_uart_init();
    ui_message("BLUETOOTH","WAIT PC");
    uint8_t held=0;
    while (!bt_active || (bt_committed<BT_PREBUFFER_BYTES && !bt_done)) {
        bt_service();
        if (bt_failed) break;
        if (tick_20ms_flag) {
            tick_20ms_flag=0;
            if (!PORTCbits.RC0) {
                if (++held>=3) break;
            } else held=0;
        }
    }
    if (bt_active && !bt_failed && held<3) {
        selected_start=bt_start_sector;
        selected_bytes=bt_total;
        bt_cached_start=0xFFFFFFFFUL;
        bluetooth_playback=true;
        ui_playing(bt_name);
        play_selected_song();
        bluetooth_playback=false;
        if (sd_music_status) ui_error(sd_music_status);
        else if (bt_user_stop) bt_send_reply(4);
        else if (!bt_done) {
            ui_message("BLUETOOTH","SAVING SONG");
            while (!bt_done && !bt_failed) {
                bt_service();
                if (tick_20ms_flag) {
                    tick_20ms_flag=0;
                    if (!PORTCbits.RC0) { bt_user_stop=true; break; }
                }
            }
            if (bt_failed) ui_error(16);
            else if (bt_user_stop) bt_send_reply(4);
        }
    } else if (bt_failed) ui_error(16);
    else if (held>=3 && bt_active) bt_send_reply(4);
    bt_uart_off();
    menu_reset_buttons();
}
static void play_selected_song(void) {
    Reset_Playback_Effects();
    ui_playback_status(false);
    const uint32_t total_bytes=selected_bytes;
    uint32_t byte_idx=0;
    is_playing=true;
    current_state=STATE_PLAY_MUSIC;
    All_Buzzers_Off();
    AUDIO_TICK_IE=1;
        while (is_playing && (byte_idx + 4UL <= total_bytes)) {
            uint8_t event[4];
            if (BT_PLAYBACK) {
                bool showed_wait=false;
                uint8_t wait_ticks=0;
                if ((uint32_t)byte_idx+4UL>bt_committed) All_Buzzers_Off();
                while (is_playing && (uint32_t)byte_idx+4UL>bt_committed && !bt_failed) {
                    bt_service();
                    if (tick_20ms_flag) {
                        tick_20ms_flag=0;
                        Scan_All_Buttons();
                        if (wait_ticks<25) wait_ticks++;
                        if (wait_ticks==25 && !showed_wait) {
                            All_Buzzers_Off();
                            current_state=STATE_PAUSED;
                            ui_message("BLUETOOTH","BUFFERING");
                            showed_wait=true;
                        }
                    }
                }
                if (!is_playing || bt_failed) { is_playing=false; break; }
                if (showed_wait) { current_state=STATE_PLAY_MUSIC; ui_playing(bt_name); }
                if (!bt_read_event(byte_idx,event)) {
                    sd_music_status=(bt_read_status==2)?17:15;
                    is_playing=false;
                    break;
                }
            } else if (!read_song_event(byte_idx, event)) { is_playing=false; break; }
            byte_idx += 4;
            uint8_t b0 = event[0];
            uint8_t b1 = event[1];
            uint8_t ch_cmd = event[2];
            uint8_t note_data = event[3];
            if (ch_cmd == 0xFD) continue; // ??????
            // ???? Tempo ?????????????
            uint32_t raw_ms = ((uint32_t)b0 << 8) | b1;
            uint16_t scaled_ms = (uint16_t)((raw_ms * tempo_percent) / 100);
            if (scaled_ms > 0) {
                PIE1bits.TMR1IE = 0;
                delay_ms_counter = scaled_ms;
                // Only the channel addressed by the upcoming event is gated.
                if (ch_cmd >= 1 && ch_cmd <= ACTIVE_CHANNELS &&
                    base_notes[ch_cmd - 1] != 0 && scaled_ms > NOTE_GAP_MS) {
                    uint16_t gate_ms = scaled_ms - NOTE_GAP_MS;
                    // A deliberate note-off keeps its full duration.
                    if (note_data > 0 && gate_ms > NOTE_MAX_MS) {
                        gate_ms = NOTE_MAX_MS;
                    }
                    note_gate_ms_counter[ch_cmd - 1] = gate_ms;
                }
                PIE1bits.TMR1IE = 1;
                // ????????? (??? RC0 ???delay_ms_counter ??????????????)
                while (is_playing && (delay_ms_counter > 0 || current_state == STATE_PAUSED)) {
                    Service_Channel_Volumes();
                    if (BT_PLAYBACK) {
                        if (current_state==STATE_PAUSED || delay_ms_counter>150) bt_service();
                        if (delay_ms_counter>50 && (byte_idx&(BT_PREFETCH_BYTES-1U))==0 &&
                            (uint32_t)byte_idx<bt_committed) (void)bt_read_window(byte_idx);
                    }
                    if (tick_20ms_flag) {
                        tick_20ms_flag = 0;
                        Scan_All_Buttons();
                        if (current_state == STATE_PLAY_MUSIC && vibrato_enabled) {
                            vibrato_step = (vibrato_step + 1) & 0x07;
                            Update_All_Channels_Pitch();
                        }
                    }
                }
            }
            Execute_Packet(ch_cmd, note_data);
        }
    All_Buzzers_Off();
    AUDIO_TICK_IE=0;
    current_state=STATE_IDLE;
    is_playing=false;
    Reset_Playback_Effects();
}

#include "game_runtime.h"
#if MIC_CHECK_ENABLE
#include "mic_check.h"
#endif

void main(void) {
    System_Init();
    mirror_init();
    sd_spi_setup();
    AUDIO_TICK_IE=0;
    current_state=STATE_IDLE;
    is_playing=false;
    tft_init();
    score_display_init();
    ui_welcome();
    for (;;) {
        uint8_t mode=ui_select_mode();
        if (mode==2) ui_sd_songs(false);
        else if (mode==0) ui_sd_songs(true);
#if MIC_CHECK_ENABLE
        else if (mode==3) mic_check();
#endif
#if BLUETOOTH_ENABLE
        else if (mode==1) ui_bluetooth_mode();
#endif
    }
}
