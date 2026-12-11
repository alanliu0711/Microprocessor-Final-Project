#include <xc.h>
#include <stdint.h>

// PIC18F4520 destructive microSD sector-0 write/read test.
#pragma config OSC = INTIO67
#pragma config FCMEN = OFF
#pragma config IESO = OFF
#pragma config PWRT = ON
#pragma config BOREN = SBORDIS
#pragma config WDT = OFF
#pragma config MCLRE = ON
#pragma config LPT1OSC = OFF
#pragma config PBADEN = OFF
#pragma config LVP = OFF
#pragma config XINST = OFF

#define _XTAL_FREQ 8000000UL
#define SD_CS LATCbits.LATC2
#define STATUS_BUZZER LATDbits.LATD0

// Inspect these in MPLAB X Debug Watch if available.
volatile uint8_t sd_status = 0;
volatile uint8_t sd_high_capacity = 0;
volatile uint8_t sd_sector0[512];

static uint8_t spi_transfer(uint8_t value) {
    PIR1bits.SSPIF = 0;
    SSPBUF = value;
    while (!PIR1bits.SSPIF) { }
    PIR1bits.SSPIF = 0;
    return SSPBUF;
}

static void sd_deselect(void) {
    SD_CS = 1;
    spi_transfer(0xFF);
}

static uint8_t sd_command(uint8_t command, uint32_t argument, uint8_t crc) {
    uint8_t response = 0xFF;
    spi_transfer(0xFF);
    spi_transfer((uint8_t)(0x40U | command));
    spi_transfer((uint8_t)(argument >> 24));
    spi_transfer((uint8_t)(argument >> 16));
    spi_transfer((uint8_t)(argument >> 8));
    spi_transfer((uint8_t)argument);
    spi_transfer(crc);
    for (uint8_t i = 0; i < 10; i++) {
        response = spi_transfer(0xFF);
        if ((response & 0x80U) == 0) break;
    }
    return response;
}

static uint8_t sd_initialize(void) {
    uint8_t response;
    uint8_t version2 = 0;

    SD_CS = 1;
    __delay_ms(100);
    for (uint8_t i = 0; i < 10; i++) spi_transfer(0xFF); // 80 clocks with CS high.
    SD_CS = 0;

    // Some cards need several CMD0 attempts after power-up.
    for (uint8_t retry = 0; retry < 10; retry++) {
        response = sd_command(0, 0, 0x95);
        if (response == 0x01) break;
        __delay_ms(10);
    }
    if (response != 0x01) { sd_deselect(); return 1; }

    response = sd_command(8, 0x000001AAUL, 0x87); // CMD8: voltage check.
    if (response == 0x01) {
        uint8_t r7[4];
        for (uint8_t i = 0; i < 4; i++) r7[i] = spi_transfer(0xFF);
        if (r7[2] != 0x01 || r7[3] != 0xAA) { sd_deselect(); return 2; }
        version2 = 1;
    } else if (response != 0x05) {
        sd_deselect(); return 2;
    }

    uint16_t attempts;
    for (attempts = 0; attempts < 1000; attempts++) {
        response = sd_command(55, 0, 0x01);
        if (response > 0x01) { sd_deselect(); return 3; }
        response = sd_command(41, version2 ? 0x40000000UL : 0, 0x01);
        if (response == 0) break;
        if (response != 0x01) { sd_deselect(); return 3; }
        __delay_ms(1);
    }
    if (attempts == 1000) { sd_deselect(); return 3; }

    response = sd_command(58, 0, 0x01); // CMD58: capacity flag.
    if (response != 0) { sd_deselect(); return 4; }
    uint8_t ocr0 = spi_transfer(0xFF);
    for (uint8_t i = 0; i < 3; i++) spi_transfer(0xFF);
    sd_high_capacity = (ocr0 & 0x40U) ? 1U : 0U;

    if (!sd_high_capacity && sd_command(16, 512, 0x01) != 0) {
        sd_deselect(); return 5;
    }
    sd_deselect();
    return 0;
}

static uint8_t sd_read_sector_zero(void) {
    SD_CS = 0;
    if (sd_command(17, 0, 0x01) != 0) { sd_deselect(); return 6; }
    uint8_t token = 0xFF;
    for (uint16_t i = 0; i < 10000; i++) {
        token = spi_transfer(0xFF);
        if (token != 0xFF) break;
    }
    if (token != 0xFE) { sd_deselect(); return 7; }
    for (uint16_t i = 0; i < 512; i++) sd_sector0[i] = spi_transfer(0xFF);
    spi_transfer(0xFF); // CRC byte 1 (not checked in this first test).
    spi_transfer(0xFF); // CRC byte 2.
    sd_deselect();
    return 0;
}

static uint8_t test_pattern(uint16_t index) {
    return (uint8_t)((index * 37U + 0x5AU) & 0xFFU);
}

static uint8_t sd_write_sector_zero(void) {
    SD_CS = 0;
    if (sd_command(24, 0, 0x01) != 0) { sd_deselect(); return 8; }
    spi_transfer(0xFF);
    spi_transfer(0xFE);
    for (uint16_t i = 0; i < 512; i++) spi_transfer(test_pattern(i));
    spi_transfer(0xFF); // Dummy CRC, SPI CRC is disabled.
    spi_transfer(0xFF);
    uint8_t response = spi_transfer(0xFF);
    if ((response & 0x1FU) != 0x05U) { sd_deselect(); return 9; }
    uint16_t tries;
    for (tries = 0; tries < 30000; tries++) {
        if (spi_transfer(0xFF) == 0xFF) break;
    }
    if (tries == 30000) { sd_deselect(); return 10; }
    sd_deselect();
    return 0;
}

static void beep(uint16_t milliseconds) {
    // The existing three-pin passive buzzer on RD0 is idle high.
    while (milliseconds--) {
        STATUS_BUZZER = 0;
        __delay_us(500);
        STATUS_BUZZER = 1;
        __delay_us(500);
    }
}

void main(void) {
    OSCCONbits.IRCF = 0b111; // 8 MHz internal oscillator.
    OSCTUNEbits.PLLEN = 0;   // SPI Fosc/64 = 125 kHz during initialization.
    ADCON1 = 0x0F;
    CMCON = 0x07;

    LATCbits.LATC2 = 1;
    TRISCbits.TRISC2 = 0; // CS: RC2, DIP-40 pin 17.
    TRISCbits.TRISC3 = 0; // SCK: RC3, pin 18.
    TRISCbits.TRISC4 = 1; // MISO: RC4, pin 23.
    TRISCbits.TRISC5 = 0; // MOSI: RC5, pin 24.
    STATUS_BUZZER = 1;
    TRISDbits.TRISD0 = 0;

    SSPSTAT = 0x40; // SPI mode 0: CKE=1, CKP=0.
    SSPCON1 = 0x22; // MSSP enabled, master Fosc/64.

    sd_status = sd_initialize();
    if (sd_status == 0) sd_status = sd_read_sector_zero();
    if (sd_status == 0) sd_status = sd_write_sector_zero();
    if (sd_status == 0) sd_status = sd_read_sector_zero();
    if (sd_status == 0) {
        for (uint16_t i = 0; i < 512; i++) {
            if (sd_sector0[i] != test_pattern(i)) { sd_status = 11; break; }
        }
    }

    for (;;) {
        if (sd_status == 0) {
            beep(500); // One long tone: sector 0 written and verified.
        } else {
            for (uint8_t i = 0; i < sd_status; i++) {
                beep(90); // Error: 1-7 short tones indicate failing stage.
                __delay_ms(180);
            }
        }
        __delay_ms(2000);
    }
}
