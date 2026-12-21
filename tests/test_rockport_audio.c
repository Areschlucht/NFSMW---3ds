/* Host test of device ownership and game state transitions. */
#include "rockport_audio.h"
#include "mw_story_audio.h"
#include "mw_beginning_audio.h"
#include <assert.h>
#include <string.h>

static float levels[2];
void ndspChnSetMix(int channel, const float *mix)
{
    assert(channel >= 0 && channel < 2 && mix[0] == mix[1]);
    levels[channel] = mix[0];
}
static int starts, effects, binds;
static bool speech, engine, paused, fail_call, enabled;
static const MwMovieAudio *device;

bool mw_game_audio_start(MwGameAudio *a, const char *path)
{
    assert(!device && strstr(path,"music/mw_music_"));
    a->stream.ndsp_ready = true;
    device = &a->stream;
    starts++;
    return a->active = true;
}
static unsigned changes;
bool mw_game_audio_change_music(MwGameAudio *a, const char *path)
{
    assert(a->active && !speech && device == &a->stream);
    if (!changes) assert(strstr(path, "mw_music_002.nag"));
    ++changes;
    return true;
}
void mw_game_audio_stop(MwGameAudio *a)
{
    assert(!speech && !engine);
    device = NULL;
    a->active = false;
}
bool mw_game_audio_finished(MwGameAudio *a) { return false; }
bool mw_game_audio_update(MwGameAudio *a) { return a->active; }
bool mw_game_audio_muted(const MwGameAudio *a) { return false; }
bool mw_game_audio_issued(const MwGameAudio *a) { return a->active; }
bool mw_game_audio_load_effect(MwGameAudio *a,unsigned slot,const char *path)
{
    assert(a->active && slot < 5 && path);
    effects++;
    return true;
}
bool mw_game_audio_effect(MwGameAudio *a,unsigned slot,float gain) { return a->active; }

bool mw_beginning_audio_bind(MwBeginningAudio *a,MwGameAudio *owner,const char *dir,uint32_t key)
{
    assert(device == &owner->stream && key == 11);
    binds++;
    return engine = a->active = true;
}
bool mw_beginning_audio_input(MwBeginningAudio *a,float rpm,float load,bool active)
{
    enabled = active;
    return a->active;
}
void mw_beginning_audio_close(MwBeginningAudio *a)
{
    assert(!speech);
    engine = a->active = false;
}

bool mw_story_audio_start_shared(MwStoryAudio *a,const char *path,int id,const MwMovieAudio *owner)
{
    assert(device && device == owner && id == 10);
    return speech = a->active = true;
}
void mw_story_audio_stop(MwStoryAudio *a) { speech = a->active = false; }
bool mw_story_audio_update(MwStoryAudio *a) { return !fail_call; }
bool mw_story_audio_finished(MwStoryAudio *a) { return false; }
bool mw_story_audio_issued_playback(const MwStoryAudio *a) { return a->active; }
void mw_story_audio_pause(MwStoryAudio *a,bool pause) { paused = pause; }

int main(void)
{
    RockportAudioFrame drive = {.driving=true, .player_ready=true, .vehicle=11};
    RockportAudioFrame menu = {0};
    rockport_audio_levels(5, 0);
    rockport_audio_update(menu);
    rockport_audio_update((RockportAudioFrame){.cinematic=true});
    assert(starts == 1 && changes == 1 && !enabled);
    rockport_audio_update(drive);
    rockport_audio_update(drive);
    assert(starts == 1 && changes == 1 && effects == 5 && binds == 1 && enabled);
    RockportAudioFrame overlay = {.driving_overlay=true, .skip=true};
    rockport_audio_update(overlay);
    assert(!enabled && changes == 1 && paused);
    rockport_audio_update(drive);
    assert(enabled && changes == 1 && binds == 1);
    assert(levels[0] == .5f && levels[1] == 0);
    rockport_audio_levels(0, 10);
    assert(levels[0] == 0 && levels[1] == 1);
    assert(rockport_call_begin());
    rockport_audio_update(menu);
    assert(paused && speech && starts == 1 && changes == 1 && !enabled);
    assert(rockport_audio_update(drive) == AUDIO_CALL_PLAYING && !paused);
    fail_call = true;
    assert(rockport_audio_update(drive) == AUDIO_CALL_FAILED && !speech);
    drive.skip = true;
    rockport_audio_update(drive);
    assert(starts == 1 && changes == 2 && effects == 5 && binds == 1 && enabled);
    drive.skip = false;
    assert(rockport_call_begin());
    rockport_audio_update((RockportAudioFrame){.silent=true});
    assert(!speech && !device && !engine);
    rockport_audio_update(drive);
    assert(binds == 2);
    rockport_audio_stop();
    return 0;
}
