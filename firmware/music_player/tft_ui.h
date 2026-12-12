#ifndef TFT_UI_H
#define TFT_UI_H
#include "tft_mirror.h"
#define TFT_INVERT 0
#define TFT_BGR 0
#define TFT_COL_OFS 0
#define TFT_ROW_OFS 0
#define TFT_ROTATE 0
#define TFT_CS   LATDbits.LATD5
#define TFT_DC   LATDbits.LATD6
#define TFT_RST  LATDbits.LATD7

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
static void spi_write(uint8_t b) { (void)spi_transfer(b); }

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
#if TFT_UART_MIRROR
    mirror_rect(x, y, w, h, color);
#endif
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
    static const uint8_t slash[5] = {0x20,0x10,0x08,0x04,0x02};
    static const uint8_t less[5] = {0x08,0x14,0x22,0x41,0x00};
    static const uint8_t greater[5] = {0x00,0x41,0x22,0x14,0x08};
    static const uint8_t hash[5] = {0x14,0x7F,0x14,0x7F,0x14};
    static const uint8_t plus[5] = {0x08,0x08,0x3E,0x08,0x08};
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c >= '0' && c <= '9') return font_digits[c - '0'];
    if (c >= 'A' && c <= 'Z') return font_upper[c - 'A'];
    if (c == '!') return bang;
    if (c == '-') return dash;
    if (c == '.') return dot;
    if (c == ':') return colon;
    if (c == '/') return slash;
    if (c == '<') return less;
    if (c == '>') return greater;
    if (c == '#') return hash;
    if (c == '+') return plus;
    return space;
}

/* 一次送出整個字元方塊（含 1 欄間距），scale 為放大倍率 */
static void tft_char(uint8_t x, uint8_t y, char c, uint16_t fg, uint16_t bg, uint8_t scale) {
    const uint8_t *g = glyph(c);
    uint8_t w = (uint8_t)(6u * scale), h = (uint8_t)(8u * scale);
    if (x + w > TFT_W || y + h > TFT_H) return;
#if TFT_UART_MIRROR
    mirror_char(x, y, c, fg, bg, scale);
#endif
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

#endif
