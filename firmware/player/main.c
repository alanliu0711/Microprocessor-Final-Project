#include "../common/board.h"
static volatile uint16_t clock_ms, half_ticks;
static uint8_t active, cached;
static uint16_t started;
static Packet playing, last_done;
void __interrupt() isr(void) {
    uint16_t next;
    if(PIE1bits.CCP1IE && PIR1bits.CCP1IF) {
        PIR1bits.CCP1IF=0;
        next=(uint16_t)(((uint16_t)CCPR1H<<8)|CCPR1L);
        next+=half_ticks; CCPR1H=(uint8_t)(next>>8); CCPR1L=(uint8_t)next;
    }
    if(PIR1bits.TMR2IF) { PIR1bits.TMR2IF=0; clock_ms++; }
    if(PIR1bits.RCIF || RCSTAbits.OERR) uart_isr();
}
static uint16_t now_ms(void) {
    uint16_t n; INTCONbits.GIE=0; n=clock_ms; INTCONbits.GIE=1; return n;
}
static void silence(void) {
    PIE1bits.CCP1IE=0; CCP1CON=0; T1CON=0; LATCbits.LATC2=0; active=0;
}
static void done(const Packet *p) {
    last_done=*p; last_done.type=MSG_DONE; cached=1; uart_send(&last_done);
}
static uint8_t same(const Packet *a, const Packet *b) {
    return a->seq==b->seq && a->note==b->note && a->ms==b->ms;
}
void main(void) {
    Parser parser={0}; Packet p, error; uint8_t byte; uint16_t n;
    board_init(); TRISCbits.TRISC2=0; silence();
    /* 8 MHz instruction clock /16 /250 /2 = 1 kHz. */
    PR2=249; TMR2=0; T2CON=0x0E; PIR1bits.TMR2IF=0; PIE1bits.TMR2IE=1;
    INTCONbits.PEIE=1; INTCONbits.GIE=1;
    for(;;) {
        n=now_ms();
        if(active && (uint16_t)(n-started)>=playing.ms) {
            silence(); done(&playing);
        }
        while(uart_read(&byte)) {
            if(!packet_feed(&parser,byte,n,&p)) continue;
            if(p.type==CMD_STOP) { silence(); done(&p); continue; }
            if(p.type!=CMD_PLAY) continue;
            if(active && same(&p,&playing)) continue;
            if(!active && cached && same(&p,&last_done)) { uart_send(&last_done); continue; }
            if(active || (p.note && !note_hz10(p.note)) ||
               p.ms<PLAY_MIN_DURATION_MS || p.ms>PLAY_MAX_DURATION_MS) {
                error=p; error.type=MSG_ERROR; uart_send(&error); continue;
            }
            playing=p; started=now_ms(); active=1;
            if(p.note) {
                INTCONbits.GIE=0;
                half_ticks=(uint16_t)((5000000UL+note_hz10(p.note)/2u)/note_hz10(p.note));
                T1CON=0; T3CON=0; TMR1H=0; TMR1L=0;
                CCPR1H=(uint8_t)(half_ticks>>8); CCPR1L=(uint8_t)half_ticks;
                CCP1CON=0x02; /* Hardware toggles RC2 on each compare match. */
                PIR1bits.CCP1IF=0; PIE1bits.CCP1IE=1;
                T1CON=0xB1; /* RD16, Fosc/4, 1:8 => 1 MHz. */
                INTCONbits.GIE=1;
            }
        }
    }
}
