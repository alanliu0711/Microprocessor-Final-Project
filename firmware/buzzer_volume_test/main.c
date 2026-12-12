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

/* Change only this parameter, then rebuild and program. */
#define VOLUME_MODE 0
#define TEST_PERIOD_Q8 9785U /* C5, approximately 523.25 Hz */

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

void main(void)
{
    System_Init();
#if VOLUME_MODE == 0
    Buzzer_Set(TEST_PERIOD_Q8, 1, 0);
#elif VOLUME_MODE == 1
    Buzzer_Set(TEST_PERIOD_Q8, 2, 0);
#elif VOLUME_MODE == 2
    Buzzer_Set(TEST_PERIOD_Q8, 3, 0);
#elif VOLUME_MODE == 3
    Buzzer_Set(TEST_PERIOD_Q8, 8, 0);
#elif VOLUME_MODE == 4
    Buzzer_Set(TEST_PERIOD_Q8, 1, 1);
#elif VOLUME_MODE == 5
    Buzzer_Set(TEST_PERIOD_Q8, 1, 3);
#else
#error Invalid VOLUME_MODE
#endif
    while (1) { }
}
