/* Included once by music_player.c after game_runtime.h. */
static void mic_check(void) {
    char number[6];
    tft_fill(BLACK);
    tft_text(4,8,"MIC CHECK",CYAN,BLACK,2);
    tft_text(4,44,"HZ / LOW / HIGH",WHITE,BLACK,1);
    tft_text(4,140,"RC0 BACK",YELLOW,BLACK,1);
    menu_reset_buttons();
    audio_start();
    while(PORTCbits.RC0) {
        if (!audio_ready) continue;
        pitch_begin(&pitch_debug,audio_samples);
        while (!pitch_step(&pitch_debug,audio_samples) && PORTCbits.RC0) {}
        game_number(number,pitch_debug.hz); tft_text(4,66,number,WHITE,BLACK,1);
        game_number(number,pitch_debug.low); tft_text(4,84,number,WHITE,BLACK,1);
        game_number(number,pitch_debug.high); tft_text(4,102,number,WHITE,BLACK,1);
        audio_start();
    }
    audio_stop(); menu_reset_buttons();
}

static void bt_reply(const char *s) {
    while (*s) { while (!PIR1bits.TXIF) {} TXREG=*s++; }
}
static bool bt_read(uint8_t *byte) {
    uint8_t ticks=0;
    tick_20ms_flag=0;
    for (;;) {
        if (!PORTCbits.RC0 || RCSTAbits.OERR) return false;
        if (PIR1bits.RCIF) break;
        if(tick_20ms_flag) {tick_20ms_flag=0;if(++ticks==150) return false;}
    }
    if(RCSTAbits.FERR) return false;
    *byte=RCREG;return true;
}
#include "song_receive.h"
static void bluetooth_mode(void) {
    /* Set up SD and check the existing catalog, including an empty PMS1. */
    PIE1bits.TMR1IE=0;OSCTUNEbits.PLLEN=0;sd_spi_setup();
    bool ok=sd_initialize_card() && sd_get_capacity() && sd_read_block(0) && valid_catalog();
    OSCTUNEbits.PLLEN=1;PIR1bits.TMR1IF=0;PIE1bits.TMR1IE=1;
    if(!ok) {ui_error(4);return;}
    TRISCbits.TRISC6=1;TRISCbits.TRISC7=1;
    TXSTA=0x24;BAUDCONbits.BRG16=1;SPBRGH=3;SPBRG=64;
    ui_message("BLUETOOTH","WAITING FOR PC");menu_reset_buttons();
    RCSTA=0x90;
    while(PORTCbits.RC0 && !PIR1bits.RCIF) {}
    if(PORTCbits.RC0) {
        uint8_t command;
        ok=bt_read(&command) && command=='U' && bt_receive();
        bt_reply(ok?"SAVED\n":"ERR\n");
        ui_message("BLUETOOTH",ok?"SONG SAVED":"UPLOAD FAILED");
        while(PORTCbits.RC0) {}
    }
    RCSTA=0;TXSTA=0;menu_reset_buttons();
}
