#include "pitch_engine.h"

void pitch_begin_range(PitchEngine *p,uint16_t low,uint16_t high){
    p->hz=0; p->status=0; p->rate_shift=0;
    p->cumulative=p->sum=0; p->lag=1; p->index=0;
    p->left=p->center=256U;
    p->best_lag=0;
    p->best_left=p->best_center=p->best_right=256U;
    if(high-low<PITCH_MIN_AMPLITUDE){
        p->status=2;
    }else if(low<=PITCH_CLIP_LOW||high>=PITCH_CLIP_HIGH){
        p->status=3;
    }
}

#ifndef __XC8
void pitch_begin(PitchEngine *p,const uint8_t *audio){
    uint16_t i;
    uint8_t lo=255U,hi=0U;
    for(i=0;i<PITCH_SAMPLE_COUNT;++i){
        if(audio[i]<lo){ lo=audio[i]; }
        if(audio[i]>hi){ hi=audio[i]; }
    }
    if(lo<=1U||hi>=254U){
        pitch_begin_range(p,0U,1023U);
    }else{
        pitch_begin_range(p,(uint16_t)(384U+lo),(uint16_t)(384U+hi));
    }
}
#endif

bool pitch_step(PitchEngine *p,const uint8_t *audio){
    uint8_t work,a,b,d,lag,idx;
    uint32_t sum,mean,normalized;
    uint16_t left,center,right;
    if(p->status){ return true; }
    lag=p->lag; idx=p->index; sum=p->sum;
    for(work=0;work<PITCH_WORK_CHUNK&&idx<PITCH_COMPARE_COUNT;++work){
        a=audio[idx]; b=audio[(uint16_t)idx+lag];
        d=a>b?a-b:b-a;
        sum+=(uint16_t)d*d;
        ++idx;
    }
    if(idx<PITCH_COMPARE_COUNT){ p->index=idx; p->sum=sum; return false; }
    p->cumulative+=sum;
    mean=p->cumulative/lag;
    normalized=mean?(sum*256UL+mean/2U)/mean:256U;
    right=normalized>65535UL?65535U:(uint16_t)normalized;
    left=p->left; center=p->center;
    if(lag>(PITCH_MIN_LAG >> p->rate_shift)){
        if(center<PITCH_YIN_THRESHOLD){
            if(center<p->best_center){
                p->best_lag=(uint8_t)(lag-1U);
                p->best_left=left;
                p->best_center=center;
                p->best_right=right;
            }
        }else if(p->best_lag){
            goto finish;
        }
    }
    p->left=center; p->center=right;
    p->sum=0; p->index=0;
    if(lag<PITCH_MAX_LAG){
        p->lag=(uint8_t)(lag+1U);
        return false;
    }
finish:
    left=p->best_left; center=p->best_center; right=p->best_right;
    if(p->best_lag&&center<=left&&center<=right){
        int32_t curvature=(int32_t)left-2L*center+right;
        int32_t offset=curvature>0L?((int32_t)left-right)*128L/curvature:0L;
        uint16_t period=(uint16_t)((int32_t)p->best_lag*256L+offset);
        uint16_t hz=(uint16_t)(((PITCH_SAMPLE_RATE*256UL >> p->rate_shift)+period/2U)/period);
        if(hz >= (PITCH_MIN_HZ >> p->rate_shift) && hz <= (PITCH_MAX_HZ >> p->rate_shift)){
            p->hz=hz; p->status=1; return true;
        }
    }
    p->status=4;
    return true;
}
