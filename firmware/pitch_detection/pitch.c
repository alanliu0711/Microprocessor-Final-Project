#include <xc.h>
#include <stdint.h>

#define _XTAL_FREQ 32000000UL
#define SAMPLE_RATE 16000UL
#define SAMPLE_COUNT 256u
#define COMPARE_COUNT 128u
#define MIN_AMPLITUDE 30u
#define MIN_PITCH_HZ 126u
#define MAX_PITCH_HZ 2400u
#define MIN_LAG (SAMPLE_RATE/MAX_PITCH_HZ)
#define MAX_LAG ((SAMPLE_RATE+MIN_PITCH_HZ-1u)/MIN_PITCH_HZ+1u)
#define YIN_SCALE 256u
#define YIN_THRESHOLD 38u // 0.15 in Q8

#ifndef PITCH_DEBUG_WAVEFORM
#define PITCH_DEBUG_WAVEFORM 0
#endif

#if COMPARE_COUNT+MAX_LAG>SAMPLE_COUNT
#error Pitch analysis exceeds the sample buffer
#endif

#pragma config OSC=INTIO67
#pragma config FCMEN=OFF
#pragma config IESO=OFF
// Without this line MCLRE defaults to ON: pin 1 floats once PICkit is unplugged
// and the chip keeps resetting, so it only worked while MPLAB was running it.
#pragma config MCLRE=OFF
#pragma config PWRT=ON // Wait for the supply to settle on a cold power-up.
#pragma config BOREN=ON
#pragma config BORV=3
#pragma config WDT=OFF
#pragma config LVP=OFF
#pragma config XINST=OFF
#pragma config PBADEN=OFF

static uint16_t samples[SAMPLE_COUNT];

static void adc_init(void){
    CMCON=0x07;
    TRISAbits.TRISA0=1;
    ADCON1=0x0E; // AN0 analog; VDD and VSS as references
    ADCON2=0x8E; // Right justified, 2 TAD acquisition, Fosc/64 (2 us per TAD)
    ADCON0=0x01; // Channel AN0, ADC on
}

static void uart_init(void){
    TRISCbits.TRISC6=1; // EUSART controls RC6/TX
    TXSTA=0x24; // Asynchronous TX, BRGH=1
    BAUDCONbits.BRG16=1;
    SPBRGH=0;
    SPBRG=138; // 32 MHz/(4*(138+1)) = 57554 baud, nominal 57600
    RCSTA=0x80; // Serial port on; TX only in this prototype
}

static void uart_put(char data){
    while(!PIR1bits.TXIF){
    }
    TXREG=(uint8_t)data;
}

static void uart_text(const char *text){
    while(*text){
        uart_put(*text++);
    }
}

static void uart_number(uint16_t number){
    char digits[5];
    uint8_t count=0;
    do{
        digits[count++]=(char)('0'+number%10u);
        number/=10u;
    }while(number);
    while(count){
        uart_put(digits[--count]);
    }
}

#if PITCH_DEBUG_WAVEFORM
#define WAVE_INTERVAL 4u

static void uart_wave(void){
    static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    // W2: followed by two printable characters per 10-bit ADC sample.
    uart_text("W2:");
    for(uint16_t i=0;i<SAMPLE_COUNT;i++){
        uint16_t sample=samples[i];
        uart_put(alphabet[sample>>6]);
        uart_put(alphabet[sample&0x3Fu]);
    }
    uart_text("\r\n");
}
#endif

static void capture_audio(void){
    T2CON=0x01; // Timer2 off; prescaler 1:4, postscaler 1:1
    PR2=(uint8_t)(_XTAL_FREQ/(4UL*4UL*SAMPLE_RATE)-1UL); // 124 at 32 MHz
    TMR2=0;
    PIR1bits.TMR2IF=0;
    T2CONbits.TMR2ON=1;
    for(uint16_t i=0;i<SAMPLE_COUNT;i++){
        while(!PIR1bits.TMR2IF){
        }
        PIR1bits.TMR2IF=0;
        ADCON0bits.GO=1;
        while(ADCON0bits.GO){
        }
        samples[i]=((uint16_t)ADRESH<<8)|ADRESL;
    }
    T2CONbits.TMR2ON=0;
}

static uint16_t estimate_pitch(const uint8_t *audio){
    uint32_t cumulative=0;
    uint16_t left=YIN_SCALE;
    uint16_t center=YIN_SCALE;

    for(uint8_t lag=1;lag<=MAX_LAG;lag++){
        uint32_t sum=0;
        const uint8_t *first=audio;
        const uint8_t *second=audio+lag;
        for(uint8_t i=0;i<COMPARE_COUNT;i++){
            uint8_t a=*first++;
            uint8_t b=*second++;
            uint8_t delta=(uint8_t)(a>b?a-b:b-a);
            sum+=(uint16_t)delta*delta;
        }
        cumulative+=sum;
        // YIN divides by the mean difference for lags 1 through lag.
        // The 8-bit input keeps sum * 256 within uint32_t.
        uint32_t mean=cumulative/lag;
        uint16_t right=mean?(uint16_t)((sum*YIN_SCALE+mean/2u)/mean):YIN_SCALE;
        if(lag>MIN_LAG&&center<YIN_THRESHOLD&&center<left&&center<=right){
            // Interpolate the first sufficiently deep valley in 1/256 samples.
            int32_t curvature=(int32_t)left-2L*center+right;
            int32_t offset=((int32_t)left-right)*((int32_t)YIN_SCALE/2)/curvature;
            uint16_t period=(uint16_t)((int32_t)(lag-1u)*YIN_SCALE+offset);
            uint16_t hz=(uint16_t)((SAMPLE_RATE*YIN_SCALE+period/2u)/period);
            if(hz>=MIN_PITCH_HZ&&hz<=MAX_PITCH_HZ){
                return hz;
            }
        }
        left=center;
        center=right;
    }
    return 0;
}

void main(void){
    static uint8_t quantized[SAMPLE_COUNT];
    OSCTUNEbits.PLLEN=0;
    OSCCON=0x70; // Select 8 MHz internal oscillator on primary clock for 4x PLL.
    while(!OSCCONbits.IOFS){
    }
    OSCTUNEbits.PLLEN=1; // Internal oscillator x4 = 32 MHz.
    __delay_ms(5); // Allow the PLL to settle before starting peripherals.
    adc_init();
    uart_init();
    uart_text("Pitch test: AN0, 16 kHz (YIN), 126-2400 Hz, 32 MHz PLL\r\n");
#if PITCH_DEBUG_WAVEFORM
    uint8_t batchesUntilWave=0;
#endif
    while(1){
        uint16_t low=1023;
        uint16_t high=0;
        capture_audio();
        for(uint16_t i=0;i<SAMPLE_COUNT;i++){
            if(samples[i]<low){
                low=samples[i];
            }
            if(samples[i]>high){
                high=samples[i];
            }
        }

        if(high-low<MIN_AMPLITUDE){
            uart_text("SILENT");
        }else if(low<=2u||high>=1021u){
            uart_text("CLIP");
        }else{
            for(uint16_t i=0;i<SAMPLE_COUNT;i++){
                quantized[i]=(uint8_t)(samples[i]>>2);
            }
            uint16_t hz=estimate_pitch(quantized);
            if(hz){
                uart_number(hz);
                uart_text(" Hz");
            }else{
                uart_text("NO_PITCH");
            }
        }
        uart_text("  ADC=");
        uart_number(low);
        uart_put('-');
        uart_number(high);
        uart_text("\r\n");
#if PITCH_DEBUG_WAVEFORM
        if(!batchesUntilWave){
            uart_wave();
            batchesUntilWave=WAVE_INTERVAL;
        }
        batchesUntilWave--;
#endif
    }
}
