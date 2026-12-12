#include <xc.h>
#include <stdint.h>

#define _XTAL_FREQ 32000000UL
#define SAMPLE_RATE 16000UL
#define SAMPLE_COUNT 256u
#define COMPARE_COUNT 128u
#define MIN_AMPLITUDE 12u
#define HIGH_GAIN_EXIT_SPAN 200u
#define HIGH_GAIN_ENTER_SPAN 150u
#define DC_CENTER_MIN 128u
#define DC_CENTER_MAX 896u
#define MIN_PITCH_HZ 126u
#define MAX_PITCH_HZ 2400u
#define MIN_LAG (SAMPLE_RATE/MAX_PITCH_HZ)
#define MAX_LAG ((SAMPLE_RATE+MIN_PITCH_HZ-1u)/MIN_PITCH_HZ+1u)
#define YIN_SCALE 256u
#define YIN_THRESHOLD 51u // 0.20 in Q8

#ifndef PITCH_DEBUG_WAVEFORM
#define PITCH_DEBUG_WAVEFORM 0
#endif

#if SAMPLE_COUNT!=256u
#error Capture loop and DC average assume 256 samples
#endif

#if COMPARE_COUNT+MAX_LAG>SAMPLE_COUNT
#error Pitch analysis exceeds the sample buffer
#endif

#pragma config OSC=INTIO67
#pragma config PWRT=OFF
#pragma config BOREN=ON
#pragma config BORV=3
#pragma config WDT=OFF
#pragma config LVP=OFF
#pragma config XINST=OFF
#pragma config PBADEN=OFF

typedef struct{
    uint16_t low;
    uint16_t high;
    uint16_t dc;
    uint8_t saturated;
}CaptureStats;

static uint8_t samples[SAMPLE_COUNT];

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

static void uart_wave(uint8_t high_gain,uint16_t base){
    static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    // W2: followed by two printable characters per 10-bit ADC sample.
    uart_text("W2:");
    for(uint16_t i=0;i<SAMPLE_COUNT;i++){
        uint16_t sample=high_gain?(base+samples[i]):((uint16_t)samples[i]<<2);
        uart_put(alphabet[sample>>6]);
        uart_put(alphabet[sample&0x3Fu]);
    }
    uart_text("\r\n");
}
#endif

static uint16_t clamp_dc_center(uint16_t dc){
    if(dc<DC_CENTER_MIN){
        return DC_CENTER_MIN;
    }
    if(dc>DC_CENTER_MAX){
        return DC_CENTER_MAX;
    }
    return dc;
}

static void capture_audio(uint8_t high_gain,uint16_t base,CaptureStats *stats){
    uint16_t low=1023u;
    uint16_t high=0u;
    uint32_t sum=0UL;
    uint8_t saturated=0u;
    uint8_t *dst=samples;
    uint8_t count=0u;

    T2CON=0x01; // Timer2 off; prescaler 1:4, postscaler 1:1
    PR2=(uint8_t)(_XTAL_FREQ/(4UL*4UL*SAMPLE_RATE)-1UL); // 124 at 32 MHz
    TMR2=0;
    PIR1bits.TMR2IF=0;
    T2CONbits.TMR2ON=1;
    if(high_gain){
        do{
            while(!PIR1bits.TMR2IF){
            }
            PIR1bits.TMR2IF=0;
            ADCON0bits.GO=1;
            while(ADCON0bits.GO){
            }
            uint16_t raw=((uint16_t)ADRESH<<8)|ADRESL;
            if(raw<low){
                low=raw;
            }
            if(raw>high){
                high=raw;
            }
            sum+=raw;
            uint16_t diff=raw-base;
            if(diff>255u){
                saturated=1u;
                diff=raw<base?0u:255u;
            }
            *dst++=(uint8_t)diff;
        }while(++count);
    }else{
        do{
            while(!PIR1bits.TMR2IF){
            }
            PIR1bits.TMR2IF=0;
            ADCON0bits.GO=1;
            while(ADCON0bits.GO){
            }
            uint16_t raw=((uint16_t)ADRESH<<8)|ADRESL;
            if(raw<low){
                low=raw;
            }
            if(raw>high){
                high=raw;
            }
            sum+=raw;
            *dst++=(uint8_t)(raw>>2);
        }while(++count);
    }
    T2CONbits.TMR2ON=0;
    stats->low=low;
    stats->high=high;
    stats->dc=(uint16_t)(sum>>8);
    stats->saturated=saturated;
}

static uint16_t estimate_pitch(const uint8_t *audio){
    uint32_t cumulative=0;
    uint16_t left=YIN_SCALE;
    uint16_t center=YIN_SCALE;
    uint8_t bestLag=0;
    uint16_t bestLeft=YIN_SCALE;
    uint16_t bestCenter=YIN_SCALE;
    uint16_t bestRight=YIN_SCALE;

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
        if(lag>MIN_LAG){
            if(center<YIN_THRESHOLD){
                if(center<bestCenter){
                    bestLag=(uint8_t)(lag-1u);
                    bestLeft=left;
                    bestCenter=center;
                    bestRight=right;
                }
            }else if(bestLag){
                break;
            }
        }
        left=center;
        center=right;
    }
    if(bestLag&&bestCenter<=bestLeft&&bestCenter<=bestRight){
        // Interpolate the deepest valley within the first dip in 1/256 samples.
        int32_t curvature=(int32_t)bestLeft-2L*bestCenter+bestRight;
        int32_t offset=curvature>0L?((int32_t)bestLeft-bestRight)*((int32_t)YIN_SCALE/2)/curvature:0L;
        uint16_t period=(uint16_t)((int32_t)bestLag*YIN_SCALE+offset);
        uint16_t hz=(uint16_t)((SAMPLE_RATE*YIN_SCALE+period/2u)/period);
        if(hz>=MIN_PITCH_HZ&&hz<=MAX_PITCH_HZ){
            return hz;
        }
    }
    return 0;
}

void main(void){
    uint8_t high_gain=1u;
    uint16_t dc_center=512u;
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
        CaptureStats stats;
        uint8_t used_high_gain=high_gain;
        uint16_t capture_base=dc_center-128u;
        capture_audio(used_high_gain,capture_base,&stats);
        if(used_high_gain&&(stats.saturated||(stats.high-stats.low)>HIGH_GAIN_EXIT_SPAN)){
            high_gain=0u;
            used_high_gain=0u;
            if(stats.low>2u&&stats.high<1021u){
                dc_center=clamp_dc_center(stats.dc);
            }
            capture_audio(0u,0u,&stats);
        }
        uint8_t clipped=(stats.low<=2u||stats.high>=1021u);
        if(!clipped){
            dc_center=clamp_dc_center(stats.dc);
        }
        if(!used_high_gain&&!clipped&&(stats.high-stats.low)<HIGH_GAIN_ENTER_SPAN){
            high_gain=1u;
        }

        if(stats.high-stats.low<MIN_AMPLITUDE){
            uart_text("SILENT");
        }else if(clipped){
            uart_text("CLIP");
        }else{
            uint16_t hz=estimate_pitch(samples);
            if(hz){
                uart_number(hz);
                uart_text(" Hz");
            }else{
                uart_text("NO_PITCH");
            }
        }
        uart_text("  ADC=");
        uart_number(stats.low);
        uart_put('-');
        uart_number(stats.high);
        uart_text("\r\n");
#if PITCH_DEBUG_WAVEFORM
        if(!batchesUntilWave){
            uart_wave(used_high_gain,capture_base);
            batchesUntilWave=WAVE_INTERVAL;
        }
        batchesUntilWave--;
#endif
    }
}
