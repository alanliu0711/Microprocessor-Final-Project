#include "board.h"
#pragma config OSC=INTIO67, FCMEN=OFF, IESO=OFF
#pragma config PWRT=ON, BOREN=ON, BORV=3, WDT=OFF
#pragma config PBADEN=OFF, MCLRE=ON, LVP=OFF, XINST=OFF, STVREN=ON
#pragma config CCP2MX=PORTC
static volatile uint8_t rx_queue[UART_RX_BUFFER_SIZE], rx_head, rx_tail, rx_fault;
void board_init(void) {
    INTCON=0; PIE1=0; PIE2=0; RCONbits.IPEN=0;
    OSCCON=0x72; /* Internal 8 MHz. */
    while(!OSCCONbits.IOFS) { }
    OSCTUNEbits.PLLEN=1; __delay_ms(5); /* 8 MHz x4. */
    ADCON0=0; ADCON1=0x0F; CMCON=7;
    CCP1CON=0; CCP2CON=0; LATC=0; LATD=0;
    TRISCbits.TRISC6=0; TRISCbits.TRISC7=1;
    BAUDCONbits.BRG16=1; TXSTAbits.BRGH=1;
    SPBRGH=(uint8_t)(UART_BRG_VALUE>>8);
    SPBRG=(uint8_t)UART_BRG_VALUE;
    RCSTA=0x90; TXSTA=0x24;
    PIE1bits.RCIE=1;
}
void uart_isr(void) {
    uint8_t bad, b, next;
    if(RCSTAbits.OERR) { RCSTAbits.CREN=0; RCSTAbits.CREN=1; rx_fault=1; }
    while(PIR1bits.RCIF) {
        bad=RCSTAbits.FERR; b=RCREG;
        if(bad) { rx_fault=1; continue; }
        next=(uint8_t)((rx_head+1u)&(UART_RX_BUFFER_SIZE-1u));
        if(next==rx_tail) rx_fault=1;
        else { rx_queue[rx_head]=b; rx_head=next; }
    }
}
uint8_t uart_read(uint8_t *b) {
    if(rx_fault) {
        INTCONbits.GIE=0; rx_tail=rx_head; rx_fault=0; INTCONbits.GIE=1;
        return 0;
    }
    if(rx_head==rx_tail) return 0;
    *b=rx_queue[rx_tail];
    rx_tail=(uint8_t)((rx_tail+1u)&(UART_RX_BUFFER_SIZE-1u)); return 1;
}
void uart_send(const Packet *p) {
    uint8_t frame[FRAME_SIZE],i;
    packet_encode(p,frame);
    for(i=0;i<FRAME_SIZE;i++) { while(!PIR1bits.TXIF) { } TXREG=frame[i]; }
}
