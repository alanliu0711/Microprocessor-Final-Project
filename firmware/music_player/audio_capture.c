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
uint16_t audio_low;
uint16_t audio_high;
static uint8_t audio_index;
uint8_t audio_rate_shift;
/* bit0: 1=high-gain 1x mode, 0=full-range 1/4x mode; bit1: software saturation flag. */
static uint8_t audio_flags=1U;
static uint16_t audio_base=384U;

/* Only ADC uses the high-priority vector. No SPI, division or UI in this ISR. */
void __interrupt(high_priority) Audio_ISR(void){
    if(PIE1bits.ADIE&&PIR1bits.ADIF){
        PIR1bits.ADIF=0;
        uint16_t raw=((uint16_t)ADRESH<<8)|ADRESL;
        if(raw<audio_low){ audio_low=raw; }
        if(raw>audio_high){ audio_high=raw; }
        uint8_t sample;
        if(audio_flags&1U){
            uint16_t diff=raw-audio_base;
            uint8_t hi=(uint8_t)(diff>>8);
            if(hi){
                audio_flags|=2U;
                sample=(hi&0x80U)?0U:255U;
            }else{
                sample=(uint8_t)diff;
            }
        }else{
            sample=(uint8_t)(raw>>2);
        }
        audio_samples[audio_index++]=sample;
        if(!audio_index){
            T3CONbits.TMR3ON=0;
            PIE1bits.ADIE=0;
            audio_ready=1U;
        }
    }
}

void audio_stop(void){
    PIE1bits.ADIE=0; T3CONbits.TMR3ON=0;
    CCP2CON=0; ADCON0bits.GO=0; PIR1bits.ADIF=0;
    audio_ready=0;
}

uint8_t audio_finish(void){
    uint16_t span=(uint16_t)(audio_high-audio_low);
    uint8_t clipped=(audio_low<=PITCH_CLIP_LOW||audio_high>=PITCH_CLIP_HIGH);
    if(!clipped){
        uint16_t mid=(uint16_t)((audio_low+audio_high)>>1);
        audio_base=(mid<PITCH_DC_MIN)?0U:(mid>PITCH_DC_MAX?(uint16_t)(PITCH_DC_MAX-128U):(uint16_t)(mid-128U));
    }
    if(audio_flags&1U){
        if((audio_flags&2U)||span>PITCH_HIGH_GAIN_EXIT){
            uint8_t saturated=audio_flags&2U;
            audio_flags=0U;
            /* A clean window stays usable when switching gain for the next capture. */
            return saturated;
        }
    }else if(!clipped&&span<PITCH_HIGH_GAIN_ENTER){
        audio_flags=1U;
    }
    return 0U;
}

void audio_start(void){
    audio_stop();
    CMCON=7;
    TRISAbits.TRISA0=1;
    ADCON1=0x0E;
    /* Right justified 10-bit, 2 TAD acquisition, Fosc/32 => 1 us TAD at 32 MHz. */
    ADCON2=0x8A; ADCON0=0x01;
    /* T3CCP=01: CCP2 uses Timer3, CCP1 stays on Timer1. No pin output. */
    T3CON=0x88; TMR3H=0; TMR3L=0;
    uint16_t period=(uint16_t)(_XTAL_FREQ/4UL/PITCH_SAMPLE_RATE) << audio_rate_shift;
    CCPR2H=(uint8_t)(period>>8);
    CCPR2L=(uint8_t)period;
    PIE2bits.CCP2IE=0; PIE2bits.TMR3IE=0; PIR2bits.CCP2IF=0;
    CCP2CON=0x0B; /* Compare special event: reset Timer3 and start ADC. */
    audio_low=1023U;
    audio_high=0U;
    audio_flags&=1U;
    audio_index=0; IPR1bits.ADIP=1; PIR1bits.ADIF=0;
    PIE1bits.ADIE=1; T3CONbits.TMR3ON=1;
}
