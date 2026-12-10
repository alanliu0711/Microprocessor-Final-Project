#include "../common/board.h"
#include "lcd.h"
#include "../../songs/song.h"
static volatile uint16_t clock_ms, sample_index;
static volatile uint8_t samples[SAMPLE_COUNT], ready, capturing, subtick;
void __interrupt() isr(void) {
    if(PIR1bits.TMR2IF) {
        PIR1bits.TMR2IF=0;
        if(++subtick>=8u) { subtick=0; clock_ms++; }
        if(capturing && !ADCON0bits.GO) ADCON0bits.GO=1;
    }
    if(PIR1bits.ADIF) {
        PIR1bits.ADIF=0;
        if(capturing) {
            samples[sample_index++]=ADRESH;
            if(sample_index>=SAMPLE_COUNT) { capturing=0; ready=1; }
        }
    }
    if(PIR1bits.RCIF || RCSTAbits.OERR) uart_isr();
}
static uint16_t now_ms(void) {
    uint16_t n; INTCONbits.GIE=0; n=clock_ms; INTCONbits.GIE=1; return n;
}
static void capture(uint8_t enable) {
    INTCONbits.GIE=0;
    capturing=0; ADCON0bits.GO=0; PIR1bits.ADIF=0;
    sample_index=0; ready=0; capturing=enable;
    INTCONbits.GIE=1;
}
void main(void) {
    Game game; Parser parser={0}; Packet rx;
    uint8_t b, has_rx, has_pitch, press, raw, last_raw=1, debounced=1;
    uint16_t now, changed=0, hz, painted=0;
    GameState previous, shown_state=GAME_FAULT; Hint shown_hint=TOO_HIGH;
    board_init();
    TRISAbits.TRISA0=1; ADCON1=0x0E; /* AN0 analog, Vref=Vdd/Vss. */
    ADCON2=0x12; /* Left aligned, 4 TAD acquisition, Fosc/32 (TAD=1 us). */
    ADCON0=1;
    TRISBbits.TRISB0=1; /* External 10k pull-up, switch to GND. */
    lcd_init(); game_init(&game,song,SONG_LENGTH);
    PR2=249; TMR2=0; T2CON=0x05; /* 8 MHz /4 /250 = 8 kHz. */
    PIR1bits.TMR2IF=0; PIR1bits.ADIF=0;
    PIE1bits.TMR2IE=1; PIE1bits.ADIE=1;
    INTCONbits.PEIE=1; INTCONbits.GIE=1;
    for(;;) {
        now=now_ms(); has_rx=0; has_pitch=0; hz=0; press=0;
        raw=PORTBbits.RB0;
        if(raw!=last_raw) { last_raw=raw; changed=now; }
        if(raw!=debounced && (uint16_t)(now-changed)>=BUTTON_DEBOUNCE_MS) {
            debounced=raw; if(!raw) press=1;
        }
        /* Process each decoded response before reading another one. */
        while(uart_read(&b)) if(packet_feed(&parser,b,now,&rx)) { has_rx=1; break; }
        if(game.state==GAME_LISTEN && ready) {
            hz=pitch_hz10((const uint8_t *)samples); has_pitch=1;
        }
        previous=game.state;
        game_step(&game,now,press,has_rx?&rx:0,has_pitch,hz);
        if(game.send) uart_send(&game.tx);
        if(previous!=game.state) capture(game.state==GAME_LISTEN);
        else if(has_pitch) capture(1);
        /* RX interrupt queue preserves responses while LCD writes are in progress. */
        if((game.state!=GAME_LISTEN || has_pitch) &&
           (shown_state!=game.state || shown_hint!=game.hint || (uint16_t)(now-painted)>=200u)) {
            lcd_game(&game); painted=now; shown_state=game.state; shown_hint=game.hint;
        }
    }
}
