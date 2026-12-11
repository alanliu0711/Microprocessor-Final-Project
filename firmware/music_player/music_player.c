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
#define TEST_ACTIVE_CHANNELS MAX_HW_CHANNELS
#define LOW_NOTE_LIMIT 57U // A3 and lower are shifted up one octave in full-song mode.
#define TEST_NOTE_MAX_MS 400U
#define TEST_NOTE_GAP_MS 20U // Change to 10U or 30U for the next listening comparison.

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
// Built-in source data for the first SD write: stupid-song.mid, five channels.
#include "stupid_song_data.h"
#include "sd_music_storage.h"

void Update_All_Channels_Pitch(void) {
    int8_t vib_delta = vibrato_enabled ? vibrato_table[vibrato_step] : 0;
    // The translator reuses buzzer channels, so the highest active note
    // is treated as the melody at each event.
    uint8_t melody_channel = 0;
    uint8_t highest_note = 0;
    for (uint8_t i = 0; i < TEST_ACTIVE_CHANNELS; i++) {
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

        // Default: melody 50%, accompaniment 20%. Keep both adjustable.
        uint16_t high_t;
        if (i == melody_channel) {
            high_t = (uint16_t)period >> (1U + duty_mode);
        } else {
            high_t = ((uint16_t)period / 5U) >> duty_mode;
        }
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
void Scan_All_Buttons(void) {
    static uint8_t previous = 0x07, stable = 0x07, debounce = 0;
    static uint8_t pending = 0, tap_age = 0;
    static uint8_t pause_previous = 1, pause_ticks = 0;
    static bool pause_held = false;
    uint8_t raw = PORTB & 0x07;
    uint8_t pause_now = PORTCbits.RC0;
    bool pitch_changed = false;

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
}

void __interrupt() ISR(void) {
    // 1. Timer0 (50us ??)??? 5 ?????????????
    if (INTCONbits.TMR0IF) {
        INTCONbits.TMR0IF = 0;
        TMR0L = 56;

        for (uint8_t i = 0; i < TEST_ACTIVE_CHANNELS; i++) {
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
            for (uint8_t i = 0; i < TEST_ACTIVE_CHANNELS; i++) {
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

void main(void) {
    OSCCONbits.IRCF = 0b111;
    OSCTUNEbits.PLLEN = 0;
    ADCON1 = 0x0F;
    LATD |= 0xE0;               // TFT deselected while SD uses shared SPI.
    TRISDbits.TRISD5 = 0;
    TRISDbits.TRISD6 = 0;
    TRISDbits.TRISD7 = 0;
    sd_spi_setup();
    if (!sd_initialize_card()) { sd_music_status=1; goto failed; }
    if (!sd_get_capacity()) { sd_music_status=2; goto failed; }
    if (!find_or_append_stupid_song()) goto failed;
    System_Init();
    __delay_ms(300);
    const uint16_t total_bytes = selected_bytes;
    while (1) {
        uint16_t byte_idx = 0;
        is_playing = true;
        current_state = STATE_PLAY_MUSIC;
        All_Buzzers_Off();
        while (is_playing && (byte_idx + 3 < total_bytes)) {
            uint8_t event[4];
            if (!read_song_event(byte_idx, event)) { is_playing=false; break; }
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
                if (ch_cmd >= 1 && ch_cmd <= TEST_ACTIVE_CHANNELS &&
                    base_notes[ch_cmd - 1] != 0 && scaled_ms > TEST_NOTE_GAP_MS) {
                    uint16_t gate_ms = scaled_ms - TEST_NOTE_GAP_MS;
                    // A deliberate note-off keeps its full duration.
                    if (note_data > 0 && gate_ms > TEST_NOTE_MAX_MS) {
                        gate_ms = TEST_NOTE_MAX_MS;
                    }
                    note_gate_ms_counter[ch_cmd - 1] = gate_ms;
                }
                PIE1bits.TMR1IE = 1;
                // ????????? (??? RC0 ???delay_ms_counter ??????????????)
                while (is_playing && (delay_ms_counter > 0 || current_state == STATE_PAUSED)) {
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
            // A zero-delay pitch change otherwise leaves no silent interval.
            if (ch_cmd >= 1 && ch_cmd <= TEST_ACTIVE_CHANNELS &&
                note_data > 0 && base_notes[ch_cmd - 1] != 0) {
                uint8_t channel = ch_cmd - 1;
                INTCONbits.TMR0IE = 0;
                base_notes[channel] = 0;
                ch_full_period[channel] = 0;
                ch_high_ticks[channel] = 0;
                ch_counter[channel] = 0;
                note_gate_ms_counter[channel] = 0;
                LATD |= (1 << channel);
                INTCONbits.TMR0IE = 1;

                PIE1bits.TMR1IE = 0;
                delay_ms_counter = TEST_NOTE_GAP_MS;
                PIE1bits.TMR1IE = 1;
                while (is_playing && (delay_ms_counter > 0 || current_state == STATE_PAUSED)) {
                    if (tick_20ms_flag) {
                        tick_20ms_flag = 0;
                        Scan_All_Buttons();
                    }
                }
            }
            if (!is_playing) break;
            Execute_Packet(ch_cmd, note_data);
        }
        // Stop after one song; a reset is required to start this test again.
        All_Buzzers_Off();
        current_state = STATE_IDLE;
        INTCONbits.TMR0IE = 0;
        PIE1bits.TMR1IE = 0;
        break;
    }
    if (sd_music_status) goto failed;
    while (1) { }
failed:
    LATD |= 0x1F;
    TRISD &= (uint8_t)~1U;
    while (1) {
        for (uint8_t i=0; i<sd_music_status; i++) {
            for (uint8_t cycle=0; cycle<90; cycle++) {
                LATDbits.LATD0=0; __delay_us(500);
                LATDbits.LATD0=1; __delay_us(500);
            }
            __delay_ms(180);
        }
        __delay_ms(1500);
    }
}
