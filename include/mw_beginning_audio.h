#ifndef MW_BEGINNING_AUDIO_H
#define MW_BEGINNING_AUDIO_H
#include "mw_game_audio.h"
#include "mw_ginsu_audio.h"
#include "mw_engine_mix.h"
/* Cached original acceleration bank, selected by actual physical collection key.
 * This supplies the original Ginsu grain renderer, not complete HybridMotor
 * parity (deceleration crossfade, shift, distance and tyre controllers remain).
 * Initialize zero. Stable address while worker runs. Close BEFORE game audio. */
typedef struct {
    MwGameAudio *owner;
    MwGinsuAudio engine;
    MwEngineMix mix;
    uint32_t physical_key;
    bool active;
} MwBeginningAudio;
/* Scene/model loading only. Directory contains original bindings.ngb and *.ngi.
 * Failure silences the prior model rather than retaining the wrong engine. */
bool mw_beginning_audio_bind(MwBeginningAudio *,MwGameAudio *,const char *directory,uint32_t physical_key);
/* Actual EngineRacer RPM and applied throttle only; no speed-derived proxy.
 * Unknown RPM/disabled pauses the engine queue without freeing cached banks. */
bool mw_beginning_audio_input(MwBeginningAudio *,float actual_rpm,float applied_throttle,bool enabled);
void mw_beginning_audio_close(MwBeginningAudio *);
#endif
