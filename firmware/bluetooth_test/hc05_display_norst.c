#include <xc.h>
#include <stdint.h>

#define _XTAL_FREQ 8000000UL

#pragma config OSC=INTIO67
#pragma config FCMEN=OFF
#pragma config IESO=OFF
#pragma config PWRT=ON
#pragma config BOREN=ON
#pragma config BORV=3
#pragma config WDT=OFF
#pragma config MCLRE=OFF
#pragma config LVP=OFF
#pragma config XINST=OFF
#pragma config PBADEN=OFF
#pragma config CP0=OFF,CP1=OFF,CP2=OFF,CP3=OFF,CPB=OFF,CPD=OFF
#pragma config WRT0=OFF,WRT1=OFF,WRT2=OFF,WRT3=OFF,WRTC=OFF,WRTB=OFF,WRTD=OFF
#pragma config EBTR0=OFF,EBTR1=OFF,EBTR2=OFF,EBTR3=OFF,EBTRB=OFF

// PIC18F4520, 40-pin DIP: RD0 (19) = CLK, RD1 (20) = DIO.
// The HW-069 module pulls DIO high. Never drive DIO high during ACK.
#define CLK LATDbits.LATD0
#define DIO_RELEASE TRISDbits.TRISD1
#define WAIT() __delay_us(40)
#define COLON 0x80

// Segments a..g are bits 0..6. Bit 7 on digit 2 controls the colon.
static const uint8_t segments[10]={
    0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F
};

static void start_frame(void){
    DIO_RELEASE=0;
    WAIT();
    CLK=0;
    WAIT();
}

static void stop_frame(void){
    DIO_RELEASE=0;
    WAIT();
    CLK=1;
    WAIT();
    DIO_RELEASE=1;
    WAIT();
}

static void write_byte(uint8_t value){
    for(uint8_t bit=0;bit<8;bit++){
        DIO_RELEASE=(value&1u)!=0;
        WAIT();
        CLK=1;
        WAIT();
        CLK=0;
        WAIT();
        value>>=1;
    }
    // Ninth clock belongs to the TM1637. Refresh even after a missed ACK.
    DIO_RELEASE=1;
    WAIT();
    CLK=1;
    WAIT();
    CLK=0;
    WAIT();
}

static void command(uint8_t value){
    start_frame();
    write_byte(value);
    stop_frame();
}

static void show(uint8_t a,uint8_t b,uint8_t c,uint8_t d,uint8_t colon){
    command(0x40); // Write display RAM, auto-increment.
    start_frame();
    write_byte(0xC0); // Leftmost digit.
    write_byte(segments[a]);
    write_byte(segments[b]|colon);
    write_byte(segments[c]);
    write_byte(segments[d]);
    stop_frame();
    command(0x8A); // Display on, brightness level 2 of 0..7.
}

static void init_uart(void){
    TRISCbits.TRISC6=1;
    TRISCbits.TRISC7=1;
    TXSTA=0x24;
    BAUDCONbits.BRG16=1;
    SPBRGH=0;
    SPBRG=207; // 9600 baud at 8 MHz.
    RCSTA=0x90;
}

static void reply(const char *text){
    while(*text){
        while(!PIR1bits.TXIF){}
        TXREG=*text++;
    }
}

void main(void){
    static const char ping[]="PING";
    uint8_t matched=0;
    uint8_t status=1;
    uint8_t shown=1;
    uint8_t idle_ticks=0;

    OSCTUNEbits.PLLEN=0;
    OSCCON=0x72;
    TRISEbits.PSPMODE=0;
    LATDbits.LATD1=0;
    DIO_RELEASE=1;
    CLK=1;
    TRISDbits.TRISD0=0;
    __delay_ms(150);
    show(8,8,8,8,COLON);
    __delay_ms(500);
    show(1,1,1,1,0);

    PR2=249;
    PIR1bits.TMR2IF=0;
    T2CON=0x27; // 10 ms at 8 MHz: prescaler 16, postscaler 5.
    init_uart();

    for(;;){
        if(PIR1bits.TMR2IF){
            PIR1bits.TMR2IF=0;
            if(idle_ticks<3)++idle_ticks;
        }

        if(RCSTAbits.OERR){
            RCSTAbits.CREN=0;
            RCSTAbits.CREN=1;
            status=4;
            matched=0;
            idle_ticks=0;
        }

        if(PIR1bits.RCIF){
            uint8_t bad=RCSTAbits.FERR;
            uint8_t c=RCREG;
            idle_ticks=0;
            if(bad){
                status=4;
                matched=0;
            }else if(c=='\n'){
                if(matched==4){
                    reply("PONG\n");
                    status=5;
                }else{
                    reply("ERR\n");
                    status=3;
                }
                matched=0;
            }else if(c!='\r'){
                if(matched<4&&c==(uint8_t)ping[matched]){
                    ++matched;
                }else{
                    matched=5;
                }
                status=2;
            }
        }

        // Leave enough idle time for the complete UART message before drawing.
        if(idle_ticks==3&&status!=shown){
            show(status,status,status,status,0);
            shown=status;
        }
    }
}

