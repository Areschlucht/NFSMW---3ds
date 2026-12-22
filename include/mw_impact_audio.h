#ifndef MW_IMPACT_AUDIO_H
#define MW_IMPACT_AUDIO_H
#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>

enum { MW_IMPACT_VOICES=13 };
typedef struct {
    ndspWaveBuf delay, sound;
    uint32_t serial;
    unsigned priority;
} MwImpactVoice;
typedef struct {
    unsigned char *data;
    int16_t *pcm;
    MwImpactVoice voice[MW_IMPACT_VOICES];
    uint32_t serial, seed;
    bool pending;
} MwImpactAudio;

/* Main thread only. Owner holds NDSP until close. Initialize to zero. */
bool mw_impact_open(MwImpactAudio *,const char *);
void mw_impact_silence(MwImpactAudio *);
void mw_impact_close(MwImpactAudio *);
bool mw_impact_play(MwImpactAudio *,unsigned event,float gain);
#endif
