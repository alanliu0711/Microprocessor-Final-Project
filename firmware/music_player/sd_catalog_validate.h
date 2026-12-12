/* Shared by the firmware and host tests. Include after the SD buffer and get32. */
static bool valid_catalog(void) {
    if (sector_buffer[0]!='P'||sector_buffer[1]!='M'||sector_buffer[2]!='S'||sector_buffer[3]!='1'||
        sector_buffer[4]!=1||sector_buffer[5]>MAX_SONGS) return false;
    uint32_t next = get32(8);
    if (next < 1 || next > sd_capacity_sectors) return false;
    uint32_t previous_end = 1;
    for (uint8_t i=0; i<sector_buffer[5]; i++) {
        uint16_t off = ENTRY_BASE + (uint16_t)i * ENTRY_SIZE;
        uint32_t start = get32((uint16_t)(off+16));
        uint32_t bytes = get32((uint16_t)(off+20));
        if (bytes < 4UL || bytes > 65532UL || (bytes & 3UL) ||
            start < previous_end || start >= next) return false;
        uint32_t blocks = (bytes + 511UL) / 512UL;
        if (blocks > next - start) return false;
        previous_end = start + blocks;
    }
    return true;
}
