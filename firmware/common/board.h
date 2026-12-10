#ifndef BOARD_H
#define BOARD_H
#include <xc.h>
#include "core.h"
#define _XTAL_FREQ SYSTEM_CLOCK_HZ
void board_init(void);
void uart_send(const Packet *p);
uint8_t uart_read(uint8_t *b);
void uart_isr(void);
#endif
