#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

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

#define _XTAL_FREQ 32000000UL
#define MAX_HW_CHANNELS 5
#define ACTIVE_CHANNELS MAX_HW_CHANNELS
#define LOW_NOTE_LIMIT 57U // A3 and lower are shifted up one octave in full-song mode.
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
volatile uint16_t ch_full_period[MAX_HW_CHANNELS] = {0}; // ??????? (??: 50us)
volatile uint16_t ch_high_ticks[MAX_HW_CHANNELS] = {0};  // ??????? (?????????)
volatile uint16_t ch_counter[MAX_HW_CHANNELS] = {0};     // ??????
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
static bool bt_user_stop=false;

static void Reset_Playback_Effects(void) {
    transpose_offset=0;
    tempo_percent=100;
    vibrato_enabled=false;
    vibrato_step=0;
    duty_mode=0;
}

// === MIDI ?? (0~127) ??????????? (??: 50us, 20kHz??) ===
const uint16_t midi_to_full_period[128] = {
       0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,
       0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,
     612,  577,  545,  514,  485,  458,  432,  408,  385,  364,  343,  324,
     306,  289,  272,  257,  243,  229,  216,  204,  193,  182,  172,  162,
     153,  144,  136,  129,  121,  115,  108,  102,   96,   91,   86,   81,
      76,   72,   68,   64,   61,   57,   54,   51,   48,   45,   43,   40,
      38,   36,   34,   32,   30,   29,   27,   26,   24,   23,   21,   20,
      19,   18,   17,   16,   15,   14,   14,   13,   12,   11,   11,   10,
      10,    9,    9,    8,    8,    7,    7,    6,    6,    6,    5,    5,
       0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,
       0,    0,    0,    0,    0,    0,    0,    0,
};

// ??????????
const int8_t vibrato_table[8] = {0, 1, 2, 1, 0, -1, -2, -1};

// === ?????????? 5 ??????? (?? 4-Byte ????) ===
// SD storage, TFT interface, and Bluetooth song transfer.
#include "sd_music_storage.h"
#include "tft_ui.h"
#include "bluetooth_stream.h"

void Update_All_Channels_Pitch(void) {
    int8_t vib_delta = vibrato_enabled ? vibrato_table[vibrato_step] : 0;
    // The translator reuses buzzer channels, so the highest active note
    // is treated as the melody at each event.
    uint8_t melody_channel = 0;
    uint8_t highest_note = 0;
    for (uint8_t i = 0; i < ACTIVE_CHANNELS; i++) {
        if (base_notes[i] > highest_note) {
            highest_note = base_notes[i];
            melody_channel = i;
        }
    }

    for (uint8_t i = 0; i < MAX_HW_CHANNELS; i++) {
        uint8_t note = base_notes[i];
        if (note == 0) {
            INTCONbits.TMR0IE = 0;
            ch_full_period[i] = 0;
            ch_high_ticks[i] = 0;
            INTCONbits.TMR0IE = 1;
            continue;
        }

        // 1. ????? (Transpose)
        int16_t actual_note = (int16_t)note + transpose_offset;
        while (actual_note <= LOW_NOTE_LIMIT) actual_note += 12;
        if (actual_note < 24) actual_note = 24;
        if (actual_note > 107) actual_note = 107;

        // 2. ????????????????
        int16_t period = (int16_t)midi_to_full_period[actual_note] + vib_delta;
        if (period < 6) period = 6;

        // Use the same duty cycle for every active buzzer.
        uint16_t high_t = (uint16_t)period >> (1U + duty_mode);
        if (high_t == 0) high_t = 1;
        INTCONbits.TMR0IE = 0;
        ch_full_period[i] = (uint16_t)period;
        ch_high_ticks[i] = high_t;
        INTCONbits.TMR0IE = 1;
    }
}

// === ??????? (?????????) ===
void All_Buzzers_Off(void) {
    INTCONbits.TMR0IE = 0;
    for (uint8_t i = 0; i < MAX_HW_CHANNELS; i++) {
        note_gate_ms_counter[i] = 0;
        base_notes[i] = 0;
        ch_full_period[i] = 0;
        ch_high_ticks[i] = 0;
        ch_counter[i] = 0;
    }
    LATD |= 0x1F;
    INTCONbits.TMR0IE = 1;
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
            if (bluetooth_playback) bt_user_stop=true;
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

void __interrupt() ISR(void) {
    // 1. Timer0 (50us ??)??? 5 ?????????????
    if (INTCONbits.TMR0IF) {
        INTCONbits.TMR0IF = 0;
        TMR0L = 56;

        for (uint8_t i = 0; i < ACTIVE_CHANNELS; i++) {
            if (ch_full_period[i] > 0) {
                uint16_t cnt = ++ch_counter[i];
                if (cnt >= ch_full_period[i]) {
                    ch_counter[i] = 0;
                    LATD &= ~(1 << i);
                } else if (cnt == ch_high_ticks[i]) {
                    LATD |= (1 << i);
                }
            } else {
                LATD |= (1 << i);
            }
        }
    }

    // 2. Timer1 (1ms ??)????? & 20ms ????
    if (PIR1bits.TMR1IF) {
        PIR1bits.TMR1IF = 0;
        TMR1H = 0xFC;
        TMR1L = 0x18;

        // ??????????????????????????
        if (current_state == STATE_PLAY_MUSIC && delay_ms_counter > 0) {
            delay_ms_counter--;
        }
        if (current_state == STATE_PLAY_MUSIC) {
            for (uint8_t i = 0; i < ACTIVE_CHANNELS; i++) {
                if (note_gate_ms_counter[i] > 0 && --note_gate_ms_counter[i] == 0) {
                    base_notes[i] = 0;
                    ch_full_period[i] = 0;
                    ch_high_ticks[i] = 0;
                    ch_counter[i] = 0;
                    LATD |= (1 << i);
                }
            }
        }

        static uint8_t ms_sub_cnt = 0;
        if (++ms_sub_cnt >= 20) {
            ms_sub_cnt = 0;
            tick_20ms_flag = 1;
        }
    }
    if (PIR1bits.RCIF || RCSTAbits.OERR) bt_uart_irq();
}

void System_Init(void) {
    OSCCONbits.IRCF = 0b111;    // ????? 8MHz
    OSCTUNEbits.PLLEN = 1;      // ?? 4x PLL -> Fosc = 32MHz

    ADCON1 = 0x0F;              // ???????? I/O
    LATD |= 0xE0;               // Keep TFT CS, DC, RESET high before outputs are enabled.
    TRISD = 0x00;               // PORTD ???? (RD0~RD4 ????)
    LATD |= 0x1F;
    TRISB = 0xFF;               // RB0~RB5 ??????
    INTCON2bits.RBPU = 0;       // ?? PORTB ???????
    TRISCbits.TRISC0 = 1;       // RC0 ???????? (?? 10k? ??)
    // Timer0: 8-bit, 1:2 Prescaler -> 50us ??
    T0CON = 0b11000000;
    TMR0L = 56;
    INTCONbits.TMR0IF = 0;
    INTCONbits.TMR0IE = 1;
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
    return (PORTB & 0x07U) | (PORTCbits.RC0 ? 0x08U : 0U);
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

static void ui_modes(uint8_t selected) {
    static const char *const labels[3]={"GAME","BLUETOOTH","SD CARD"};
    tft_fill(BLACK);
    tft_text(4,8,"SELECT MODE",CYAN,BLACK,1);
    for (uint8_t i=0;i<3;i++) {
        uint8_t y=(uint8_t)(42U+i*28U);
        uint16_t bg=(i==selected)?BLUE:BLACK;
        tft_fill_rect(4,y-3,120,22,bg);
        tft_text(12,y,labels[i],WHITE,bg,1);
    }
    tft_text(3,137,"RB0< RB1> RB2 OK",YELLOW,BLACK,1);
}

static uint8_t ui_select_mode(void) {
    uint8_t selected=0;
    ui_modes(selected);
    menu_reset_buttons();
    for (;;) {
        uint8_t key=menu_event();
        if (key&1U) { selected=(selected==0)?2:(uint8_t)(selected-1); ui_modes(selected); }
        else if (key&2U) { selected=(selected==2)?0:(uint8_t)(selected+1); ui_modes(selected); }
        else if (key&4U) { menu_reset_buttons(); return selected; }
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
    static const char *const duty_labels[3]={"DUTY 50%","DUTY 25%","DUTY 12%"};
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
}

static void play_selected_song(void);

static void ui_sd_songs(void) {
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
            ui_playing(name);
            play_selected_song();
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
    INTCONbits.TMR0IE=1;
        while (is_playing && (byte_idx + 4UL <= total_bytes)) {
            uint8_t event[4];
            if (bluetooth_playback) {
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
                    if (bluetooth_playback) {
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
    INTCONbits.TMR0IE=0;
    current_state=STATE_IDLE;
    is_playing=false;
    Reset_Playback_Effects();
}

void main(void) {
    System_Init();
    sd_spi_setup();
    INTCONbits.TMR0IE=0;
    current_state=STATE_IDLE;
    is_playing=false;
    tft_init();
    ui_welcome();
    for (;;) {
        uint8_t mode=ui_select_mode();
        if (mode==2) ui_sd_songs();
        else if (mode==1) ui_bluetooth_mode();
        else {
            ui_message("GAME","COMING SOON");
            menu_reset_buttons();
            while (!(menu_event() & (0x08U|0x04U))) { }
            menu_reset_buttons();
        }
    }
}
