#include "../firmware/common/core.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static void protocol_test(void) {
    Parser parser={0}; Packet p={CMD_PLAY,0xA5,72,500}, q;
    uint8_t data[FRAME_SIZE]; unsigned i;
    packet_encode(&p,data);
    assert(crc8((const uint8_t *)"123456789",9)==0xF4);
    {
        const uint8_t golden[]={0xA5,0x01,0x02,0x48,0xF4,0x01,0xDE};
        Packet known={CMD_PLAY,2,72,500};
        packet_encode(&known,data); assert(memcmp(data,golden,FRAME_SIZE)==0);
    }
    packet_encode(&p,data);
    assert(!packet_feed(&parser,0,0,&q));
    for(i=0;i<FRAME_SIZE;i++) assert(packet_feed(&parser,data[i],(uint16_t)i,&q)==(i==6));
    assert(q.seq==0xA5 && q.note==72 && q.ms==500);
    data[6]^=1;
    for(i=0;i<FRAME_SIZE;i++) assert(!packet_feed(&parser,data[i],(uint16_t)(10+i),&q));
    packet_encode(&p,data);
    for(i=0;i<FRAME_SIZE;i++) packet_feed(&parser,data[i],(uint16_t)(50+i),&q);
    assert(q.note==72 && q.ms==500);
    memset(&parser,0,sizeof(parser));
    packet_feed(&parser,0xA5,0,&q); packet_feed(&parser,1,1,&q);
    for(i=0;i<FRAME_SIZE;i++) assert(packet_feed(&parser,data[i],(uint16_t)(100+i),&q)==(i==6));
    puts("PASS protocol CRC, noise, payload SOF, corruption and partial-frame timeout");
}
static void pitch_test(void) {
    uint8_t samples[SAMPLE_COUNT]; unsigned note,phase,i; double worst=0;
    for(note=72;note<=96;note++) for(phase=0;phase<8;phase++) {
        double f=440.0*pow(2.0,((int)note-69)/12.0);
        uint16_t measured;
        for(i=0;i<SAMPLE_COUNT;i++) {
            double t=6.283185307179586*f*i/SAMPLE_HZ + phase*0.37;
            samples[i]=(uint8_t)(128 + 65*sin(t) + 8*sin(2*t) + ((int)(i%5)-2));
        }
        measured=pitch_hz10(samples);
        if(!measured) { printf("Rejected note %u phase %u\n",note,phase); assert(measured); }
        {
            double cents=fabs(1200*log((measured/10.0)/f)/log(2.0));
            if(cents>worst) worst=cents;
            assert(cents<20);
        }
    }
    memset(samples,128,sizeof(samples)); assert(pitch_hz10(samples)==0);
    for(i=0;i<SAMPLE_COUNT;i++) samples[i]=(uint8_t)(128+5*sin(i));
    assert(pitch_hz10(samples)==0);
    for(i=0;i<SAMPLE_COUNT;i++) samples[i]=i%2?255:0;
    assert(pitch_hz10(samples)==0);
    srand(7);
    for(i=0;i<SAMPLE_COUNT;i++) samples[i]=(uint8_t)(50+rand()%150);
    assert(pitch_hz10(samples)==0);
    printf("PASS pitch 200 synthetic windows C5..C7; worst %.2f cents; silence/weak/clipped/noise rejected\n",worst);
}
static Packet reply(Game *g) { Packet p=g->tx; p.type=MSG_DONE; return p; }
static void listening(Game *g, uint16_t time) {
    Packet p;
    game_step(g,time,1,0,0,0); assert(g->state==GAME_SYNC && g->send);
    p=reply(g); game_step(g,(uint16_t)(time+1),0,&p,0,0);
    assert(g->state==GAME_DEMO && g->send && g->tx.note==72);
    p=reply(g); p.seq--; game_step(g,(uint16_t)(time+100),0,&p,0,0);
    assert(g->state==GAME_DEMO);
    p=reply(g); p.ms++; game_step(g,(uint16_t)(time+101),0,&p,0,0);
    assert(g->state==GAME_DEMO); /* Correct sequence alone is not sufficient. */
    p=reply(g); p.note++; game_step(g,(uint16_t)(time+102),0,&p,0,0);
    assert(g->state==GAME_DEMO);
    p=reply(g); game_step(g,(uint16_t)(time+501),0,&p,0,0);
    assert(g->state==GAME_QUIET);
    game_step(g,(uint16_t)(time+750),0,0,1,5233); assert(g->state==GAME_QUIET);
    game_step(g,(uint16_t)(time+751),0,0,0,0); assert(g->state==GAME_LISTEN);
}
static void game_test(void) {
    static const SongNote tune[]={{72,500},{0,250},{74,500}};
    Game g; Packet p; unsigned i;
    game_init(&g,tune,3); listening(&g,0);
    game_step(&g,800,0,0,1,5000); assert(g.hint==TOO_LOW && !g.score);
    game_step(&g,832,0,0,1,5500); assert(g.hint==TOO_HIGH);
    for(i=0;i<4;i++) game_step(&g,(uint16_t)(864+i*32),0,0,1,5233);
    assert(g.state==GAME_LISTEN && !g.score);
    game_step(&g,1000,0,0,1,0); assert(g.matches==0);
    for(i=0;i<5;i++) game_step(&g,(uint16_t)(1032+i*32),0,0,1,5233);
    assert(g.state==GAME_FEEDBACK && g.score==10 && g.won);
    game_step(&g,1800,0,0,0,0); assert(g.state==GAME_DEMO && !g.tx.note);
    p=reply(&g); game_step(&g,2050,0,&p,0,0);
    game_step(&g,2300,0,0,0,0); assert(g.state==GAME_DEMO && g.tx.note==74);
    p=reply(&g); game_step(&g,2800,0,&p,0,0);
    game_step(&g,3050,0,0,0,0); assert(g.state==GAME_LISTEN);
    game_step(&g,6050,0,0,0,0); assert(g.state==GAME_FEEDBACK && !g.won);
    game_step(&g,6650,0,0,0,0); assert(g.state==GAME_FINISHED && g.score==10);
    game_step(&g,6700,1,0,0,0); assert(g.state==GAME_SYNC && !g.score);
    game_step(&g,7201,0,0,0,0); assert(g.state==GAME_FAULT && g.tx.type==CMD_STOP);
    game_init(&g,tune,3); listening(&g,64000); /* uint16 clock rollover */
    game_step(&g,1000,0,0,0,0); assert(g.state==GAME_LISTEN);
    game_step(&g,2500,0,0,0,0); assert(g.state==GAME_FEEDBACK);
    game_init(&g,tune,3); game_step(&g,0,1,0,0,0);
    p=reply(&g); game_step(&g,1,0,&p,0,0);
    game_step(&g,1502,0,0,0,0); assert(g.state==GAME_FAULT);
    puts("PASS game handshake, stale ACK, speaker guard, hints, stable scoring, rest, timeout, replay, clock rollover and lost DONE");
}
int main(void) { protocol_test(); pitch_test(); game_test(); return 0; }
