#include <xc.h>
#include <stdint.h>

#define _XTAL_FREQ 32000000UL

#pragma config OSC = INTIO67
#pragma config FCMEN = OFF
#pragma config IESO = OFF
#pragma config PWRT = ON
#pragma config BOREN = SBORDIS
#pragma config WDT = OFF
#pragma config MCLRE = ON
#pragma config PBADEN = OFF
#pragma config LVP = OFF
#pragma config XINST = OFF

#define BUZZER LATDbits.LATD0

static volatile uint8_t period_floor, period_fraction, fraction_carry;
static volatile uint8_t full_period, high_ticks, counter;
static volatile uint8_t skip_mode, cycle_counter;

/* Q8 periods at 20 kHz from the original player: C4, C5, C6, C7. */
static const uint16_t test_notes[] = {19570, 9785, 4892, 2446};

void __interrupt(low_priority) ISR(void)
{
    if (PIE1bits.TMR2IE && PIR1bits.TMR2IF) {
        PIR1bits.TMR2IF = 0;
        if (!full_period) {
            BUZZER = 1;
            return;
        }
        if (++counter >= full_period) {
            uint8_t accum = (uint8_t)(fraction_carry + period_fraction);
            full_period = period_floor + (accum < fraction_carry);
            fraction_carry = accum;
            counter = 0;
            cycle_counter++;
            BUZZER = ((cycle_counter & skip_mode) == 0) ? 0 : 1;
        } else if (counter >= high_ticks) {
            BUZZER = 1;
        }
    }
}

static void System_Init(void)
{
    INTCONbits.GIE = 0;
    OSCCONbits.IRCF = 0b111;
    OSCTUNEbits.PLLEN = 1;
    ADCON1 = 0x0F;
    BUZZER = 1;
    TRISDbits.TRISD0 = 0;
    T2CON = 0;
    PR2 = 99;
    TMR2 = 0;
    RCONbits.IPEN = 1;
    IPR1bits.TMR2IP = 0;
    PIR1bits.TMR2IF = 0;
    PIE1bits.TMR2IE = 0;
    T2CON = 0x05;
    INTCONbits.GIEL = 1;
    INTCONbits.GIEH = 1;
}

static void Buzzer_Off(void)
{
    PIE1bits.TMR2IE = 0;
    full_period = 0;
    counter = 0;
    BUZZER = 1;
}

static void Buzzer_Set(uint16_t period_q8, uint8_t duty_shift, uint8_t skip)
{
    PIE1bits.TMR2IE = 0;
    BUZZER = 1;
    period_floor = (uint8_t)(period_q8 >> 8);
    period_fraction = (uint8_t)period_q8;
    fraction_carry = 0;
    full_period = period_floor;
    counter = 0;
    cycle_counter = 0;
    high_ticks = (uint8_t)(period_floor >> duty_shift);
    if (!high_ticks) high_ticks = 1;
    skip_mode = skip;
    PIR1bits.TMR2IF = 0;
    PIE1bits.TMR2IE = 1;
}

static void Test(uint16_t note, uint8_t duty_shift, uint8_t skip)
{
    Buzzer_Set(note, duty_shift, skip);
    __delay_ms(1000);
    __delay_ms(1000);
    Buzzer_Off();
    __delay_ms(500);
}

void main(void)
{
    System_Init();
    __delay_ms(1000);
    while (1) {
        for (uint8_t i = 0; i < 4; i++) {
            uint16_t note = test_notes[i];
            Test(note, 1, 0); /* Original 50% duty */
            Test(note, 2, 0); /* 25% duty */
            Test(note, 3, 0); /* 12.5% duty */
            Test(note, 8, 0); /* One 50 us tick */
            Test(note, 1, 1); /* Play one of two cycles */
            Test(note, 1, 3); /* Play one of four cycles */
            Test(note, 1, 0); /* Reference */
            __delay_ms(1000);
            __delay_ms(1000);
        }
        __delay_ms(1000);
        __delay_ms(1000);
        __delay_ms(1000);
    }
}
