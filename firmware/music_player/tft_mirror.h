#ifndef TFT_MIRROR_H
#define TFT_MIRROR_H
/* Virtual screen over EUSART (TFT_UART_MIRROR=1).
   Every TFT draw call is also sent to the PC, where build/game_sim.html
   ("連接 PIC") paints the same 128x160 screen. The page sends its buttons back.
   RC6/TX (pin 25) -> USB-TTL RX, RC7/RX (pin 26) <- USB-TTL TX, common GND.

   PIC -> PC packets, each starts with 0xA5:
     'R' x y w h colorH colorL                  fill rectangle
     'C' x y char fgH fgL bgH bgL scale           one 6x8 character cell
     'S' scoreH scoreL                            TM1637 value
     'W' 16 bytes: target_hz heard_hz score targets frames max_analysis_ms
         max_late_ms (16-bit each), pitch status, feedback
   PC -> PIC bytes:
     0x80 | buttons   bit0 RB0, bit1 RB1, bit2 RB2, bit3 RC0 (1 = pressed)
     0x40 | mode      0 = microphone on RA0, 1 = PIC makes the target tone itself */
#include <xc.h>
#include <stdint.h>

#if TFT_UART_MIRROR
#define MIRROR_SYNC 0xA5U
static volatile uint8_t mirror_buttons; /* Pressed bits, same order as menu_raw. */
static uint8_t mirror_demo_tone;

static void mirror_init(void) {
    TRISCbits.TRISC6 = 1; TRISCbits.TRISC7 = 1;
    TXSTA = 0x24;                 /* Async, TX on, BRGH=1. */
    BAUDCONbits.BRG16 = 1;
    SPBRGH = 0;
    SPBRG = (uint8_t)(_XTAL_FREQ / 4UL / MIRROR_BAUD - 1UL);
    RCSTA = 0x90;                 /* Serial port on, continuous receive. */
    mirror_buttons = 0; mirror_demo_tone = 0;
}
static void mirror_byte(uint8_t b) {
    while (!PIR1bits.TXIF) { }
    TXREG = b;
}
/* Poll the PC's button / mode bytes. Called from the menu and game loops. */
static void mirror_poll(void) {
    if (RCSTAbits.OERR) { RCSTAbits.CREN = 0; RCSTAbits.CREN = 1; }
    while (PIR1bits.RCIF) {
        uint8_t b = RCREG;
        if (b & 0x80U) mirror_buttons = b & 0x0FU;
        else if ((b & 0xC0U) == 0x40U) mirror_demo_tone = b & 0x01U;
    }
}
static void mirror_rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t color) {
    mirror_byte(MIRROR_SYNC); mirror_byte('R');
    mirror_byte(x); mirror_byte(y); mirror_byte(w); mirror_byte(h);
    mirror_byte((uint8_t)(color >> 8)); mirror_byte((uint8_t)color);
}
static void mirror_char(uint8_t x, uint8_t y, char c, uint16_t fg, uint16_t bg, uint8_t scale) {
    mirror_byte(MIRROR_SYNC); mirror_byte('C');
    mirror_byte(x); mirror_byte(y); mirror_byte((uint8_t)c);
    mirror_byte((uint8_t)(fg >> 8)); mirror_byte((uint8_t)fg);
    mirror_byte((uint8_t)(bg >> 8)); mirror_byte((uint8_t)bg);
    mirror_byte(scale);
}
static void mirror_score(uint16_t value) {
    mirror_byte(MIRROR_SYNC); mirror_byte('S');
    mirror_byte((uint8_t)(value >> 8)); mirror_byte((uint8_t)value);
}
static void mirror_word(uint16_t v) { mirror_byte((uint8_t)(v >> 8)); mirror_byte((uint8_t)v); }
#else
#define mirror_init() ((void)0)
#define mirror_poll() ((void)0)
#define mirror_buttons 0U
#define mirror_demo_tone 0U
#endif
#endif
