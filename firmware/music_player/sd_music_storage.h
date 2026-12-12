#ifndef SD_MUSIC_STORAGE_H
#define SD_MUSIC_STORAGE_H
#include <stdint.h>
#include <stdbool.h>

// Raw-card test layout. Sector 0 catalog; song data begins at sector 1.
// This deliberately does not implement FAT. Only use a disposable card.
#if STORAGE_INCLUDE_SEED
#define SONG_BYTES ((uint16_t)sizeof(test_song_stream))
#define SONG_SECTORS ((uint16_t)((SONG_BYTES + 511U) / 512U))
#endif
#define MAX_SONGS 12U
#define ENTRY_SIZE 32U
#define ENTRY_BASE 16U
static uint8_t sector_buffer[512];
static uint8_t sd_high_capacity;
static uint32_t sd_capacity_sectors;
static uint32_t selected_start;
static uint16_t selected_bytes;
static uint32_t loaded_song_sector = 0xFFFFFFFFUL;
volatile uint8_t sd_music_status;

static uint8_t spi_transfer(uint8_t value) {
    PIR1bits.SSPIF = 0;
    SSPBUF = value;
    while (!PIR1bits.SSPIF) { }
    PIR1bits.SSPIF = 0;
    return SSPBUF;
}
static void sd_deselect(void) { LATCbits.LATC2 = 1; spi_transfer(0xFF); }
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
        if (!(response & 0x80U)) break;
    }
    return response;
}
static uint32_t card_address(uint32_t sector) {
    return sd_high_capacity ? sector : (sector << 9);
}
static bool sd_read_block(uint32_t sector) {
    LATCbits.LATC2 = 0;
    if (sd_command(17, card_address(sector), 0x01) != 0) { sd_deselect(); return false; }
    uint8_t token = 0xFF;
    for (uint16_t i = 0; i < 10000; i++) {
        token = spi_transfer(0xFF);
        if (token != 0xFF) break;
    }
    if (token != 0xFE) { sd_deselect(); return false; }
    for (uint16_t i = 0; i < 512; i++) sector_buffer[i] = spi_transfer(0xFF);
    spi_transfer(0xFF); spi_transfer(0xFF);
    sd_deselect();
    return true;
}
#if STORAGE_INCLUDE_SEED
static bool sd_write_block(uint32_t sector) {
    LATCbits.LATC2 = 0;
    if (sd_command(24, card_address(sector), 0x01) != 0) { sd_deselect(); return false; }
    spi_transfer(0xFF); spi_transfer(0xFE);
    for (uint16_t i = 0; i < 512; i++) spi_transfer(sector_buffer[i]);
    spi_transfer(0xFF); spi_transfer(0xFF);
    uint8_t response = spi_transfer(0xFF);
    if ((response & 0x1FU) != 0x05U) { sd_deselect(); return false; }
    uint16_t i;
    for (i = 0; i < 30000; i++) if (spi_transfer(0xFF) == 0xFF) break;
    sd_deselect();
    return i != 30000;
}
#endif
static bool sd_initialize_card(void) {
    LATCbits.LATC2 = 1;
    __delay_ms(100);
    for (uint8_t i = 0; i < 10; i++) spi_transfer(0xFF);
    LATCbits.LATC2 = 0;
    uint8_t r = 0xFF;
    for (uint8_t retry = 0; retry < 10; retry++) {
        r = sd_command(0, 0, 0x95);
        if (r == 0x01) break;
        __delay_ms(10);
    }
    if (r != 0x01) { sd_deselect(); return false; }
    r = sd_command(8, 0x1AAUL, 0x87);
    uint8_t version2 = 0;
    if (r == 0x01) {
        uint8_t reply[4];
        for (uint8_t i = 0; i < 4; i++) reply[i] = spi_transfer(0xFF);
        if (reply[2] != 1 || reply[3] != 0xAA) { sd_deselect(); return false; }
        version2 = 1;
    } else if (r != 0x05) { sd_deselect(); return false; }
    uint16_t tries;
    for (tries = 0; tries < 1000; tries++) {
        r = sd_command(55, 0, 0x01);
        if (r > 1) { sd_deselect(); return false; }
        r = sd_command(41, version2 ? 0x40000000UL : 0, 0x01);
        if (r == 0) break;
        if (r != 1) { sd_deselect(); return false; }
        __delay_ms(1);
    }
    if (tries == 1000 || sd_command(58, 0, 0x01) != 0) { sd_deselect(); return false; }
    uint8_t ocr0 = spi_transfer(0xFF);
    for (uint8_t i = 0; i < 3; i++) spi_transfer(0xFF);
    sd_high_capacity = (ocr0 & 0x40U) ? 1 : 0;
    if (!sd_high_capacity && sd_command(16, 512, 0x01) != 0) { sd_deselect(); return false; }
    sd_deselect();
    return true;
}
static bool sd_get_capacity(void) {
    LATCbits.LATC2 = 0;
    if (sd_command(9, 0, 0x01) != 0) { sd_deselect(); return false; }
    uint8_t token = 0xFF;
    for (uint16_t i = 0; i < 10000; i++) {
        token = spi_transfer(0xFF);
        if (token != 0xFF) break;
    }
    if (token != 0xFE) { sd_deselect(); return false; }
    uint8_t csd[16];
    for (uint8_t i = 0; i < 16; i++) csd[i] = spi_transfer(0xFF);
    spi_transfer(0xFF); spi_transfer(0xFF); sd_deselect();
    if ((csd[0] >> 6) == 1) {
        uint32_t csize = ((uint32_t)(csd[7] & 0x3F) << 16) | ((uint16_t)csd[8] << 8) | csd[9];
        sd_capacity_sectors = (csize + 1UL) * 1024UL;
    } else if ((csd[0] >> 6) == 0 && (csd[5] & 0x0F) >= 9) {
        uint32_t csize = ((uint16_t)(csd[6] & 3) << 10) | ((uint16_t)csd[7] << 2) | (csd[8] >> 6);
        uint8_t mult = (uint8_t)(((csd[9] & 3) << 1) | (csd[10] >> 7));
        sd_capacity_sectors = (csize + 1UL) << (mult + 2U + (csd[5] & 0x0F) - 9U);
    } else return false;
    return sd_capacity_sectors > 1;
}
static uint32_t get32(uint16_t offset) {
    return (uint32_t)sector_buffer[offset] | ((uint32_t)sector_buffer[offset+1] << 8) |
           ((uint32_t)sector_buffer[offset+2] << 16) | ((uint32_t)sector_buffer[offset+3] << 24);
}
#if STORAGE_INCLUDE_SEED
static void put32(uint16_t offset, uint32_t value) {
    for (uint8_t i = 0; i < 4; i++) sector_buffer[offset+i] = (uint8_t)(value >> (8U*i));
}
#endif
static bool previous_test_pattern(void) {
    for (uint16_t i = 0; i < 512; i++)
        if (sector_buffer[i] != (uint8_t)((i * 37U + 0x5AU) & 0xFFU)) return false;
    return true;
}
#if STORAGE_INCLUDE_SEED
static void blank_catalog(void) {
    for (uint16_t i = 0; i < 512; i++) sector_buffer[i] = 0;
    sector_buffer[0]='P'; sector_buffer[1]='M'; sector_buffer[2]='S'; sector_buffer[3]='1';
    sector_buffer[4]=1; sector_buffer[5]=0; put32(8,1);
}
#endif
#include "sd_catalog_validate.h"
static bool find_or_append_stupid_song(void) {
#if STORAGE_INCLUDE_SEED
    if (!sd_read_block(0)) { sd_music_status=3; return false; }
    if (previous_test_pattern()) blank_catalog();
    if (!valid_catalog()) { sd_music_status=4; return false; }
    uint8_t count = sector_buffer[5];
    for (uint8_t i=0; i<count; i++) {
        uint16_t off = ENTRY_BASE + (uint16_t)i*ENTRY_SIZE;
        const char name[]="stupid-song";
        bool match=true;
        for (uint8_t j=0; j<sizeof(name); j++) if (sector_buffer[off+j]!=(uint8_t)name[j]) match=false;
        if (match) {
            selected_start=get32((uint16_t)(off+16));
            if (get32((uint16_t)(off+20)) != SONG_BYTES) { sd_music_status=5; return false; }
            selected_bytes=SONG_BYTES;
            return true;
        }
    }
    if (count>=MAX_SONGS) { sd_music_status=6; return false; }
    uint32_t start=get32(8);
    if (start > sd_capacity_sectors || SONG_SECTORS > sd_capacity_sectors - start) { sd_music_status=7; return false; }
    // Commit data first, catalog last. A failed write never points at incomplete data.
    for (uint16_t block=0; block<SONG_SECTORS; block++) {
        for (uint16_t j=0; j<512; j++) {
            uint32_t position=(uint32_t)block*512UL+j;
            sector_buffer[j]=(position<SONG_BYTES)?test_song_stream[(uint16_t)position]:0xFF;
        }
        if (!sd_write_block(start+block)) { sd_music_status=8; return false; }
    }
    // Verify data before publishing its entry.
    for (uint16_t block=0; block<SONG_SECTORS; block++) {
        if (!sd_read_block(start+block)) { sd_music_status=9; return false; }
        for (uint16_t j=0; j<512; j++) {
            uint32_t position=(uint32_t)block*512UL+j;
            if (position<SONG_BYTES && sector_buffer[j]!=test_song_stream[(uint16_t)position]) {
                sd_music_status=10; return false;
            }
        }
    }
    if (!sd_read_block(0)) { sd_music_status=11; return false; }
    if (previous_test_pattern()) blank_catalog();
    if (!valid_catalog()) { sd_music_status=11; return false; }
    uint16_t off=ENTRY_BASE + (uint16_t)count*ENTRY_SIZE;
    for (uint8_t i=0;i<ENTRY_SIZE;i++) sector_buffer[off+i]=0;
    const char name[]="stupid-song";
    for (uint8_t i=0;i<sizeof(name);i++) sector_buffer[off+i]=(uint8_t)name[i];
    put32((uint16_t)(off+16),start);
    put32((uint16_t)(off+20),SONG_BYTES);
    sector_buffer[5]=count+1;
    put32(8,start+SONG_SECTORS);
    if (!sd_write_block(0)) { sd_music_status=12; return false; }
    selected_start=start; selected_bytes=SONG_BYTES;
    return true;
#else
    sd_music_status=15; /* Seed disabled: use an existing nonempty PMS1 card. */
    return false;
#endif
}
#if SONG_SOURCE_FLASH
/* No-SD build: one song in program memory, same event format as the card. */
#include "flash_song_data.h"
static bool sd_catalog_count(uint8_t *count) { *count = 1; return true; }
static bool sd_catalog_entry(uint8_t index, char name[17]) {
    const char *src = FLASH_SONG_NAME;
    uint8_t i;
    if (index) return false;
    for (i = 0; i < 16 && src[i]; i++) name[i] = src[i];
    while (i < 17) name[i++] = 0;
    return true;
}
static bool sd_catalog_select(uint8_t index) {
    if (index) return false;
    selected_start = 0xF1A5UL; /* High-score signature for the flash song. */
    selected_bytes = (uint16_t)sizeof(flash_song);
    return true;
}
static bool read_song_event(uint16_t offset, uint8_t event[4]) {
    if ((uint32_t)offset + 4UL > sizeof(flash_song)) { sd_music_status = 13; return false; }
    for (uint8_t i = 0; i < 4; i++) event[i] = flash_song[offset + i];
    return true;
}
#else
static bool sd_catalog_count(uint8_t *count) {
    if (!sd_read_block(0) || !valid_catalog()) return false;
    *count = sector_buffer[5];
    return true;
}
static bool sd_catalog_entry(uint8_t index, char name[17]) {
    if (!sd_read_block(0) || !valid_catalog() || index >= sector_buffer[5]) return false;
    uint16_t off = ENTRY_BASE + (uint16_t)index * ENTRY_SIZE;
    for (uint8_t i=0; i<16; i++) name[i]=(char)sector_buffer[off+i];
    name[16]=0;
    return true;
}
static bool sd_catalog_select(uint8_t index) {
    if (!sd_read_block(0) || !valid_catalog() || index >= sector_buffer[5]) return false;
    uint16_t off = ENTRY_BASE + (uint16_t)index * ENTRY_SIZE;
    uint32_t bytes=get32(off+20);
    if (bytes == 0 || bytes > 65532UL || (bytes & 3U)) return false;
    selected_start=get32(off+16);
    selected_bytes=(uint16_t)bytes;
    loaded_song_sector=0xFFFFFFFFUL;
    return true;
}
static bool read_song_event(uint16_t offset, uint8_t event[4]) {
    uint32_t sector=selected_start+(offset>>9);
    if (sector!=loaded_song_sector) {
        if (!sd_read_block(sector)) { sd_music_status=13; return false; }
        loaded_song_sector=sector;
    }
    uint16_t pos=offset&511U;
    for (uint8_t i=0;i<4;i++) event[i]=sector_buffer[pos+i];
    return true;
}
#endif
static void sd_spi_setup(void) {
    LATCbits.LATC2=1;
    TRISCbits.TRISC2=0; TRISCbits.TRISC3=0;
    TRISCbits.TRISC4=1; TRISCbits.TRISC5=0;
    SSPSTAT=0x40; SSPCON1=0x22;
}
#endif
