#ifndef MW_FENG_PLAYER_H
#define MW_FENG_PLAYER_H
#include "mw_feng_state.h"
enum { MW_FENG_PLAYER_MAX_TRACKS=8, MW_FENG_PLAYER_EVENTS_PENDING=-4 };
typedef struct { uint32_t first_delta[4];bool override_first,fast; } MwFengPlayerTrack;
typedef struct {
    uint32_t script_id,flags,hold_dirty_flags;
    int32_t time_units;
    uint32_t track_count;
    bool initialized;
    MwFengPlayerTrack tracks[MW_FENG_PLAYER_MAX_TRACKS];
} MwFengPlayer;
typedef struct { uint32_t script_id,event_id,target,time_units; } MwFengPlayerEvent;
typedef struct {
    MwFengPlayerEvent *data;
    size_t capacity,count;
} MwFengPlayerEvents;
/* Numeric playback for one original object. Integer delta is supplied by the
 * original 1200-units/second outer clock. Player/state are transactional.
 * Scratch may change on failure. INIT does not dispatch events. */
int mw_feng_player_initialize(MwFengPlayer *,const MwFengObject *,const MwFengKeyMath *,
    void *state,size_t bytes,MwFengStateScratch *);
/* Original SetScript semantics: selecting the current script without force
 * preserves its clock; otherwise clock0 and MoveTo/fast-cache setup. */
int mw_feng_player_select(MwFengPlayer *,const MwFengObject *,uint32_t id,bool force,
    const void *state,size_t bytes);
/* Events are returned in authored dispatch order, never silently dropped.
 * Missing/short event storage returns EVENTS_PENDING with events->count equal
 * to required records (if events exists), preserving player/state/event bytes.
 * On success caller must dispatch the returned original event destinations;
 * no sound/game/button/message callback is implemented here. */
int mw_feng_player_step(MwFengPlayer *,const MwFengObject *,int32_t delta_time_units,
    const MwFengKeyMath *,void *state,size_t bytes,MwFengStateScratch *,MwFengPlayerEvents *);
#endif
