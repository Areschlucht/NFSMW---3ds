/* Host test of device ownership and game state transitions. */
#include "rockport_audio.h"
#include "mw_impact_audio.h"
#include "mw_story_audio.h"
#include "mw_beginning_audio.h"
#include <assert.h>
#include <string.h>

static unsigned hit_count, hit_event;
bool mw_impact_open(MwImpactAudio *a,const char *path){return true;}
void mw_impact_silence(MwImpactAudio *a){a->pending=false;}
void mw_impact_close(MwImpactAudio *a){mw_impact_silence(a);}
bool mw_impact_play(MwImpactAudio *a,unsigned event,float gain)
{
    assert(gain>0 && gain<=1);
    hit_count++;
    hit_event=event;
    return a->pending=true;
}
void mw_game_audio_shift(MwGameAudio *a,const char *dir,uint32_t key,unsigned level,
                         unsigned gear,float rpm,float volume) {}
static float loops[2], wind;
bool mw_game_audio_load_traffic(MwGameAudio *a,const char *path)
{
    assert(a->active && strstr(path,"/traffic.nag"));
    return true;
}
void mw_game_audio_traffic(MwGameAudio *a,float left,float right) {}
static bool boost;
bool mw_game_audio_load_boost(MwGameAudio *a,const char *path)
{
    assert(a->active && strstr(path,"/nitrous.nag"));
    return true;
}
void mw_game_audio_air(MwGameAudio *a,float level,float nos)
{
    wind=level;
    boost=nos;
}
bool mw_game_audio_load_loop(MwGameAudio *a,unsigned slot,const char *path)
{
    assert(a->active && (slot==5 || slot==6 || slot==7));
    assert(strstr(path,slot==5 ? "/siren.nag" : slot==6 ? "/skid.nag" : "/wind.nag"));
    return true;
}
void mw_game_audio_loop_gain(MwGameAudio *a,unsigned slot,float value)
{
    assert(slot==5 || slot==6);
    loops[slot-5]=value;
}
static float levels[11];
void ndspChnSetMix(int channel, const float *mix)
{
    assert((channel == 0 || channel == 1 || channel == 10) && mix[0] == mix[1]);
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
static unsigned changes, chains;
static bool missing, finished;
static char selected[160];
bool mw_game_audio_chain_music(MwGameAudio *a, const char *path)
{
    assert(a->active && !speech && device == &a->stream);
    assert(strstr(path, "mw_mus_"));
    ++chains;
    strcpy(selected, path);
    return !missing;
}
bool mw_game_audio_change_music(MwGameAudio *a, const char *path)
{
    assert(a->active && !speech && device == &a->stream);
    if (!changes) assert(strstr(path, "mw_music_002.nag"));
    ++changes;
    strcpy(selected, path);
    return !missing || !strstr(path, "mw_mus_");
}
void mw_game_audio_stop(MwGameAudio *a)
{
    assert(!speech && !engine);
    device = NULL;
    a->active = false;
}
bool mw_game_audio_finished(MwGameAudio *a) { return finished; }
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

static unsigned reports, last_report;
static MwStoryAudio *radio_queue;
static bool radio_done, stalled, refuse_call;
bool mw_radio_start(MwStoryAudio *a,const char *path,const MwMovieAudio *owner)
{
    assert(!speech && device && device == owner && !a->active);
    const char *name = strstr(path, "speech/radio/");
    unsigned variant;
    assert(name && sscanf(name, "speech/radio/%u_%u.nag", &last_report, &variant)==2);
    reports++;
    radio_queue = a;
    return a->active = true;
}
bool mw_story_audio_start_shared(MwStoryAudio *a,const char *path,int id,const MwMovieAudio *owner)
{
    assert(device && device == owner && id == 10);
    if (refuse_call) return false;
    return speech = a->active = true;
}
void mw_story_audio_stop(MwStoryAudio *a) { if(a!=radio_queue) speech=false; a->active=false; }
bool mw_story_audio_update(MwStoryAudio *a) { return a==radio_queue || !fail_call; }
bool mw_story_audio_finished(MwStoryAudio *a) { return a==radio_queue && radio_done; }
bool mw_story_audio_issued_playback(const MwStoryAudio *a) { return a->active && !stalled; }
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
    drive.phone_requested=true;
    refuse_call=true;
    assert(rockport_audio_update(drive)==AUDIO_CALL_FAILED && !speech);
    refuse_call=false;
    stalled=true;
    drive.dt=1;
    assert(rockport_audio_update(drive)==AUDIO_CALL_IDLE && speech);
    rockport_audio_update(overlay);
    assert(speech && paused);
    assert(rockport_audio_update(drive)==AUDIO_CALL_FAILED && !speech);
    stalled=false;
    assert(rockport_audio_update(drive)==AUDIO_CALL_PLAYING && levels[0]==.175f);
    rockport_audio_mix(0,10);
    assert(levels[10]==0 && levels[0]==.5f && rockport_audio_update(drive)==AUDIO_CALL_PLAYING);
    rockport_audio_mix(10,10);
    assert(levels[10]==1 && levels[0]==.175f);
    drive.phone_requested=false;
    rockport_call_stop();
    assert(levels[0]==.5f && !speech);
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
    drive.dt = .1f;
    drive.pursuit = (MwScoreInput){.active=true,.distance_m=15,.speed_mps=22};
    rockport_audio_update(drive);
    assert(changes == 2 && !rockport_audio_status());
    rockport_audio_levels(10,10);
    rockport_audio_update(drive);
    assert(strstr(selected, "mw_mus_1_") && !strcmp(rockport_audio_status(), "PURSUIT MUSIC"));
    assert(loops[0]>0 && !loops[1]);
    drive.impact=true;
    drive.impact_magnitude=1;
    rockport_audio_update(drive);
    assert(hit_count==1 && hit_event==54);
    drive.impact_car=true;
    drive.impact_side=true;
    drive.impact_magnitude=.5f;
    rockport_audio_update(drive);
    assert(hit_count==2 && hit_event==26);
    drive.impact=false;
    drive.speed_mps=35;
    drive.wheel_slip[2][1]=drive.wheel_slip[3][1]=-6;
    drive.airborne=true;
    rockport_audio_update(drive);
    assert(!loops[1] && wind>.218f && wind<.219f && !boost);
    drive.airborne=false;
    drive.nitrous=true;
    rockport_audio_update(drive);
    assert(loops[0]>0 && loops[1]>0 && boost);
    rockport_audio_update(overlay);
    assert(!loops[0] && !loops[1] && !wind && !boost);
    drive.nitrous=false;
    drive.wheel_slip[2][1]=drive.wheel_slip[3][1]=0;
    drive.wheel_slip[0][0]=drive.wheel_slip[1][0]=-6;
    rockport_audio_update(drive);
    assert(loops[1]==.45f);
    drive.wheel_slip[1][0]=6;
    rockport_audio_update(drive);
    assert(!loops[1]);
    drive.wheel_slip[0][0]=drive.wheel_slip[1][0]=0;
    unsigned swaps = changes;
    drive.skip = true;
    rockport_audio_update(overlay);
    rockport_audio_update(drive);
    assert(changes == swaps && !chains);
    drive.skip = false;
    finished = true;
    rockport_audio_update(drive);
    assert(chains == 1 && changes == swaps && binds == 2);
    finished = false;
    drive.pursuit.cooldown = true;
    rockport_audio_update(drive);
    assert(changes == swaps && !loops[0] && !loops[1]);
    drive.pursuit.active = false;
    rockport_audio_update(drive);
    assert(strstr(selected, "mw_music_035.nag") && changes == swaps+1);
    overlay.dt = 60;
    rockport_audio_update(overlay);
    drive.dt = 40;
    rockport_audio_update(drive);
    assert(changes == swaps+1);
    drive.dt = .1f;
    rockport_audio_update(drive);
    assert(strstr(selected, "mw_music_003.nag") && changes == swaps+2);
    swaps++;
    missing = drive.pursuit.active = true;
    rockport_audio_update(drive);
    assert(strstr(selected, "mw_music_") && changes == swaps+3);
    rockport_audio_update(drive);
    assert(changes == swaps+3);
    drive.pursuit.active = false;
    rockport_audio_update(drive);
    missing = false;
    drive.pursuit.active = true;
    rockport_audio_update(drive);
    assert(strstr(selected, "mw_mus_3_") && binds == 2);
    MwTrax cfg=mw_trax_defaults();
    cfg.pursuit=false;
    rockport_audio_update(menu);
    drive.pursuit = (MwScoreInput){0};
    drive.dt = 50;
    drive.skip = true;
    unsigned opening[] = {0x42938ce2,0xd348f2cd,0x6ddd8383,0x9f60a40e,0xf7e4440a,0xfb755bd5};
    rockport_audio_update((RockportAudioFrame){.cinematic=true,.opening_scene=true});
    assert(strstr(selected,"mw_music_035.nag"));
    unsigned held=changes;
    for(unsigned i=0;i<sizeof opening/sizeof opening[0];++i){
        drive.race_event=opening[i];
        rockport_audio_update(drive);
        assert(changes==held && !rockport_audio_status());
    }
    drive.skip=false;
    drive.race_event=0;
    rockport_audio_update(drive);
    assert(changes==held+1 && !strstr(selected,"mw_music_035.nag"));
    drive.dt=.1f;
    cfg.mask[1]=0;
    rockport_audio_trax(cfg);
    rockport_audio_update(drive);
    assert(levels[0]==0 && levels[1]==1 && !rockport_audio_status() && enabled);
    cfg.mask[1]=1u<<25;
    rockport_audio_trax(cfg);
    rockport_audio_update(drive);
    assert(levels[0]==1 && strstr(selected,"mw_music_026.nag"));
    drive.skip=true;
    rockport_audio_update(drive);
    assert(strstr(selected,"mw_music_026.nag"));
    cfg.mask[0]=1u;
    rockport_audio_trax(cfg);
    rockport_audio_update(menu);
    assert(strstr(selected,"mw_music_001.nag"));
    RockportAudioFrame preview={.trax_menu=true,.preview=19};
    rockport_audio_update(preview);
    assert(strstr(selected,"mw_music_019.nag"));
    preview.preview=0;
    rockport_audio_update(preview);
    assert(strstr(selected,"mw_music_019.nag"));
    rockport_audio_update(menu);
    assert(strstr(selected,"mw_music_001.nag"));
    cfg.mask[0]=0;
    rockport_audio_trax(cfg);
    rockport_audio_update(menu);
    assert(levels[0]==0);
    preview.preview=26;
    rockport_audio_update(preview);
    assert(levels[0]==1 && strstr(selected,"mw_music_026.nag"));
    rockport_audio_update(menu);
    assert(levels[0]==0);
    fail_call = false;
    radio_done = true;
    drive.pursuit = (MwScoreInput){.active=true,.distance_m=15};
    rockport_audio_update(drive);
    assert(last_report==61);
    unsigned count=reports;
    rockport_audio_update(drive);
    assert(reports==count);
    drive.roadblock=true;
    rockport_audio_update(drive);
    assert(last_report==79);
    drive.roadblock=false;
    drive.passed_block=true;
    rockport_audio_update(drive);
    assert(last_report==152);
    drive.passed_block=false;
    drive.roadblock=true;
    rockport_audio_update(drive);
    assert(last_report==79);
    radio_done=false;
    drive.engaging_block=true;
    rockport_audio_update(drive);
    assert(last_report==79);
    radio_done=true;
    drive.engaging_block=false;
    rockport_audio_update(drive);
    assert(last_report==80);
    drive.roadblock=false;
    drive.passed_block=true;
    rockport_audio_update(drive);
    assert(last_report==80);
    drive.passed_block=false;
    drive.patrol_visible=true;
    drive.dt=1;
    for(int i=0;i<8;i++)rockport_audio_update(drive);
    assert(last_report==80);
    drive.patrol_ahead=true;
    rockport_audio_update(drive);
    assert(last_report==80);
    drive.patrol_ahead=false;
    rockport_audio_update(drive);
    assert(last_report==105);
    drive.dt=.1f;
    drive.pursuit.searching=true;
    rockport_audio_update(drive);
    assert(last_report==106);
    drive.pursuit.searching=false;
    rockport_audio_update(drive);
    assert(last_report==107 && radio_queue->active);
    assert(rockport_call_begin() && !radio_queue->active);
    drive.pursuit.searching=true;
    rockport_audio_update(drive);
    assert(last_report==107 && speech);
    rockport_call_stop();
    drive.pursuit.active=false;
    drive.escaped=true;
    rockport_audio_update(drive);
    assert(last_report==108);
    drive.escaped=false;
    drive.pursuit.active=true;
    rockport_audio_update(drive);
    assert(last_report==61);
    menu.busted=true;
    rockport_audio_update(menu);
    assert(last_report==95 && radio_queue->active);
    menu.busted=false;
    rockport_audio_update(menu);
    assert(last_report==96 && radio_queue->active);
    rockport_audio_update(menu);
    assert(!radio_queue->active);
    rockport_audio_stop();
    assert(!radio_queue->active);
    return 0;
}
