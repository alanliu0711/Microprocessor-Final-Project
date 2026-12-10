#include "core.h"
#include <string.h>
uint8_t crc8(const uint8_t *p, uint8_t n) {
    uint8_t c = 0, b;
    while (n--) {
        c ^= *p++;
        for (b = 0; b < 8; b++) c = (uint8_t)((c & 0x80u) ? ((uint16_t)c << 1) ^ 7u : ((uint16_t)c << 1));
    }
    return c;
}
void packet_encode(const Packet *p, uint8_t *o) {
    o[0]=0xA5; o[1]=p->type; o[2]=p->seq; o[3]=p->note;
    o[4]=(uint8_t)p->ms; o[5]=(uint8_t)(p->ms >> 8); o[6]=crc8(o+1,5);
}
uint8_t packet_feed(Parser *p, uint8_t b, uint16_t now, Packet *o) {
    uint8_t i;
    if ((uint16_t)(now-p->last) > UART_FRAME_TIMEOUT_MS) p->used=0;
    p->last=now;
    if (!p->used && b!=0xA5u) return 0;
    p->data[p->used++]=b;
    if (p->used<FRAME_SIZE) return 0;
    p->used=0;
    if (crc8(p->data+1,5)!=p->data[6]) {
        for(i=1;i<FRAME_SIZE;i++) if(p->data[i]==0xA5u) {
            p->used=(uint8_t)(FRAME_SIZE-i);
            memmove(p->data,p->data+i,p->used); break;
        }
        return 0;
    }
    o->type=p->data[1]; o->seq=p->data[2]; o->note=p->data[3];
    o->ms=(uint16_t)p->data[4] | ((uint16_t)p->data[5]<<8);
    return 1;
}
