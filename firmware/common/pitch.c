#include "core.h"
uint16_t pitch_hz10(const uint8_t *s) {
    uint16_t i, mean, sum=0, first=0, last=0, prev=0;
    uint16_t shortest=65535u, longest=0, period, crossing;
    uint8_t lo=255, hi=0, armed=0, crossings=0;
    for(i=0;i<SAMPLE_COUNT;i++) {
        sum+=s[i]; if(s[i]<lo) lo=s[i]; if(s[i]>hi) hi=s[i];
    }
    if ((uint8_t)(hi-lo)<AUDIO_MIN_AMPLITUDE ||
        lo<AUDIO_CLIP_LOW || hi>AUDIO_CLIP_HIGH) return 0;
    mean=sum/SAMPLE_COUNT;
    for(i=1;i<SAMPLE_COUNT;i++) {
        if(s[i]<mean-PITCH_CROSSING_HYSTERESIS) armed=1;
        if(armed && s[i]>=mean && s[i-1]<mean) {
            /* Q8 sample index, linearly interpolate rising midline crossing. */
            crossing=(uint16_t)((i-1u)*256u +
                ((uint16_t)(mean-s[i-1])*256u)/(s[i]-s[i-1]));
            if(!crossings) first=crossing;
            else {
                period=(uint16_t)(crossing-prev);
                if(period<shortest) shortest=period;
                if(period>longest) longest=period;
            }
            prev=crossing; last=crossing; crossings++; armed=0;
        }
    }
    if(crossings<PITCH_MIN_CROSSINGS ||
       (uint16_t)(longest-shortest)>longest/5u) return 0;
    period=(uint16_t)(last-first);
    if(!period) return 0;
    sum=(uint16_t)((AUDIO_SAMPLE_RATE_HZ*10UL*256UL*(crossings-1u)+period/2u)/period);
    /* A small margin allows direction hints just below/above the supported notes. */
    return sum>=PITCH_MIN_HZ10 && sum<=PITCH_MAX_HZ10 ? sum : 0;
}
