/*
 * 1.8 吋 TFT（ST7735/ST7735S，128x160，SPI）單獨點亮測試
 * PIC18F4520，內部 8 MHz x4 PLL = 32 MHz（與 music_player.c 播放時相同）
 *
 * 接線（DIP-40）：
 *   TFT SCL/SCK  -> RC3/SCK  第 18 腳   （硬體 SPI 時脈）
 *   TFT SDA/MOSI -> RC5/SDO  第 24 腳   （硬體 SPI 資料）
 *   TFT CS       -> RD5      第 28 腳
 *   TFT DC/A0/RS -> RD6      第 29 腳
 *   TFT RES/RST  -> RD7      第 30 腳
 *   TFT VCC      -> 依模組標示（板上有穩壓才可接 5 V）
 *   TFT BL/LED   -> 依模組標示（通常接 VCC）
 *   TFT GND      -> GND
 *   狀態燈（可不接）-> RA1 第 3 腳 -> 330 Ω~1 kΩ -> LED 長腳，LED 短腳 -> GND
 * RD0~RD4（蜂鳴器）、RB0~RB5/RC0（按鍵）、RA0（麥克風）、RC6/RC7（藍牙 UART）、
 * RC2/RC4（SD 的 CS/MISO）不參與 TFT 資料傳輸；RC2 會保持高電位以取消選取 SD。
 *
 * 開機後分三階段（不用螢幕也能用電表確認）：
 *   第 1 階段 腳位檢查（約 20 秒）：SCL/SDA/RES/DC 四條線和狀態燈一起
 *            「高 1 秒、低 1 秒」慢慢切換。電表量 PIC 腳應在 0 V 和 5 V 間跳，
 *            量電平轉換器 LV 側或螢幕腳應在 0 V 和 3.3 V 間跳。
 *   第 2 階段 畫面測試（約 7 秒）：狀態燈恆亮。
 *   第 3 階段 計數器：狀態燈快閃（每秒約 5 次）＝程式全部跑完、持續在更新畫面。
 *   狀態燈完全不亮 → PIC 沒在跑（電源、燒錄、PICkit 沒拔）。
 *
 * 畫面依序：紅 -> 綠 -> 藍 -> 白 -> 黑（每色 1 秒，順便確認顏色順序與反相）
 *           -> 四角方塊＋彩條＋文字（確認方向與邊界偏移）
 *           -> 計數器持續更新（確認局部更新與速度）
 *
 * 畫面不對時只要改下面幾個設定：
 */
#define TFT_INVERT   0   /* 黑白顛倒（IPS 面板常見）→ 改成 1 */
#define TFT_BGR      0   /* 紅藍對調 → 0/1 互換（本組面板實測為 0） */
#define TFT_COL_OFS  0   /* 邊緣有雜點或少一條 → 試 2 */
#define TFT_ROW_OFS  0   /* 同上 → 試 1 */
#define TFT_ROTATE   0   /* 0 直立 128x160；1 橫向 160x128 */
#ifndef PIN_TEST_CYCLES
#define PIN_TEST_CYCLES 10   /* 第 1 階段次數，每次 2 秒；0 = 跳過腳位檢查 */
#endif
#ifndef SPI_DIV
#define SPI_DIV      2   /* SPI 時脈：0 = 8 MHz，1 = 2 MHz，2 = 500 kHz（預設，MOSFET 型電平轉換器用） */
#endif

#include <xc.h>
#include <stdint.h>

#pragma config OSC = INTIO67
#pragma config FCMEN = OFF
#pragma config IESO = OFF
#pragma config PWRT = ON
#pragma config BOREN = SBORDIS
#pragma config WDT = OFF
#pragma config MCLRE = ON    /* 與播放器一致：第 1 腳用 10 kΩ 上拉到 5 V */
#pragma config LPT1OSC = OFF
#pragma config PBADEN = OFF
#pragma config LVP = OFF
#pragma config XINST = OFF
#pragma config CP0 = OFF, CP1 = OFF, CP2 = OFF, CP3 = OFF, CPB = OFF, CPD = OFF
#pragma config WRT0 = OFF, WRT1 = OFF, WRT2 = OFF, WRT3 = OFF, WRTC = OFF, WRTB = OFF, WRTD = OFF
#pragma config EBTR0 = OFF, EBTR1 = OFF, EBTR2 = OFF, EBTR3 = OFF, EBTRB = OFF

#define _XTAL_FREQ 32000000UL

#define TFT_CS   LATDbits.LATD5
#define TFT_DC   LATDbits.LATD6
#define TFT_RST  LATDbits.LATD7
#define STATUS_LED LATAbits.LATA1

#if TFT_ROTATE
#define TFT_W 160u
#define TFT_H 128u
#else
#define TFT_W 128u
#define TFT_H 160u
#endif

/* RGB565 顏色 */
#define BLACK   0x0000u
#define WHITE   0xFFFFu
#define RED     0xF800u
#define GREEN   0x07E0u
#define BLUE    0x001Fu
#define YELLOW  0xFFE0u
#define CYAN    0x07FFu
#define MAGENTA 0xF81Fu

/* ---------------------------------------------------------------- SPI */
static void spi_init(void) {
    TRISCbits.TRISC3 = 0;   /* SCK 輸出 */
    TRISCbits.TRISC5 = 0;   /* SDO 輸出 */
    TRISCbits.TRISC4 = 1;   /* SDI 不用，保持輸入 */
    SSPSTAT = 0x40;         /* CKE=1：SPI mode 0 */
    SSPCON1 = 0x20 | SPI_DIV; /* SSPEN=1，CKP=0，主模式 Fosc/4、/16、/64 */
}

static void spi_write(uint8_t b) {
    SSPBUF = b;
    while (!SSPSTATbits.BF) { }
    volatile uint8_t dummy = SSPBUF;  /* 讀出以清除 BF */
    (void)dummy;
}

/* ------------------------------------------------------------- ST7735 */
static void tft_cmd(uint8_t c) {
    TFT_DC = 0; TFT_CS = 0; spi_write(c); TFT_CS = 1;
}

static void tft_data(uint8_t d) {
    TFT_DC = 1; TFT_CS = 0; spi_write(d); TFT_CS = 1;
}

static void tft_window(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1) {
#if TFT_ROTATE
    uint8_t co = TFT_ROW_OFS, ro = TFT_COL_OFS;
#else
    uint8_t co = TFT_COL_OFS, ro = TFT_ROW_OFS;
#endif
    tft_cmd(0x2A); tft_data(0); tft_data(x0 + co); tft_data(0); tft_data(x1 + co); /* CASET */
    tft_cmd(0x2B); tft_data(0); tft_data(y0 + ro); tft_data(0); tft_data(y1 + ro); /* RASET */
    tft_cmd(0x2C);                                                                 /* RAMWR */
}

static void tft_init(void) {
    TRISDbits.TRISD5 = 0; TRISDbits.TRISD6 = 0; TRISDbits.TRISD7 = 0;
    TFT_CS = 1; TFT_DC = 1;

    TFT_RST = 1; __delay_ms(10);       /* 硬體重置 */
    TFT_RST = 0; __delay_ms(20);
    TFT_RST = 1; __delay_ms(150);

    tft_cmd(0x01); __delay_ms(150);    /* SWRESET */
    tft_cmd(0x11); __delay_ms(150);    /* SLPOUT：離開睡眠 */

    tft_cmd(0xB1); tft_data(0x01); tft_data(0x2C); tft_data(0x2D);  /* 畫面更新率 */
    tft_cmd(0xB4); tft_data(0x07);                                   /* 反轉控制 */
    tft_cmd(0xC0); tft_data(0xA2); tft_data(0x02); tft_data(0x84);  /* 電源設定 */
    tft_cmd(0xC1); tft_data(0xC5);
    tft_cmd(0xC2); tft_data(0x0A); tft_data(0x00);
    tft_cmd(0xC5); tft_data(0x0E);                                   /* VCOM */

#if TFT_INVERT
    tft_cmd(0x21);                     /* INVON：反相 */
#else
    tft_cmd(0x20);                     /* INVOFF */
#endif

    /* MADCTL：MY MX MV ML RGB MH - -（0x08 = BGR） */
#if TFT_BGR
#define MADCTL_BGR 0x08u
#else
#define MADCTL_BGR 0x00u
#endif
    tft_cmd(0x36);
#if TFT_ROTATE
    tft_data(0x60 | MADCTL_BGR);   /* MX+MV：橫向 */
#else
    tft_data(0xC0 | MADCTL_BGR);   /* MY+MX：直立 */
#endif

    tft_cmd(0x3A); tft_data(0x05);     /* COLMOD：16-bit RGB565 */

    tft_cmd(0x13); __delay_ms(10);     /* NORON */
    tft_cmd(0x29); __delay_ms(100);    /* DISPON：開顯示 */
}

static void tft_fill_rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t color) {
    uint8_t hi = (uint8_t)(color >> 8), lo = (uint8_t)color;
    uint16_t n = (uint16_t)w * h;
    if (!w || !h) return;
    tft_window(x, y, (uint8_t)(x + w - 1u), (uint8_t)(y + h - 1u));
    TFT_DC = 1; TFT_CS = 0;
    while (n--) { spi_write(hi); spi_write(lo); }
    TFT_CS = 1;
}

static void tft_fill(uint16_t color) {
    tft_fill_rect(0, 0, TFT_W, TFT_H, color);
}

/* ---------------------------------------------------------- 5x7 字型 */
/* 每字 5 欄，位元 0 在上；只放測試用到的字元：空白 ! - . : 0-9 A-Z */
static const uint8_t font_digits[10][5] = {
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},
    {0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},{0x36,0x49,0x49,0x49,0x36},
    {0x06,0x49,0x49,0x29,0x1E},
};
static const uint8_t font_upper[26][5] = {
    {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},
    {0x3E,0x41,0x49,0x49,0x7A},{0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},
    {0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
    {0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},
    {0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},
    {0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},
};

static const uint8_t *glyph(char c) {
    static const uint8_t space[5] = {0, 0, 0, 0, 0};
    static const uint8_t bang[5]  = {0x00,0x00,0x5F,0x00,0x00};
    static const uint8_t dash[5]  = {0x08,0x08,0x08,0x08,0x08};
    static const uint8_t dot[5]   = {0x00,0x60,0x60,0x00,0x00};
    static const uint8_t colon[5] = {0x00,0x36,0x36,0x00,0x00};
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c >= '0' && c <= '9') return font_digits[c - '0'];
    if (c >= 'A' && c <= 'Z') return font_upper[c - 'A'];
    if (c == '!') return bang;
    if (c == '-') return dash;
    if (c == '.') return dot;
    if (c == ':') return colon;
    return space;
}

/* 一次送出整個字元方塊（含 1 欄間距），scale 為放大倍率 */
static void tft_char(uint8_t x, uint8_t y, char c, uint16_t fg, uint16_t bg, uint8_t scale) {
    const uint8_t *g = glyph(c);
    uint8_t w = (uint8_t)(6u * scale), h = (uint8_t)(8u * scale);
    if (x + w > TFT_W || y + h > TFT_H) return;
    tft_window(x, y, (uint8_t)(x + w - 1u), (uint8_t)(y + h - 1u));
    TFT_DC = 1; TFT_CS = 0;
    for (uint8_t row = 0; row < h; row++) {
        uint8_t bit = (uint8_t)(1u << (row / scale));
        for (uint8_t col = 0; col < w; col++) {
            uint8_t gc = (uint8_t)(col / scale);
            uint16_t px = (gc < 5u && (g[gc] & bit)) ? fg : bg;
            spi_write((uint8_t)(px >> 8)); spi_write((uint8_t)px);
        }
    }
    TFT_CS = 1;
}

static void tft_text(uint8_t x, uint8_t y, const char *s, uint16_t fg, uint16_t bg, uint8_t scale) {
    while (*s) { tft_char(x, y, *s++, fg, bg, scale); x = (uint8_t)(x + 6u * scale); }
}

/* -------------------------------------------------------------- 測試 */
static void delay_s(uint8_t s) {
    while (s--) { for (uint8_t i = 0; i < 10; i++) __delay_ms(100); }
}

/* 第 1 階段：SPI 關閉，四條訊號線當一般 I/O 慢慢切換，方便用電表逐段量 */
static void pin_test(void) {
    SSPCON1 = 0;                       /* 關掉 MSSP，RC3/RC5 回到一般 I/O */
    TRISCbits.TRISC3 = 0; TRISCbits.TRISC5 = 0;
    TRISDbits.TRISD6 = 0; TRISDbits.TRISD7 = 0;
    for (uint8_t i = 0; i < PIN_TEST_CYCLES; i++) {
        LATCbits.LATC3 = 1; LATCbits.LATC5 = 1; TFT_RST = 1; TFT_DC = 1; STATUS_LED = 1;
        delay_s(1);
        LATCbits.LATC3 = 0; LATCbits.LATC5 = 0; TFT_RST = 0; TFT_DC = 0; STATUS_LED = 0;
        delay_s(1);
    }
}

static void test_pattern(void) {
    static const uint16_t bars[8] = {WHITE, YELLOW, CYAN, GREEN, MAGENTA, RED, BLUE, BLACK};
    uint8_t bw = TFT_W / 8u;

    tft_fill(BLACK);
    /* 四角各一個 8x8 方塊：紅=左上 綠=右上 藍=左下 白=右下 */
    tft_fill_rect(0, 0, 8, 8, RED);
    tft_fill_rect(TFT_W - 8u, 0, 8, 8, GREEN);
    tft_fill_rect(0, TFT_H - 8u, 8, 8, BLUE);
    tft_fill_rect(TFT_W - 8u, TFT_H - 8u, 8, 8, WHITE);
    /* 外框：每邊都要完整看到一條黃線 */
    tft_fill_rect(0, 10, 1, TFT_H - 20u, YELLOW);
    tft_fill_rect(TFT_W - 1u, 10, 1, TFT_H - 20u, YELLOW);
    tft_fill_rect(10, 0, TFT_W - 20u, 1, YELLOW);
    tft_fill_rect(10, TFT_H - 1u, TFT_W - 20u, 1, YELLOW);
    /* 彩條 */
    for (uint8_t i = 0; i < 8; i++) tft_fill_rect((uint8_t)(i * bw), 40, bw, 24, bars[i]);

    tft_text(12, 14, "TFT OK!", WHITE, BLACK, 2);
    tft_text(4, 68, "PIC18F4520", CYAN, BLACK, 1);
    tft_text(4, 78, "ST7735 SPI", CYAN, BLACK, 1);
    tft_text(4, 88, "RED TL GRN TR", WHITE, BLACK, 1);
    tft_text(4, 98, "BLU BL WHT BR", WHITE, BLACK, 1);
}

void main(void) {
    OSCCONbits.IRCF = 0b111;   /* 8 MHz */
    OSCTUNEbits.PLLEN = 1;     /* x4 PLL -> 32 MHz */
    ADCON1 = 0x0F;             /* 全部數位 I/O */
    LATD = 0xFF;               /* buzzers idle high; TFT CS/DC/RES high */
    TRISD = 0x00;
    TRISAbits.TRISA1 = 0;      /* 狀態燈 */
    STATUS_LED = 0;

    LATCbits.LATC2 = 1;        /* deselect SD before shared SPI pin test */
    TRISCbits.TRISC2 = 0;
    pin_test();                /* 第 1 階段 */

    STATUS_LED = 1;            /* 第 2 階段：恆亮 */
    spi_init();
    tft_init();

    tft_fill(RED);   tft_text(4, 4, "RED", WHITE, RED, 2);     delay_s(1);
    tft_fill(GREEN); tft_text(4, 4, "GREEN", BLACK, GREEN, 2); delay_s(1);
    tft_fill(BLUE);  tft_text(4, 4, "BLUE", WHITE, BLUE, 2);   delay_s(1);
    tft_fill(WHITE); tft_text(4, 4, "WHITE", BLACK, WHITE, 2); delay_s(1);
    tft_fill(BLACK); tft_text(4, 4, "BLACK", WHITE, BLACK, 2); delay_s(1);

    test_pattern();

    /* 計數器：數字持續跳動代表程式沒當、局部更新正常 */
    uint16_t count = 0;
    char buf[6];
    while (1) {
        uint16_t v = count++;
        for (int8_t i = 4; i >= 0; i--) { buf[i] = (char)('0' + v % 10u); v /= 10u; }
        buf[5] = 0;
        tft_text(10, TFT_H - 16u, "CNT", YELLOW, BLACK, 1);
        tft_text(32, TFT_H - 20u, buf, YELLOW, BLACK, 2);
        STATUS_LED = !STATUS_LED;  /* 第 3 階段：快閃 */
        __delay_ms(100);
    }
}
