#include <xc.h>
#include "config.h"
#include "score_display.h"
uint8_t score_display_ack;
#if SCORE_DISPLAY_ENABLED
static const uint8_t digits[10] = {0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F};
#define WAIT() __delay_us(3)
static void start(void) {
    SCORE_DIO_TRIS=1; SCORE_CLK_LAT=1; WAIT();
    SCORE_DIO_TRIS=0; WAIT(); SCORE_CLK_LAT=0;
}
static void stop(void) {
    SCORE_CLK_LAT=0; SCORE_DIO_TRIS=0; WAIT();
    SCORE_CLK_LAT=1; WAIT(); SCORE_DIO_TRIS=1; WAIT();
}
static void byte_out(uint8_t b) {
    uint8_t i;
    for (i=0;i<8;i++) {
        SCORE_CLK_LAT=0; SCORE_DIO_TRIS=(b&1U)!=0; WAIT();
        SCORE_CLK_LAT=1; WAIT(); b>>=1;
    }
    SCORE_CLK_LAT=0; SCORE_DIO_TRIS=1; WAIT();
    SCORE_CLK_LAT=1; WAIT();
    if (SCORE_DIO_PORT) score_display_ack=0;
    SCORE_CLK_LAT=0; WAIT();
}
#endif
void score_display_init(void) {
#if SCORE_DISPLAY_ENABLED
    SCORE_DIO_LAT=0; SCORE_DIO_TRIS=1;
    SCORE_CLK_LAT=1; SCORE_CLK_TRIS=0;
#endif
    score_display_write(0);
}
void score_display_write(uint16_t value) {
#if SCORE_DISPLAY_ENABLED
    uint8_t data[4], i;
    if(value>9999U) value=9999U;
    for(i=4;i>0;i--) {data[i-1]=digits[value%10U];value/=10U;}
    score_display_ack=1;
    start(); byte_out(0x40); stop();
    start(); byte_out(0xC0);
    for(i=0;i<4;i++) byte_out(data[i]);
    stop(); start(); byte_out(0x88U | SCORE_DISPLAY_BRIGHTNESS); stop();
#else
    (void)value; score_display_ack=0;
#endif
}
