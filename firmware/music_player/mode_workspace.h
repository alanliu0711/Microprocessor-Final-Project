#ifndef MODE_WORKSPACE_H
#define MODE_WORKSPACE_H
#include <stdint.h>

/* Included once in music_player.c. Game and Bluetooth are exclusive modes.
   UART RX is shut down before entering the game. Both modes initialize their
   own workspace before use. Microphone samples use a separate shared buffer. */
#define KARA_SLOTS 32U
static union {
    struct {
        uint16_t start[KARA_SLOTS];
        uint8_t note[KARA_SLOTS], x0[KARA_SLOTS], x1[KARA_SLOTS];
    } kara;
#if BLUETOOTH_ENABLE
    struct {
        uint32_t cached_start, session, start_sector, received, committed, total;
        uint16_t song_crc, running_crc, sector_crc, block_fill;
        uint8_t entry_count;
        char name[16];
    } bt;
#endif
} mode_workspace;
#endif
