#ifndef PLAYBACK_ENGINE_H
#define PLAYBACK_ENGINE_H

/* Included once by music_player.c after storage, TFT and Bluetooth helpers.
   Audio waveform, timer interrupts, playback buttons and hardware startup. */

static uint8_t playing_note[MAX_HW_CHANNELS] = {0};

void Update_All_Channels_Pitch(void) {
    int8_t vib_delta = vibrato_enabled ? vibrato_table[vibrato_step] : 0;
    uint8_t active_notes[MAX_HW_CHANNELS];
    uint8_t output_notes[MAX_HW_CHANNELS];

    for (uint8_t i = 0; i < MAX_HW_CHANNELS; i++) {
        active_notes[i] = ch_full_period[i] ? playing_note[i] : 0;
    }
    player_output_notes(base_notes, transpose_offset, active_notes, output_notes);

    for (uint8_t i = 0; i < MAX_HW_CHANNELS; i++) {
        uint8_t actual_note = output_notes[i];
        playing_note[i] = actual_note;
        if (actual_note == 0) {
            AUDIO_TICK_IE = 0;
            ch_period_floor[i] = 0;
            ch_full_period[i] = 0;
            ch_high_ticks[i] = 0;
            ch_counter[i] = 0;
            AUDIO_TICK_IE = 1;
            continue;
        }

        uint16_t period_q8 = midi_period_q8[actual_note - PLAYER_FIRST_PERIOD_NOTE];
        int16_t adjusted_period = (int16_t)(period_q8 >> 8) + vib_delta;
        uint8_t fraction = (uint8_t)period_q8;
        if (adjusted_period < 5) {
            adjusted_period = 5;
            fraction = 0;
        }
        uint8_t period = (uint8_t)adjusted_period;

        // Channel 0 is the dedicated melody voice; channels 1..4 are accompaniment.
        uint8_t duty_shift = (i == 0) ? (game_active ? 2U : 1U) : (uint8_t)(2U + duty_mode);
        uint16_t high_t = (uint16_t)period >> duty_shift;
        if (high_t == 0) high_t = 1;
        AUDIO_TICK_IE = 0;
        if (!ch_full_period[i] || ch_period_floor[i] != period ||
            ch_period_fraction[i] != fraction) {
            ch_full_period[i] = period;
            ch_period_floor[i] = period;
            ch_period_fraction[i] = fraction;
            ch_fraction_carry[i] = 0;
            ch_counter[i] = 0;
        }
        ch_high_ticks[i] = (uint8_t)high_t;
        AUDIO_TICK_IE = 1;
    }
}

// === ??????? (?????????) ===
void All_Buzzers_Off(void) {
    AUDIO_TICK_IE = 0;
    for (uint8_t i = 0; i < MAX_HW_CHANNELS; i++) {
        note_gate_ms_counter[i] = 0;
        base_notes[i] = 0;
        playing_note[i] = 0;
        ch_full_period[i] = 0;
        ch_high_ticks[i] = 0;
        ch_counter[i] = 0;
    }
    LATD |= 0x1F;
    AUDIO_TICK_IE = 1;
}

// === 7 ??????? (? 20ms ???????????????) ===
// Buttons are active low: RB0 pitch, RB1 tempo, RB2 effect, RC0 pause/stop.
// A second tap within 300 ms chooses the alternate action. A single tap
// is committed when that window expires. A hold on RC0 for 2 seconds stops.
#if PLAYER_MODE_ENABLE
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
#endif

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

#endif /* PLAYBACK_ENGINE_H */
