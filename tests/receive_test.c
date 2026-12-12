#include "game_core.h"
#include <string.h>
#include <assert.h>
#include <stdio.h>
#define MAX_SONGS 12
#define ENTRY_BASE 16
#define ENTRY_SIZE 32
static uint8_t disk[4][512],sector_buffer[512],stream[536];
static uint32_t sd_capacity_sectors=4;
static unsigned pos,limit;
static bool bt_read(uint8_t *c){if(pos>=limit)return false;*c=stream[pos++];return true;}
static void bt_reply(const char *s){(void)s;}
static bool sd_read_block(uint32_t n){assert(n<4);memcpy(sector_buffer,disk[n],512);return true;}
static bool sd_write_block(uint32_t n){assert(n<4);memcpy(disk[n],sector_buffer,512);return true;}
static uint32_t get32(unsigned off){uint32_t v;memcpy(&v,sector_buffer+off,4);return v;}
static void put32(unsigned off,uint32_t v){memcpy(sector_buffer+off,&v,4);}
#include "sd_catalog_validate.h"
static bool sd_catalog_count(uint8_t *c){sd_read_block(0);*c=sector_buffer[5];return valid_catalog();}
#include "song_receive.h"
int main(void){
    memcpy(disk[0],"PMS1",4);disk[0][4]=1;disk[0][8]=1;
    stream[0]='X';stream[16]=2;stream[17]=4;
    stream[20]=0x48;stream[21]=0x44;stream[22]=0xfd;stream[23]=5;stream[534]=0xfe;
    uint16_t crc=65535;
    for(unsigned i=20;i<536;i++)crc=bt_crc(crc,stream[i]);
    stream[18]=(uint8_t)(crc>>8);stream[19]=(uint8_t)crc;
    limit=534;assert(!bt_receive());assert(!disk[0][5]);
    pos=0;limit=536;stream[19]^=1;assert(!bt_receive());assert(!disk[0][5]);
    pos=0;stream[19]^=1;assert(bt_receive());assert(disk[0][5]==1 && disk[0][8]==3);
    pos=0;assert(!bt_receive());assert(disk[0][5]==1);
    sd_read_block(0);
    put32(36,0xffffff00UL);
    assert(!valid_catalog());
    put32(36,516);
    assert(valid_catalog());
    sector_buffer[5]=2;
    put32(64,2);put32(68,8);
    assert(!valid_catalog()); /* overlaps the first song */
    put32(64,3);put32(8,4);
    assert(valid_catalog());
    put32(68,1024);
    assert(!valid_catalog()); /* extends beyond next and card capacity */
    puts("PASS catalog validation: overflow, overlap and out of bounds");
    puts("PASS receiver: interrupted second sector, CRC failure, commit, duplicate");
    return 0;
}
