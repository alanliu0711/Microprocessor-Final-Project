#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game_core.h"
#include "pitch_engine.h"

static unsigned checks;
#define CHECK(x) do { ++checks; if (!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); return 1; } } while(0)
static uint16_t estimate(uint8_t *samples, uint8_t *status) {
    PitchEngine p;
    unsigned steps=0;
    pitch_begin(&p,samples);
    while(!pitch_step(&p,samples)) { assert(++steps<2000); }
    *status=p.status;
    return p.hz;
}
static void sine(uint8_t *data,double frequency,double phase,unsigned amplitude) {
    unsigned i;
    for(i=0;i<PITCH_SAMPLE_COUNT;i++)
        data[i]=(uint8_t)(128.0+(double)amplitude*sin(6.283185307179586*frequency*i/PITCH_SAMPLE_RATE+phase));
}

int main(void) {
    GameState g;
    uint8_t notes[5]={60,64,67,0,0},status,data[PITCH_SAMPLE_COUNT];
    uint16_t hz,generation;
    unsigned t,i,phase;
    double max_error=0;
    const double frequencies[]={127,130.81,146.83,196,261.63,329.63,440,523.25,659.25,880,1046.50,1318.51,1760,2093,2300};
    uint8_t packet[4]={0x48,0x44,0xFD,5};
    CHECK(game_valid_header(packet));
    packet[3]=6;CHECK(!game_valid_header(packet));
    packet[3]=0;CHECK(!game_valid_header(packet));
    packet[0]=255;packet[1]=255;packet[2]=5;packet[3]=127;
    CHECK(game_valid_event(packet));
    CHECK(game_event_delay(packet)==65535UL*GAME_TEMPO_PERCENT/100U);
    packet[3]=128;CHECK(!game_valid_event(packet));
    packet[2]=6;packet[3]=60;CHECK(!game_valid_event(packet));
    packet[2]=0xFD;CHECK(!game_valid_event(packet));
    packet[2]=0xFE;CHECK(game_valid_event(packet));
    CHECK(game_highest_note(notes,0)==67);
    notes[1]=0;
    CHECK(game_highest_note(notes,0)==67);
    memset(notes,0,sizeof(notes)); CHECK(game_highest_note(notes,0)==0);
    notes[0]=48;notes[1]=64;notes[2]=67;CHECK(game_highest_note(notes,0)==67);
    CHECK(game_fold_note(0,GAME_HIGH_LOW_NOTE)==0);
    {
        char name[GAME_NOTE_NAME_LEN+1U];
        game_note_name(72,name); CHECK(!strcmp(name,"C5 DO   "));
        game_note_name(80,name); CHECK(!strcmp(name,"G#5 SOL#"));
        game_note_name(83,name); CHECK(!strcmp(name,"B5 SI   "));
        game_note_name(0,name);  CHECK(!strcmp(name,"        "));
        game_note_name(11,name); CHECK(!strcmp(name,"        "));
        game_note_name(12,name); CHECK(!strcmp(name,"C0 DO   "));
        for (i=1;i<120;++i) { game_note_name((uint8_t)i,name); CHECK(strlen(name)==GAME_NOTE_NAME_LEN); }
        CHECK(game_hz_to_note(0)==0);
        CHECK(game_hz_to_note(523)==72 && game_hz_to_note(440)==69 && game_hz_to_note(988)==83);
        CHECK(game_hz_to_note(540)==73 && game_hz_to_note(530)==72); /* nearest semitone */
        for (i=60;i<=96;++i) CHECK(game_hz_to_note(game_note_hz((uint8_t)i))==i);
        CHECK(game_grade(0,0)=='-');
        CHECK(game_grade(90,10)=='S' && game_grade(89,10)=='A' && game_grade(75,10)=='A');
        CHECK(game_grade(60,10)=='B' && game_grade(40,10)=='C' && game_grade(39,10)=='D');
        CHECK(game_grade(9999,2000)=='S');
    }
    for (i=1;i<128;++i) {
        uint8_t r=game_fold_note((uint8_t)i,GAME_HIGH_LOW_NOTE);
        CHECK((unsigned)r>=GAME_HIGH_LOW_NOTE && (unsigned)r<=GAME_HIGH_LOW_NOTE+GAME_RANGE_SPAN && (unsigned)(r%12)==i%12);
        r=game_fold_note((uint8_t)i,GAME_LOW_LOW_NOTE);
        CHECK((unsigned)r>=GAME_LOW_LOW_NOTE && (unsigned)r<=GAME_LOW_LOW_NOTE+GAME_RANGE_SPAN && (unsigned)(r%12)==i%12);
    }
    CHECK(game_effective_note(57,0)==69);
    CHECK(game_effective_note(0,12)==0);
    CHECK(game_effective_note(127,12)==107);
    CHECK(game_effective_note(60,-12)==60);
    CHECK(game_effective_note(1,-24)==61);
    CHECK(game_note_hz(69)==440);CHECK(game_note_hz(60)==262);
    CHECK(game_note_hz(81)==880);CHECK(game_note_hz(0)==0);

    CHECK(game_pitch_lane_half_steps(1)==0);
    CHECK(game_pitch_lane_half_steps(440)==2U*(69U-GAME_LANE_LOW_NOTE));
    CHECK(game_pitch_lane_half_steps(880)==2U*(81U-GAME_LANE_LOW_NOTE));
    CHECK(game_pitch_lane_half_steps(4000)==2U*(GAME_LANE_HIGH_NOTE-GAME_LANE_LOW_NOTE));
    CHECK(game_pitch_lane_half_steps(452)==2U*(69U-GAME_LANE_LOW_NOTE)+1U);
    for (unsigned n=GAME_LANE_LOW_NOTE; n<=GAME_LANE_HIGH_NOTE; ++n) {
        CHECK(game_pitch_lane_half_steps(game_note_hz((uint8_t)n))==2U*(n-GAME_LANE_LOW_NOTE));
    }

    game_reset(&g); game_target(&g,69,0);
    for (t=20;t<=980;t+=20) game_observe(&g,440,t,g.generation);
    game_finish(&g,1000);
    CHECK(g.score==10);
    game_reset(&g); game_target(&g,69,0);
    for (t=20;t<=500;t+=20) game_observe(&g,440,t,g.generation);
    game_observe(&g,0,520,g.generation);
    game_finish(&g,1000);
    CHECK(g.score==5);

    game_reset(&g); game_target(&g,69,0);
    for(t=20;t<=1000;t+=20) game_observe(&g,440,t,g.generation);
    game_finish(&g,1000);
    CHECK(g.score==10 && g.targets==1 && g.passed==1);
    game_finish(&g,1100);CHECK(g.score==10 && g.targets==1);

    game_reset(&g);game_target(&g,69,0);
    for(t=20;t<=1000;t+=20) game_observe(&g,0,t,g.generation);
    game_finish(&g,1000);CHECK(g.score==0 && g.targets==1);
    game_reset(&g);game_target(&g,69,0);
    for(t=20;t<=1000;t+=20) game_observe(&g,880,t,g.generation);
    game_finish(&g,1000);CHECK(g.score==0);

    game_reset(&g);game_target(&g,69,0);
    game_observe(&g,440,100,g.generation);
    game_finish(&g,1000);CHECK(g.score==0); /* One lucky frame is insufficient. */
    game_reset(&g);game_target(&g,69,0);
    for(t=20;t<160;t+=20) game_observe(&g,440,t,g.generation);
    game_target(&g,72,160);CHECK(g.targets==0 && g.score==0);
    generation=g.generation;
    game_target(&g,74,200);
    game_observe(&g,587,400,generation);CHECK(g.hits==0);
    game_observe(&g,587,100,g.generation);CHECK(g.hits==0);
    game_observe(&g,587,5000,g.generation);CHECK(g.credit_ms<=GAME_MAX_CREDIT_MS);

    game_reset(&g);game_target(&g,69,0);
    game_observe(&g,426,100,g.generation);CHECK(g.feedback==-1);
    game_observe(&g,454,120,g.generation);CHECK(g.feedback==1);
    game_observe(&g,440,140,g.generation);CHECK(g.feedback==0);
    game_target(&g,100,1000);CHECK(g.target_hz==0); /* Outside microphone range. */
    game_reset(&g);game_target(&g,69,0);g.score=9998;
    for(t=20;t<=1000;t+=20) game_observe(&g,440,t,g.generation);
    game_finish(&g,1000);CHECK(g.score==9999);
    /* Rests close a target; a later repetition is a separate target. */
    game_reset(&g);game_target(&g,69,0);
    for(t=20;t<=400;t+=20) game_observe(&g,440,t,g.generation);
    game_target(&g,0,400);game_target(&g,69,600);
    for(t=620;t<=1000;t+=20) game_observe(&g,440,t,g.generation);
    game_finish(&g,1000);CHECK(g.targets==2 && g.score==20);

    memset(data,128,sizeof(data));CHECK(estimate(data,&status)==0 && status==2);
    sine(data,440,0,2);CHECK(estimate(data,&status)==0 && status==2);
    sine(data,440,0,127);CHECK(estimate(data,&status)==0 && status==3);
    for(i=0;i<sizeof(frequencies)/sizeof(frequencies[0]);i++) {
        for(phase=0;phase<8;phase++) {
            double error;
            sine(data,frequencies[i],phase*0.37,60);
            hz=estimate(data,&status);
            error=fabs((double)hz/frequencies[i]-1.0);
            if(error>max_error) max_error=error;
            if(status!=1 || error>0.025) fprintf(stderr,"pitch %.2f phase %u -> %u status %u\n",frequencies[i],phase,hz,status);
            CHECK(status==1 && error<0.025);
        }
    }
    /* Recorder-like harmonics, with a stronger fundamental. */
    for(i=0;i<PITCH_SAMPLE_COUNT;i++) {
        double a=6.283185307179586*523.25*i/PITCH_SAMPLE_RATE;
        data[i]=(uint8_t)(128+40*sin(a)+20*sin(2*a)+8*sin(3*a));
    }
    hz=estimate(data,&status);CHECK(status==1 && hz>=515 && hz<=532);
    printf("PASS %u checks; synthetic sine worst error %.3f%% (not a hardware measurement)\n",checks,max_error*100);
    return 0;
}
