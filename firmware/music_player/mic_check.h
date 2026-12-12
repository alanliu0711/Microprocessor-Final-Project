#ifndef MIC_CHECK_H
#define MIC_CHECK_H
/* MIC CHECK mode: live microphone / pitch diagnostics for the MAX4466 on RA0.
   Included by music_player.c after game_runtime.h.
   Screen (refreshed every 200 ms, values held over that window):
     big Hz, nearest note name and cents off, a level bar showing the ADC
     min..max span (0..255, centre tick at 128), MIN/MAX/MID/P-P numbers,
     and a status line that names the likely wiring problem.
   TM1637 shows the Hz. RB2 or RC0 returns to the menu. */

#define MIC_BAR_X 4U
#define MIC_BAR_Y 104U
#define MIC_BAR_W 120U
#define MIC_BAR_H 10U
#define MIC_REFRESH_TICKS 10U /* x 20 ms */
#define MIC_NO_ADC_TICKS 10U  /* No buffer in 200 ms means the ADC is not running. */

static uint8_t mic_bar_px(uint16_t v){ return (uint8_t)(((uint16_t)(v>>2)*MIC_BAR_W)>>8); }

/* Nearest equal-tempered note over the full range and its offset in cents. */
static uint8_t mic_nearest_note(uint16_t hz, int8_t *cents) {
    uint8_t best=0, n;
    uint16_t best_diff=0xFFFFU;
    for (n=36U; n<=104U; ++n) {
        uint16_t ref=game_note_hz(n), d=(hz>ref)?(uint16_t)(hz-ref):(uint16_t)(ref-hz);
        if (d<best_diff) { best_diff=d; best=n; }
    }
    if (best) {
        int32_t ref=(int32_t)game_note_hz(best);
        int32_t c=((int32_t)hz-ref)*1731L/ref;   /* 1200/ln2: fine for under a semitone. */
        if (c>50) c=50;
        if (c<-50) c=-50;
        *cents=(int8_t)c;
    }
    return best;
}

static void mic_bar(uint16_t low,uint16_t high,bool clip){
    uint8_t a=mic_bar_px(low),b=mic_bar_px(high);
    if(b<=a){ b=(uint8_t)(a+1U); }
    if(b>MIC_BAR_W){ b=MIC_BAR_W; }
    if(a){ tft_fill_rect(MIC_BAR_X,MIC_BAR_Y,a,MIC_BAR_H,0x2104U); }
    tft_fill_rect((uint8_t)(MIC_BAR_X+a),MIC_BAR_Y,(uint8_t)(b-a),MIC_BAR_H,clip?RED:GREEN);
    if(b<MIC_BAR_W){ tft_fill_rect((uint8_t)(MIC_BAR_X+b),MIC_BAR_Y,(uint8_t)(MIC_BAR_W-b),MIC_BAR_H,0x2104U); }
    tft_fill_rect((uint8_t)(MIC_BAR_X+MIC_BAR_W/2U),(uint8_t)(MIC_BAR_Y+MIC_BAR_H),1,3,WHITE);
}

static void mic_screen(void){
    tft_fill(BLACK);
    tft_text(4,3,"MIC CHECK",CYAN,BLACK,2);
    tft_text(4,22,"MAX4466 OUT -> RA0",WHITE,BLACK,1);
    tft_text(106,46,"HZ",WHITE,BLACK,1);
    tft_text(4,93,"0",WHITE,BLACK,1);
    tft_text(55,93,"512",WHITE,BLACK,1);
    tft_text(100,93,"1023",WHITE,BLACK,1);
    tft_text(4,148,"RB2/RC0 BACK",YELLOW,BLACK,1);
}

static void mic_show(uint16_t hz,uint16_t low,uint16_t high,uint8_t status,bool adc_ok){
    char text[12],num[6];
    uint16_t mid=(uint16_t)((low+high)/2U),pp=(uint16_t)(high-low);
    const char *msg; uint16_t color;
    game_number(num,hz); tft_text(4,38,num,hz?WHITE:0x7BEFU,BLACK,3);
    if(hz){
        int8_t cents=0;
        uint8_t note=mic_nearest_note(hz,&cents),c=(uint8_t)(cents<0?-cents:cents);
        game_note_name(note,text); tft_text(4,66,text,YELLOW,BLACK,2);
        num[0]=(char)(cents<0?'-':'+'); num[1]=(char)('0'+c/10U); num[2]=(char)('0'+c%10U); num[3]='C'; num[4]=0;
        tft_text(100,70,num,(c<=15U)?GREEN:YELLOW,BLACK,1);
    }else{
        tft_fill_rect(4,66,124,16,BLACK);
    }
    mic_bar(low,high,status==3U);
    tft_text(4,118,"MIN",WHITE,BLACK,1); game_number(num,low);  tft_text(26,118,num+1,WHITE,BLACK,1);
    tft_text(66,118,"MAX",WHITE,BLACK,1); game_number(num,high); tft_text(88,118,num+1,WHITE,BLACK,1);
    tft_text(4,127,"MID",WHITE,BLACK,1); game_number(num,mid);  tft_text(26,127,num+1,WHITE,BLACK,1);
    tft_text(66,127,"P-P",WHITE,BLACK,1); game_number(num,pp);  tft_text(88,127,num+1,WHITE,BLACK,1);
    if(!adc_ok){ msg="NO ADC DATA        "; color=RED; }
    else if(status==1U){ msg="PITCH OK           "; color=GREEN; }
    else if(status==3U){ msg="CLIP: TURN GAIN DN "; color=RED; }
    else if(status==4U){ msg="NO CLEAR PITCH     "; color=YELLOW; }
    else if(mid<80U){ msg="OUT 0V: CHECK VCC  "; color=RED; }
    else if(mid>940U){ msg="OUT 5V: CHECK GND  "; color=RED; }
    else if(mid<360U||mid>664U){ msg="MID FAR FROM 512   "; color=YELLOW; }
    else{ msg="QUIET: BLOW NOW    "; color=WHITE; }
    tft_text(4,137,msg,color,BLACK,1);
    game_score_write(hz);
}

static void mic_check(void){
    PitchEngine p;
    uint8_t ticks=0,idle=0,status=2U;
    uint16_t low=1023U,high=0U,hz=0;
    bool any=false;
    mic_screen();
    menu_reset_buttons();
    audio_start();
    for(;;){
        if(menu_event()&0x0CU){ break; }
        if(audio_ready){
            idle=0;
            if(audio_finish()){
                audio_start();
            }else{
                uint16_t cur_low=audio_low,cur_high=audio_high;
                pitch_begin_range(&p,cur_low,cur_high);
                while(!pitch_step(&p,audio_samples)){}
                audio_start();
                any=true;
                if(cur_low<low){ low=cur_low; }
                if(cur_high>high){ high=cur_high; }
                if(p.status==1U){ hz=p.hz; }
                if(status!=3U&&(p.status==3U||p.status==1U||(p.status==4U&&status!=1U))){ status=p.status; }
            }
        }else if(idle<MIC_NO_ADC_TICKS){ ++idle; }
        if(++ticks>=MIC_REFRESH_TICKS){
            ticks=0;
            if(!any){ low=0; high=0; }
            mic_show(hz,low,high,status,idle<MIC_NO_ADC_TICKS);
            low=1023U; high=0U; status=2U; hz=0; any=false;
        }
    }
    audio_stop();
    game_score_write(0);
    menu_reset_buttons();
}
#endif
