#include "../common/board.h"
#include "lcd.h"
/* RD0=RS, RD1=E, RD4..RD7=D4..D7; RW is tied to ground. */
static void nibble(uint8_t n) {
    LATD=(uint8_t)((LATD & 0x0Fu)|((uint16_t)n<<4));
    LATDbits.LATD1=1; __delay_us(2); LATDbits.LATD1=0; __delay_us(2);
}
static void byte(uint8_t b, uint8_t rs) {
    LATDbits.LATD0=rs; nibble(b>>4); nibble(b&15u); __delay_us(45);
}
static void text(const char *p) { while(*p) byte((uint8_t)*p++,1); }
static void number(uint16_t n) {
    char s[6]; uint8_t i=0;
    do { s[i++]=(char)('0'+n%10u); n/=10u; } while(n);
    while(i) byte((uint8_t)s[--i],1);
}
void lcd_init(void) {
    TRISD=0; LATD=0; __delay_ms(40);
    nibble(3); __delay_ms(5); nibble(3); __delay_us(150); nibble(3); nibble(2);
    byte(0x28,0); byte(0x0C,0); byte(0x06,0); byte(0x01,0); __delay_ms(2);
}
void lcd_game(const Game *g) {
    static const char *names[]={"C ","C#","D ","D#","E ","F ","F#","G ","G#","A ","A#","B "};
    uint8_t note;
    byte(0x80,0); text("                "); byte(0xC0,0); text("                ");
    byte(0x80,0);
    switch(g->state) {
    case GAME_IDLE: text("Recorder game"); break;
    case GAME_SYNC: text("Connecting..."); break;
    case GAME_DEMO: text("Listen "); break;
    case GAME_QUIET: text("Get ready "); break;
    case GAME_LISTEN: text("Blow "); break;
    case GAME_FEEDBACK: text(g->won?"Correct! +10":"Time out"); break;
    case GAME_FINISHED: text("Finished!"); break;
    case GAME_FAULT: text("UART error"); break;
    }
    if(g->state==GAME_DEMO || g->state==GAME_QUIET || g->state==GAME_LISTEN) {
        note=g->song[g->index].note;
        if(note) { text(names[note%12u]); number(note/12u-1u); }
        else text("REST");
    }
    byte(0xC0,0);
    if(g->state==GAME_LISTEN) {
        switch(g->hint) {
        case NO_TONE: text("Play a clear tone"); break;
        case TOO_LOW: text("Too low"); break;
        case IN_TUNE: text("In tune - hold"); break;
        case TOO_HIGH: text("Too high"); break;
        }
    } else if(g->state==GAME_IDLE || g->state==GAME_FAULT) text("Press to start");
    else if(g->state==GAME_FINISHED) { text("S:"); number(g->score); text(" BTN:Again"); }
    else { text("Score "); number(g->score); }
}
