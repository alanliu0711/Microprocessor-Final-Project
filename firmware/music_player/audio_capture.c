#include <xc.h>
#include "audio_capture.h"

#if PITCH_SAMPLE_COUNT != 256
#error Capture index wrap requires exactly 256 samples
#endif
#if (_XTAL_FREQ / 4UL) % PITCH_SAMPLE_RATE
#error Sampling rate must divide the instruction clock
#endif
uint8_t audio_samples[PITCH_SAMPLE_COUNT];
volatile uint8_t audio_ready;
static volatile uint8_t audio_index;

/* Only ADC uses the high-priority vector. No SPI, division or UI in this ISR. */
void __interrupt(high_priority) Audio_ISR(void) {
    if (PIE1bits.ADIE && PIR1bits.ADIF) {
        PIR1bits.ADIF=0;
        audio_samples[audio_index++]=ADRESH;
        if (!audio_index) {
            T3CONbits.TMR3ON=0;
            PIE1bits.ADIE=0;
            audio_ready=1;
        }
    }
}
void audio_stop(void) {
    PIE1bits.ADIE=0; T3CONbits.TMR3ON=0;
    CCP2CON=0; ADCON0bits.GO=0; PIR1bits.ADIF=0;
    audio_ready=0;
}
void audio_start(void) {
    audio_stop();
    CMCON=7;
    TRISAbits.TRISA0=1;
    ADCON1=0x0E;
    /* Left justified, 2 TAD acquisition, Fosc/32 => 1 us TAD at 32 MHz. */
    ADCON2=0x0A; ADCON0=0x01;
    /* T3CCP=01: CCP2 uses Timer3, CCP1 stays on Timer1. No pin output. */
    T3CON=0x88; TMR3H=0; TMR3L=0;
    CCPR2H=(uint8_t)((_XTAL_FREQ/4UL/PITCH_SAMPLE_RATE)>>8);
    CCPR2L=(uint8_t)(_XTAL_FREQ/4UL/PITCH_SAMPLE_RATE);
    PIE2bits.CCP2IE=0; PIE2bits.TMR3IE=0; PIR2bits.CCP2IF=0;
    CCP2CON=0x0B; /* Compare special event: reset Timer3 and start ADC. */
    audio_index=0; IPR1bits.ADIP=1; PIR1bits.ADIF=0;
    PIE1bits.ADIE=1; T3CONbits.TMR3ON=1;
}
