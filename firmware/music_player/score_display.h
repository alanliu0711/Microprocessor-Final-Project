#ifndef SCORE_DISPLAY_H
#define SCORE_DISPLAY_H
#include <stdint.h>
extern uint8_t score_display_ack;
void score_display_init(void);
void score_display_write(uint16_t score);
#endif
