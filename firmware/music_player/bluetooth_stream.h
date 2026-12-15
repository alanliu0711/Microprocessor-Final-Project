#ifndef BLUETOOTH_STREAM_H
#define BLUETOOTH_STREAM_H
#include <stdint.h>
#include <stdbool.h>

// Wire frame: A5 5A type length payload CRC16-CCITT(lo,hi).
// Stop-and-wait: the host sends one frame and waits for a response before
// sending another. START=1, DATA=2, END=3; response type=0x81.
#define BT_MAGIC0 0xA5U
#define BT_MAGIC1 0x5AU
#define BT_START 1U
#define BT_DATA 2U
#define BT_END 3U
#define BT_REPLY 0x81U
#define BT_BAD_START 5U
#define BT_BUSY 6U
#define BT_CATALOG_ERROR 7U
#define BT_NAME_CONFLICT 8U
#define BT_CATALOG_FULL 9U
#define BT_NO_SPACE 10U
#define BT_CHUNK 32U
#define BT_RX_RING 64U
#define BT_PREFETCH_BYTES 128U
#define BT_PREBUFFER_BYTES 4096U

#define BT_FRAME_SIZE 36U
#if BT_SHARE_AUDIO_BUFFER
#if BT_PREFETCH_BYTES + BT_RX_RING + BT_FRAME_SIZE > PITCH_SAMPLE_COUNT
#error Bluetooth buffers do not fit in audio_samples
#endif
/* RAM is tight with the game linked in. Bluetooth mode never runs together with
   microphone capture, so its buffers reuse the 256-byte audio_samples array. */
#define bt_cache audio_samples
#define bt_rx_ring ((volatile uint8_t *)(audio_samples + BT_PREFETCH_BYTES))
#define bt_frame (audio_samples + BT_PREFETCH_BYTES + BT_RX_RING)
#else
static volatile uint8_t bt_rx_ring[BT_RX_RING];
#endif
static volatile uint8_t bt_rx_head=0, bt_rx_tail=0, bt_rx_error=0;
static uint8_t bt_parse_state=0, bt_frame_type=0, bt_frame_len=0, bt_frame_pos=0;
#if !BT_SHARE_AUDIO_BUFFER
static uint8_t bt_frame[BT_FRAME_SIZE];
#endif
static uint16_t bt_frame_crc=0xFFFF, bt_frame_wire_crc=0;
#if !BT_SHARE_AUDIO_BUFFER
static uint8_t bt_cache[BT_PREFETCH_BYTES];
#endif
static bool bt_active=false, bt_done=false, bt_failed=false, bluetooth_playback=false;
/* Transfer metadata is only used while Bluetooth owns the shared workspace. */
#define bt_cached_start mode_workspace.bt.cached_start
#define bt_session mode_workspace.bt.session
#define bt_start_sector mode_workspace.bt.start_sector
#define bt_received mode_workspace.bt.received
#define bt_committed mode_workspace.bt.committed
#define bt_total mode_workspace.bt.total
#define bt_song_crc mode_workspace.bt.song_crc
#define bt_running_crc mode_workspace.bt.running_crc
#define bt_sector_crc mode_workspace.bt.sector_crc
#define bt_block_fill mode_workspace.bt.block_fill
#define bt_entry_count mode_workspace.bt.entry_count
#define bt_name mode_workspace.bt.name
// 1: the requested event has not been committed; 2: SD read failed.
static uint8_t bt_read_status=0;

static uint16_t bt_crc_byte(uint16_t crc,uint8_t value) {
    crc ^= (uint16_t)value << 8;
    for (uint8_t i=0;i<8;i++) crc=(crc&0x8000U)?(uint16_t)((crc<<1)^0x1021U):(uint16_t)(crc<<1);
    return crc;
}
static uint16_t bt_crc_block(void) {
    uint16_t crc=0xFFFF;
    for (uint16_t i=0;i<512;i++) crc=bt_crc_byte(crc,sector_buffer[i]);
    return crc;
}
static uint32_t bt_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
static uint16_t bt_u16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1]<<8); }
static void bt_put32(uint8_t *p,uint32_t value) {
    for(uint8_t i=0;i<4;i++) p[i]=(uint8_t)(value>>(8U*i));
}
static void bt_uart_byte(uint8_t value) {
    while (!PIR1bits.TXIF) { }
    TXREG=value;
}
static void bt_send_reply(uint8_t status) {
    uint8_t body[9];
    body[0]=status;
    bt_put32(body+1,bt_received);
    bt_put32(body+5,bt_committed);
    uint16_t crc=0xFFFF;
    bt_uart_byte(BT_MAGIC0); bt_uart_byte(BT_MAGIC1);
    bt_uart_byte(BT_REPLY); crc=bt_crc_byte(crc,BT_REPLY);
    bt_uart_byte(9); crc=bt_crc_byte(crc,9);
    for(uint8_t i=0;i<9;i++) { bt_uart_byte(body[i]); crc=bt_crc_byte(crc,body[i]); }
    bt_uart_byte((uint8_t)crc); bt_uart_byte((uint8_t)(crc>>8));
}
static void bt_uart_init(void) {
    bt_rx_head=bt_rx_tail=bt_rx_error=0;
    bt_parse_state=0;
    TRISCbits.TRISC6=1; TRISCbits.TRISC7=1;
    TXSTA=0x24; BAUDCONbits.BRG16=1;
    SPBRGH=3; SPBRG=64; // 9600 baud at Fosc=32 MHz, BRGH=1, BRG16=1.
    RCSTA=0x90;
    PIR1bits.RCIF=0;
    PIE1bits.RCIE=1;
}
static void bt_uart_off(void) {
    PIE1bits.RCIE=0;
    while(!TXSTAbits.TRMT) { }
    RCSTA=0;
    TXSTA=0;
}
static void bt_uart_irq(void) {
    if (RCSTAbits.OERR) {
        RCSTAbits.CREN=0; RCSTAbits.CREN=1;
        bt_rx_error=1;
    }
    while(PIR1bits.RCIF) {
        uint8_t bad=RCSTAbits.FERR;
        uint8_t value=RCREG;
        uint8_t next=(bt_rx_head+1U)&(BT_RX_RING-1U);
        if (bad || next==bt_rx_tail) bt_rx_error=1;
        else { bt_rx_ring[bt_rx_head]=value; bt_rx_head=next; }
    }
}
static bool bt_pop(uint8_t *value) {
    if (bt_rx_tail==bt_rx_head) return false;
    *value=bt_rx_ring[bt_rx_tail];
    bt_rx_tail=(bt_rx_tail+1U)&(BT_RX_RING-1U);
    return true;
}
static bool bt_valid_name(const uint8_t *name) {
    bool ended=false, seen=false;
    for(uint8_t i=0;i<16;i++) {
        uint8_t c=name[i];
        if (!c) { ended=true; continue; }
        if (ended) return false;
        if (!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||
              (c>='0'&&c<='9')||c=='-'||c=='_')) return false;
        seen=true;
    }
    return seen && ended;
}
static bool bt_catalog_has_name(const uint8_t *name,uint32_t length,uint16_t crc,bool *same,uint8_t *index) {
    *same=false;
    for(uint8_t i=0;i<sector_buffer[5];i++) {
        uint16_t off=ENTRY_BASE+(uint16_t)i*ENTRY_SIZE;
        bool equal=true;
        for(uint8_t j=0;j<16;j++) if(sector_buffer[off+j]!=name[j]) equal=false;
        if(equal) {
            *index=i;
            *same=(get32(off+20)==length &&
                   sector_buffer[off+24]==(uint8_t)crc &&
                   sector_buffer[off+25]==(uint8_t)(crc>>8));
            return true;
        }
    }
    return false;
}
static bool bt_verify_legacy_song(uint32_t start,uint32_t bytes,uint16_t expected_crc) {
    uint16_t crc=0xFFFF;
    uint32_t remaining=bytes;
    uint32_t sector=start;
    while (remaining) {
        if (!sd_read_block(sector++)) return false;
        uint16_t count=(remaining>512U)?512U:(uint16_t)remaining;
        for(uint16_t i=0;i<count;i++) crc=bt_crc_byte(crc,sector_buffer[i]);
        remaining-=count;
    }
    return crc==expected_crc;
}
static uint32_t bt_find_space(uint32_t sectors) {
    uint32_t candidate=1;
    for (uint8_t i=0; i<sector_buffer[5]; i++) {
        uint16_t off=ENTRY_BASE+(uint16_t)i*ENTRY_SIZE;
        uint32_t start=get32(off+16);
        if (start>=candidate && sectors<=start-candidate) return candidate;
        uint32_t bytes=get32(off+20);
        candidate=start+(bytes>>9)+((bytes&511UL)!=0);
    }
    if (candidate<=sd_capacity_sectors && sectors<=sd_capacity_sectors-candidate)
        return candidate;
    return 0;
}
static void bt_handle_start(uint8_t len,const uint8_t *payload) {
    if (len!=26) { bt_send_reply(BT_BAD_START); return; }
    uint32_t session=bt_u32(payload);
    uint32_t length=bt_u32(payload+4);
    uint16_t crc=bt_u16(payload+8);
    const uint8_t *name=payload+10;
    if (!session || length<8 || (length&3U) || !bt_valid_name(name)) {
        bt_send_reply(BT_BAD_START); return;
    }
    if (bt_active) {
        if (session==bt_session && length==bt_total && crc==bt_song_crc) {
            bool match=true;
            for(uint8_t i=0;i<16;i++) if(bt_name[i]!=(char)name[i]) match=false;
            bt_send_reply(match?(bt_done?1:0):BT_BUSY);
        } else bt_send_reply(BT_BUSY);
        return;
    }
    if (!sd_read_block(0) || !valid_catalog()) { bt_send_reply(BT_CATALOG_ERROR); return; }
    bool same;
    uint8_t existing_index=0;
    if (bt_catalog_has_name(name,length,crc,&same,&existing_index)) {
        uint16_t off=ENTRY_BASE+(uint16_t)existing_index*ENTRY_SIZE;
        uint32_t existing_start=get32(off+16);
        if (!same && get32(off+20)==length &&
            sector_buffer[off+24]==0 && sector_buffer[off+25]==0)
            same=bt_verify_legacy_song(existing_start,length,crc);
        if (same) {
            bt_session=session; bt_total=length; bt_song_crc=crc;
            bt_start_sector=existing_start;
            bt_received=bt_committed=length;
            for(uint8_t i=0;i<16;i++) bt_name[i]=(char)name[i];
            bt_active=bt_done=true;
            bt_cached_start=0xFFFFFFFFUL;
            bt_send_reply(1);
        } else bt_send_reply(BT_NAME_CONFLICT);
        return;
    }
    if (sector_buffer[5]>=MAX_SONGS) { bt_send_reply(BT_CATALOG_FULL); return; }
    uint32_t sectors=(length>>9)+((length&511UL)!=0);
    uint32_t start=bt_find_space(sectors);
    if (!start) { bt_send_reply(BT_NO_SPACE); return; }
    bt_session=session; bt_total=length; bt_song_crc=crc;
    bt_start_sector=start; bt_entry_count=sector_buffer[5];
    for(uint8_t i=0;i<16;i++) bt_name[i]=(char)name[i];
    bt_received=bt_committed=0; bt_block_fill=0;
    bt_running_crc=bt_sector_crc=0xFFFF;
    bt_cached_start=0xFFFFFFFFUL;
    bt_active=true; bt_done=false; bt_failed=false;
    bt_send_reply(0);
}
static bool bt_flush_sector(bool final_block) {
    uint16_t logical=bt_block_fill;
    for(uint16_t i=logical;i<512;i++) sector_buffer[i]=0xFF;
    uint16_t checksum=bt_crc_block();
    uint32_t sector=bt_start_sector+(bt_committed>>9);
    if (!sd_write_block(sector) || !sd_read_block(sector) || bt_crc_block()!=checksum) {
        bt_received=bt_committed;
        bt_running_crc=bt_sector_crc;
        bt_block_fill=0;
        return false;
    }
    bt_committed+=(final_block?logical:512U);
    bt_block_fill=0;
    bt_sector_crc=bt_running_crc;
    return true;
}
static bool bt_verify_stored_song(void) {
    uint16_t crc=0xFFFFU;
    uint32_t remaining=bt_total;
    uint32_t sector=bt_start_sector;
    while (remaining) {
        if (!sd_read_block(sector++)) return false;
        uint16_t count=(remaining>512UL)?512U:(uint16_t)remaining;
        for (uint16_t i=0;i<count;i++) crc=bt_crc_byte(crc,sector_buffer[i]);
        remaining-=count;
    }
    return crc==bt_song_crc;
}
static void bt_handle_data(uint8_t len,const uint8_t *payload) {
    if (!bt_active || bt_done || len<5 || len>36) { bt_send_reply(2); return; }
    uint32_t offset=bt_u32(payload);
    uint8_t count=len-4;
    if (offset<bt_received && offset+count<=bt_received) { bt_send_reply(0); return; }
    if (offset!=bt_received || bt_received+count>bt_total || bt_block_fill+count>512U) { bt_send_reply(3); return; }
    for(uint8_t i=0;i<count;i++) {
        uint8_t value=payload[4+i];
        sector_buffer[bt_block_fill++]=value;
        bt_running_crc=bt_crc_byte(bt_running_crc,value);
    }
    bt_received+=count;
    if (bt_block_fill==512 && !bt_flush_sector(false)) { bt_send_reply(3); return; }
    bt_send_reply(0);
}
static bool bt_commit_catalog(void) {
    if (!sd_read_block(0) || !valid_catalog() || sector_buffer[5]!=bt_entry_count ||
        bt_find_space((bt_total>>9)+((bt_total&511UL)!=0))!=bt_start_sector) return false;
    uint8_t insert=0;
    while (insert<bt_entry_count &&
           get32(ENTRY_BASE+(uint16_t)insert*ENTRY_SIZE+16)<bt_start_sector) insert++;
    for (uint8_t i=bt_entry_count; i>insert; i--) {
        uint16_t dst=ENTRY_BASE+(uint16_t)i*ENTRY_SIZE;
        uint16_t src=dst-ENTRY_SIZE;
        for (uint8_t j=0; j<ENTRY_SIZE; j++) sector_buffer[dst+j]=sector_buffer[src+j];
    }
    uint16_t off=ENTRY_BASE+(uint16_t)insert*ENTRY_SIZE;
    for(uint8_t i=0;i<ENTRY_SIZE;i++) sector_buffer[off+i]=0;
    for(uint8_t i=0;i<16;i++) sector_buffer[off+i]=(uint8_t)bt_name[i];
    put32(off+16,bt_start_sector);
    put32(off+20,bt_total);
    sector_buffer[off+24]=(uint8_t)bt_song_crc;
    sector_buffer[off+25]=(uint8_t)(bt_song_crc>>8);
    sector_buffer[5]=bt_entry_count+1;
    uint32_t end=bt_start_sector+(bt_total>>9)+((bt_total&511UL)!=0);
    if (end>get32(8)) put32(8,end);
    uint16_t checksum=bt_crc_block();
    if (!sd_write_block(0) || !sd_read_block(0)) return false;
    return valid_catalog() && bt_crc_block()==checksum;
}
static void bt_handle_end(uint8_t len,const uint8_t *payload) {
    if (!bt_active || len!=4 || bt_u32(payload)!=bt_session) { bt_send_reply(2); return; }
    if (bt_done) { bt_send_reply(1); return; }
    if (bt_received!=bt_total || bt_running_crc!=bt_song_crc) { bt_send_reply(3); return; }
    if (bt_block_fill && !bt_flush_sector(true)) { bt_send_reply(3); return; }
    if (!bt_verify_stored_song() && !bt_verify_stored_song()) {
        bt_received=bt_committed=0;
        bt_block_fill=0;
        bt_running_crc=bt_sector_crc=0xFFFFU;
        bt_cached_start=0xFFFFFFFFUL;
        bt_send_reply(3);
        return;
    }
    if (!bt_commit_catalog()) { bt_failed=true; bt_send_reply(2); return; }
    bt_done=true;
    bt_send_reply(1);
}
static void bt_handle_frame(void) {
    if (bt_frame_type==BT_START) bt_handle_start(bt_frame_len,bt_frame);
    else if (bt_frame_type==BT_DATA) bt_handle_data(bt_frame_len,bt_frame);
    else if (bt_frame_type==BT_END) bt_handle_end(bt_frame_len,bt_frame);
    else bt_send_reply(2);
}
static void bt_service(void) {
    if (bt_rx_error) {
        bt_rx_error=0;
        bt_rx_tail=bt_rx_head;
        bt_parse_state=0;
        bt_send_reply(3);
    }
    uint8_t value;
    while(bt_pop(&value)) {
        switch(bt_parse_state) {
        case 0: if(value==BT_MAGIC0) bt_parse_state=1; break;
        case 1: bt_parse_state=(value==BT_MAGIC1)?2:(value==BT_MAGIC0?1:0); break;
        case 2: bt_frame_type=value; bt_frame_crc=bt_crc_byte(0xFFFF,value); bt_parse_state=3; break;
        case 3:
            bt_frame_len=value; bt_frame_crc=bt_crc_byte(bt_frame_crc,value);
            bt_frame_pos=0;
            bt_parse_state=(value<=BT_FRAME_SIZE)?(value?4:5):0;
            break;
        case 4:
            bt_frame[bt_frame_pos++]=value;
            bt_frame_crc=bt_crc_byte(bt_frame_crc,value);
            if(bt_frame_pos==bt_frame_len) bt_parse_state=5;
            break;
        case 5: bt_frame_wire_crc=value; bt_parse_state=6; break;
        case 6:
            bt_frame_wire_crc |= (uint16_t)value<<8;
            bt_parse_state=0;
            if(bt_frame_wire_crc==bt_frame_crc) bt_handle_frame();
            else bt_send_reply(3);
            break;
        default: bt_parse_state=0;
        }
    }
}
// Read a 128-byte aligned window without disturbing the incoming SD write buffer.
static bool bt_read_window(uint32_t byte_offset) {
    uint32_t aligned=byte_offset & ~(uint32_t)(BT_PREFETCH_BYTES-1U);
    if (aligned==bt_cached_start) return true;
    if (aligned>=bt_committed) { bt_read_status=1; return false; }
    uint32_t sector=bt_start_sector+(aligned>>9);
    uint16_t first=(uint16_t)(aligned&511U);
    for(uint8_t attempt=0;attempt<3;attempt++) {
        sd_deselect();
        LATCbits.LATC2=0;
        if(sd_command(17,card_address(sector),0x01)!=0) continue;
        uint8_t token=0xFF;
        for(uint16_t i=0;i<10000;i++) {
            token=spi_transfer(0xFF);
            if(token!=0xFF) break;
        }
        if(token!=0xFE) continue;
        for(uint16_t i=0;i<512;i++) {
            uint8_t value=spi_transfer(0xFF);
            if(i>=first && i<first+BT_PREFETCH_BYTES) bt_cache[i-first]=value;
        }
        spi_transfer(0xFF); spi_transfer(0xFF); sd_deselect();
        bt_cached_start=aligned;
        bt_read_status=0;
        return true;
    }
    sd_deselect(); bt_read_status=2; return false;
}
static bool bt_read_event(uint32_t offset,uint8_t event[4]) {
    if (offset+4UL>bt_committed) { bt_read_status=1; return false; }
    if (!bt_read_window(offset)) return false;
    uint8_t pos=(uint8_t)(offset&(BT_PREFETCH_BYTES-1U));
    for(uint8_t i=0;i<4;i++) event[i]=bt_cache[pos+i];
    return true;
}
#endif
