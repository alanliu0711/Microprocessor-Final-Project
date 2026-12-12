static uint16_t bt_crc(uint16_t crc,uint8_t byte) {
    crc^=(uint16_t)byte<<8;
    for(uint8_t i=0;i<8;i++) crc=(crc&0x8000U)?(uint16_t)((crc<<1)^0x1021U):(uint16_t)(crc<<1);
    return crc;
}
/* BT header after 'U': 16 byte zero-padded name, big-endian length and CRC16.
   A block is acknowledged only after writing it. Verify all blocks before
   committing the new catalog entry. Only accept an existing valid catalog. */
static bool bt_receive(void) {
    char name[16];
    uint8_t hdr[4],count;
    uint16_t off,length,remaining,expected,crc=0xffffU;
    uint32_t start,sector;
    bool padded=false;
    for(uint8_t i=0;i<16;i++) {
        uint8_t c;
        if(!bt_read(&c)) return false;
        if(!c) padded=true;
        else if(padded || c<32 || c>126) return false;
        name[i]=(char)c;
    }
    if(!name[0] || name[15]) return false;
    for(uint8_t i=0;i<4;i++) if(!bt_read(hdr+i)) return false;
    length=((uint16_t)hdr[0]<<8)|hdr[1];
    expected=((uint16_t)hdr[2]<<8)|hdr[3];
    if(length<8 || (length&3U) || !sd_catalog_count(&count) || count>=MAX_SONGS) return false;
    start=get32(8);
    if(((uint32_t)length+511U)/512U>sd_capacity_sectors-start) return false;
    for(uint8_t i=0;i<count;i++) {
        off=ENTRY_BASE+(uint16_t)i*ENTRY_SIZE;
        if(!memcmp(&sector_buffer[off],name,16)) return false;
    }
    bt_reply("READY\n");
    remaining=length;sector=start;
    while(remaining) {
        uint16_t n=remaining>512U?512U:remaining;
        for(uint16_t i=0;i<n;i++) if(!bt_read(&sector_buffer[i])) return false;
        for(uint16_t i=0;i<n;i+=4) {
            uint8_t *e=&sector_buffer[i];
            if(remaining==length && !i) {if(!game_valid_header(e)) return false;}
            else if(!game_valid_event(e) || ((e[2]>=0xfeU)!=(remaining-i==4U))) return false;
        }
        for(uint16_t i=n;i<512;i++) sector_buffer[i]=0xff;
        if(!sd_write_block(sector++)) return false;
        remaining-=n;bt_reply("ACK\n");
    }
    remaining=length;sector=start;
    while(remaining) {
        uint16_t n=remaining>512U?512U:remaining;
        if(!sd_read_block(sector++)) return false;
        for(uint16_t i=0;i<n;i++) crc=bt_crc(crc,sector_buffer[i]);
        remaining-=n;
    }
    if(crc!=expected || !sd_read_block(0) || !valid_catalog() || get32(8)!=start || sector_buffer[5]!=count) return false;
    off=ENTRY_BASE+(uint16_t)count*ENTRY_SIZE;
    memset(&sector_buffer[off],0,ENTRY_SIZE);
    memcpy(&sector_buffer[off],name,16);
    put32(off+16,start);put32(off+20,length);
    put32(8,sector);sector_buffer[5]=count+1;
    return sd_write_block(0) && sd_read_block(0) && valid_catalog() &&
           sector_buffer[5]==count+1 && get32(off+16)==start && get32(off+20)==length;
}

