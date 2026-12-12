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
static volatile uint8_t requested_ticks;
static volatile uint8_t second_ready;
static uint16_t second_ticks;

/* Fixed C5 pitch; change pulse width only. */
#define TEST_PERIOD_Q8 9785U
#define MIN_TICKS 1U
#define MAX_TICKS ((TEST_PERIOD_Q8 >> 8) / 2U)

void __interrupt(low_priority) ISR(void)
{
    if (PIE1bits.TMR2IE && PIR1bits.TMR2IF) {
        PIR1bits.TMR2IF = 0;
        if (++second_ticks >= 20000U) {
            second_ticks = 0;
            second_ready = 1;
        }
        if (!full_period) {
            BUZZER = 1;
            return;
        }
        if (++counter >= full_period) {
            uint8_t accum = (uint8_t)(fraction_carry + period_fraction);
            full_period = period_floor + (accum < fraction_carry);
            fraction_carry = accum;
            counter = 0;
            /* Apply new width only at a period boundary. */
            high_ticks = requested_ticks;
            BUZZER = 0;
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

void main(void)
{
    uint8_t width = MIN_TICKS;
    uint8_t rising = 1;
    System_Init();
    period_floor = (uint8_t)(TEST_PERIOD_Q8 >> 8);
    period_fraction = (uint8_t)TEST_PERIOD_Q8;
    full_period = period_floor;
    high_ticks = requested_ticks = width;
    PIR1bits.TMR2IF = 0;
    PIE1bits.TMR2IE = 1;
    while (1) {
        if (!second_ready) continue;
        second_ready = 0;
        if (rising) {
            ++width;
            if (width >= MAX_TICKS) rising = 0;
        } else {
            --width;
            if (width <= MIN_TICKS) rising = 1;
        }
        requested_ticks = width;
    }
}
