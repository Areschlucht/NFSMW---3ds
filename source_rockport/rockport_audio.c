#include "rockport_audio.h"
#include "mw_ambience.h"
#include "rockport_assets.h"
#include <string.h>
#include "mw_story_audio.h"
#include "mw_beginning_audio.h"
#include "mw_nis_rev.h"
#include "mw_game_audio.h"
#include <stdlib.h>
#include <math.h>
#include "mw_score_player.h"
#include "mw_impact_audio.h"
#include "mw_impact_levels.h"

static MwImpactAudio impacts;
static unsigned impact_counter;

static MwScorePlayer score;

static MwStoryAudio story_audio, radio;
static float phone_wait;
static bool phone_duck;
static struct {
    bool pursuit, lost, block, engaged, arrest, outrun, reply;
    float visible_time, separating_time, pending_time;
    unsigned pending;
} radio_state;
static MwBeginningAudio beginning_audio;
static uint32_t engine_audio_attempted_key;
static MwGameAudio game_audio;
static MwTrax trax;
static MwTraxCursor cursor[2];
static bool configured, playlist_silent, driving, previewing;

void rockport_audio_seed(unsigned random)
{
    /* Pathfinder chooses an initial project and rotates on subsequent chases. */
    if (!score.playing) score.bank=(random+1u)%MW_SCORE_BANKS;
}

static unsigned music_segment;
static bool ambience;
static uint8_t *ambient_map;
static size_t ambient_bytes;
static unsigned ambient_clip=35;
static float ambience_seconds;

/* USA GetIsDDayRace (0x801a550c) reads gameplay attribute 0x8cb01abf.
   TestToLicensed also excludes children of the drag template 0x489dacc5. */
static bool ambient_race(uint32_t key)
{
    switch (key) {
    case 0xf7e4440au: /* 16_2_1_d_day_intro */
    case 0x9f60a40eu: /* 16_1_1_circuit */
    case 0x42938ce2u: /* 16_1_0_partial_dday */
    case 0xd348f2cdu: /* 16_2_2_sprint */
    case 0x04b06f54u: /* 16_nis_rog_razor */
    case 0x6ddd8383u: /* 16_2_3_sprint */
    case 0xfb755bd5u: /* race_bin_01/1_7_3_drag */
    case 0x848dc738u: /* race_bin_02/2_7_1_drag */
    case 0x658d41ceu: /* race_bin_03/3_7_3_drag */
    case 0xac4a339eu: /* race_bin_04/4_7_4_drag */
    case 0xd6c87660u: /* race_bin_06/7_7_1_r_drag */
    case 0xc279f3bbu: /* race_bin_07/7_7_4_drag */
    case 0x44de3ca1u: /* race_bin_08/8_7_5_drag */
    case 0xb3d87f3du: /* race_bin_09/9_7_1_drag */
    case 0x63041aceu: /* race_bin_10/10_7_3_drag */
    case 0xd2244187u: /* race_bin_11/11_7_1_drag */
    case 0x072fd4dcu: /* race_bin_12/12_7_3_drag */
        return true;
    default:
        return false;
    }
}


void rockport_audio_trax(MwTrax config)
{
    for (unsigned j=0; j<2; ++j) {
        config.mask[j] &= MW_TRAX_ALL;
        if (trax.mask[j]!=config.mask[j] || trax.shuffle!=config.shuffle)
            cursor[j].remaining=0;
    }
    trax=config;
    configured=true;
}
static bool music_failed;
static MwRevCurve *nis_rev;

static unsigned music_level = 10, engine_level = 10;

static float speech_gain=1, effects_gain=1;

static void apply_speech(void)
{
    if (!game_audio.stream.ndsp_ready || (!story_audio.active && !radio.active)) return;
    float mix[12]={speech_gain,speech_gain};
    ndspChnSetMix(10,mix);
}

static void apply_levels(void)
{
    if (!game_audio.active || !game_audio.stream.ndsp_ready) return;
    float music = playlist_silent ? 0 : music_level * .1f, engine = engine_level * .1f;
    if (phone_duck && speech_gain>0) music *= .35f;
    float music_mix[12] = {music, music}, engine_mix[12] = {engine, engine};
    ndspChnSetMix(0, music_mix);
    if (beginning_audio.active) ndspChnSetMix(1, engine_mix);
}

void rockport_audio_mix(unsigned speech,unsigned effects)
{
    speech_gain=(speech>10 ? 10 : speech)*.1f;
    effects_gain=(effects>10 ? 10 : effects)*.1f;
    apply_speech();
    apply_levels();
}

void rockport_audio_levels(unsigned music, unsigned engine)
{
    if (music > 10 || engine > 10) return;
    music_level = music;
    engine_level = engine;
    apply_levels();
}

void rockport_audio_stop(void)
{
    /* Borrowed speech/engine queues must release channels and join their
       workers before the music owner releases NDSP. */
    mw_story_audio_stop(&radio);
    memset(&radio_state, 0, sizeof radio_state);
    mw_story_audio_stop(&story_audio);
    phone_duck=false;
    mw_beginning_audio_close(&beginning_audio);
    mw_impact_close(&impacts);
    mw_game_audio_stop(&game_audio);
    engine_audio_attempted_key=0;
    previewing=false;
    free(ambient_map);
    ambient_map=NULL;
    ambient_bytes=0;
    ambient_clip=35;
    ambience=false;
    ambience_seconds=0;
    score = (MwScorePlayer){.bank=score.bank};
}
/* SFXCTL_Wheel sensitivities from the USA DOL at 0x80417948. Clamp
   before averaging signed pairs as CARSFX_Skids does for the two axles. */
static float skid_level(const RockportAudioFrame *frame)
{
    float peak=0;
    for (unsigned axis=0;axis<2;++axis) {
        float sensitivity=axis ? 81.f : 200.f;
        for (unsigned axle=0;axle<4;axle+=2) {
            float sum=0;
            for (unsigned i=axle;i<axle+2;++i) {
                float slip=frame->wheel_slip[i][axis];
                if (isfinite(slip)) sum+=fmaxf(-1023,fminf(1023,slip*sensitivity));
            }
            peak=fmaxf(peak,fabsf(truncf(sum*.5f)));
        }
    }
    /* Approximate the skid graph with one resident mono loop. */
    return .45f*fminf(1,fmaxf(0,(peak-162.f)/486.f));
}

static void update_mix(RockportAudioFrame frame)
{
    if(frame.silent){if(game_audio.active)rockport_audio_stop();return;}
    /* Preserve separate menu and driving cursors across visits. A phone
       queue borrows NDSP, so defer ownership changes until it closes. */
    if (!configured) rockport_audio_trax(mw_trax_defaults());
    /* Opening scenes can follow the menu directly, before the first drive. */
    /* Pause and the in-drive inbox retain the current playlist, without
       feeding throttle or advancing phone speech while gameplay is stopped. */
    bool wanted = frame.driving || frame.cinematic || (frame.driving_overlay && driving);

    if (!frame.driving_overlay)
        mw_score_observe(&score, &frame.pursuit, frame.dt);
    if (frame.trax_menu && !story_audio.active && game_audio.active && !score.playing &&
        frame.preview && frame.preview<=MW_TRAX_COUNT) {
        char path[160];
        snprintf(path,sizeof path,ROOT "music/mw_music_%03u.nag",frame.preview);
        if (mw_game_audio_change_music(&game_audio,path)) {
            previewing=true;
            playlist_silent=false;
            apply_levels();
        }
    }
    if (previewing && frame.trax_menu && !frame.skip) {
        if (!mw_game_audio_update(&game_audio)) {
            rockport_audio_stop();
            music_failed=true;
            return;
        }
        if (!mw_game_audio_finished(&game_audio)) return;
    }
    bool restore=previewing;
    previewing=false;
    bool chase = frame.driving_overlay ? score.playing :
        frame.driving && frame.pursuit.active && trax.pursuit && music_level && !score.blocked;
    uint32_t mask=trax.mask[wanted];
    /* Pathfinder TestToLicensed requires >40 seconds of ambience after
       a pursuit. Pause/inbox retain both the cue and elapsed world time. */
    bool restricted = frame.opening_scene || ambient_race(frame.race_event);
    if (!wanted || chase) ambience_seconds = 0;
    else if (ambience && frame.driving && isfinite(frame.dt) && frame.dt > 0)
        ambience_seconds += frame.dt;
    bool ambient = frame.driving_overlay ? ambience :
        wanted && !chase && (restricted || (score.playing && !frame.busted) ||
                              (ambience && ambience_seconds <= 40.f));
    unsigned zone_clip = ambient_clip;
    if (ambient && frame.driving && frame.player_ready)
        zone_clip = mw_ambient_clip(ambient_map,ambient_bytes,frame.world_x,frame.world_y);
    bool disabled = !chase && !ambient && !mask;
    bool excluded = !chase && !ambient && mask && music_segment &&
        !(mask & (1u<<(music_segment-1)));
    bool change = !story_audio.active && (restore || zone_clip != ambient_clip || ambient != ambience || wanted != driving || chase != score.playing ||
        excluded || disabled != playlist_silent ||
        (frame.skip && !frame.driving_overlay && !chase && !ambient));
    if (game_audio.active && !change) {
        if (!mw_game_audio_update(&game_audio)) {
            bool failed_score = score.playing;
            rockport_audio_stop();
            score.blocked = failed_score;
            music_failed = !failed_score;
        } else if (!story_audio.active && (mw_game_audio_finished(&game_audio) ||
                   (score.playing && game_audio.music.audio_blocks &&
                    game_audio.stream.next_queue_block == game_audio.music.audio_blocks))) {
            change = true;
        }
    }
    if (change) {
        bool switched = driving != wanted;
        bool was_ambient = ambience;
        bool was_silent = playlist_silent;
        driving = wanted;
        music_failed = false;
        char path[160];
        if (chase && game_audio.active && !mw_game_audio_muted(&game_audio)) {
            int clip = mw_score_next(&score);
            if (clip >= 0) {
                snprintf(path, sizeof(path), ROOT "music/mw_mus_%u_%03d.nag", score.bank, clip);
                bool admitted = score.playing ? mw_game_audio_chain_music(&game_audio, path)
                                              : mw_game_audio_change_music(&game_audio, path);
                if (admitted) {
                    score.playing = true;
                    playlist_silent = false;
                    change = false;
                }
            }
            /* Older installations may lack the banks. Do not retry every frame. */
            if (change) score.blocked = true;
        } else if (chase && game_audio.active) {
            score.blocked = true;
        }
        if (!change) ambience = false;
        if (change && ambient) {
            /* Keep the licensed playlist cursor independent of ambient cues. */
            ambient_clip = zone_clip;
            snprintf(path,sizeof path,ROOT "music/mw_music_%03u.nag",ambient_clip);
            if (!ambience) ambience_seconds = 0;
            ambience = true;
            score.playing = false;
            playlist_silent = false;
            if (game_audio.active &&
                !mw_game_audio_change_music(&game_audio, path)) {
                rockport_audio_stop();
                music_failed = true;
            }
        } else if (change) {
            ambience = false;
            playlist_silent = !mask;
            if (mask && (switched || (!restore && !score.playing && !was_ambient) || frame.skip || !music_segment ||
                         !(mask & (1u<<(music_segment-1)))))
                music_segment = mw_trax_pick(&cursor[driving],mask,trax.shuffle,
                                             trax.shuffle ? (uint32_t)rand() : 0);
            score.playing = false;
            if (game_audio.active) {
                snprintf(path, sizeof(path), ROOT "music/mw_music_%03u.nag", music_segment);
                if (!mw_game_audio_change_music(&game_audio, path)) rockport_audio_stop();
            }
        }
        if (was_silent != playlist_silent) apply_levels();
    }
    if(!game_audio.active&&!music_failed){
        char path[160];snprintf(path,sizeof(path),ROOT "music/mw_music_%03u.nag",ambience ? ambient_clip : music_segment);
        if(!mw_game_audio_start(&game_audio,path)){music_failed=true;return;}
        apply_levels();
        /* Cached once per stream admission. Source bank/event bindings must
           validate at conversion; no disk reads happen on button presses. */
        if(!mw_game_audio_muted(&game_audio)){
            (void)mw_game_audio_load_effect(&game_audio,0,ROOT "audio/ui_accept.nag");
            (void)mw_game_audio_load_effect(&game_audio,1,ROOT "audio/ui_back.nag");
            (void)mw_game_audio_load_effect(&game_audio,2,ROOT "audio/ui_up.nag");
            (void)mw_game_audio_load_effect(&game_audio,3,ROOT "audio/ui_wrong.nag");
            (void)mw_game_audio_load_effect(&game_audio,4,ROOT "audio/ui_left.nag");
            (void)mw_game_audio_load_loop(&game_audio,5,ROOT "audio/siren.nag");
            (void)mw_game_audio_load_loop(&game_audio,6,ROOT "audio/skid.nag");
            (void)mw_game_audio_load_loop(&game_audio,7,ROOT "audio/wind.nag");
            (void)mw_game_audio_load_traffic(&game_audio,ROOT "audio/traffic.nag");
            (void)mw_game_audio_load_boost(&game_audio,ROOT "audio/nitrous.nag");
            ambient_map=read_file(ROOT "audio/ambience.map",&ambient_bytes);
            (void)mw_impact_open(&impacts,ROOT "audio/impacts.nip");
        }
    }
    /* Native attenuation until the original distance and wheel controllers
       are available. Never retrigger a running wave to change its gain. */
    bool live = frame.driving && frame.player_ready;
    if (!live || !effects_gain) mw_impact_silence(&impacts);
    else if (frame.impact && frame.impact_magnitude>0 && isfinite(frame.impact_magnitude)) {
        float gain=0;
        unsigned event=mw_impact_select(frame.impact_car,frame.impact_side,
                                        frame.impact_magnitude,++impact_counter,&gain);
        (void)mw_impact_play(&impacts,event,gain*effects_gain);
    }
    mw_game_audio_traffic(&game_audio,live ? frame.traffic_left*effects_gain : 0,live ? frame.traffic_right*effects_gain : 0);
    mw_game_audio_shift(&game_audio,ROOT "audio/shifts",live ? frame.vehicle : 0,
                        frame.transmission_level,frame.gear,frame.rpm,effects_gain);
    float siren=0, skid=0;
    if (live && frame.pursuit.active && !frame.pursuit.cooldown &&
        isfinite(frame.pursuit.distance_m) && frame.pursuit.distance_m>=0)
        siren=.55f*fmaxf(0,1-frame.pursuit.distance_m/120.f);
    if (live && !frame.airborne) skid=skid_level(&frame);
    mw_game_audio_loop_gain(&game_audio,5,siren*effects_gain);
    mw_game_audio_loop_gain(&game_audio,6,skid*effects_gain);
    /* CARSFX_WindNoise velocity envelope. The mono gain trim substitutes
       for the original left, right and rumble DMix outputs. */
    float air=0;
    if (live && isfinite(frame.speed_mps) && frame.speed_mps>0) {
        float speed=frame.speed_mps>40.f ? 39.95f : fmaxf(2,frame.speed_mps);
        air=truncf((speed/40.f)*32767.f)/32767.f;
    }
    mw_game_audio_air(&game_audio,.25f*air*effects_gain,live && frame.nitrous ? .45f*effects_gain : 0);
    float rpm = frame.rpm, load = frame.throttle;
    bool enabled = frame.driving && frame.player_ready;
    if (frame.cinematic && frame.scene_ready)
        enabled = mw_rev_sample(nis_rev, frame.scene_time, &rpm, &load);
    if (enabled && game_audio.active && !mw_game_audio_muted(&game_audio)
        && engine_audio_attempted_key != frame.vehicle) {
        engine_audio_attempted_key = frame.vehicle;
        (void)mw_beginning_audio_bind(&beginning_audio, &game_audio,
                                      ROOT "audio/ginsu", frame.vehicle);
        apply_levels();
    }
    if (beginning_audio.active)
        (void)mw_beginning_audio_input(&beginning_audio, rpm, load, enabled);
}

void rockport_scene_audio_close(void)
{
    free(nis_rev);
    nis_rev = NULL;
}

void rockport_scene_audio_load(const char *scene)
{
    rockport_scene_audio_close();
    if (!scene || !*scene ||
        strspn(scene, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_") != strlen(scene))
        return;

    char path[128];
    int length = snprintf(path, sizeof path, ROOT "audio/revs/%s.rev", scene);
    if (length < 0 || length >= (int)sizeof path) return;
    size_t bytes = 0;
    MwRevCurve *curve = (MwRevCurve *)read_file(path, &bytes);
    if (mw_rev_valid(curve, bytes)) nis_rev = curve;
    else free(curve);
}

void rockport_audio_effect(unsigned slot, float gain)
{
    if (effects_gain>0) (void)mw_game_audio_effect(&game_audio, slot, gain*effects_gain);
}

const char *rockport_audio_status(void)
{
    if (story_audio.active) return "PHONE CALL";
    if (music_failed || mw_game_audio_muted(&game_audio)) return "AUDIO UNAVAILABLE";
    if (!music_level || playlist_silent) return NULL;
    if (score.playing) return "PURSUIT MUSIC";
    if (ambience) return NULL;
    return mw_game_audio_issued(&game_audio) ? "DOWN: NEXT MUSIC TRACK" : NULL;
}

bool rockport_call_begin(void)
{
    if (radio.active) mw_story_audio_stop(&radio);
    radio_state.pending=0;
    radio_state.reply=radio_state.arrest=false;
    phone_wait=0;
    if (!mw_story_audio_start_shared(&story_audio, ROOT "speech/cellcall10.nvs",
                                     10, &game_audio.stream)) return false;
    apply_speech();
    return true;
}

void rockport_call_stop(void)
{
    mw_story_audio_stop(&story_audio);
    if (phone_duck) {
        phone_duck=false;
        apply_levels();
    }
}

/* Only dispatch fresh transitions. Phone speech has exclusive priority on
   channel 10. Terminal reports may interrupt earlier pursuit chatter. */
static void update_radio(RockportAudioFrame f)
{
    static unsigned cursor[153];
    static const unsigned variants[153] = {
        [61]=10, [79]=4, [80]=4, [95]=9, [96]=32, [105]=7,
        [106]=7, [107]=6, [108]=6, [152]=4
    };
    if (f.driving_overlay && !f.busted && !radio_state.arrest) {
        if (radio.active) mw_story_audio_pause(&radio, true);
        return;
    }
    bool active = f.driving && f.pursuit.active;
    bool lost = active && (f.pursuit.searching || f.pursuit.cooldown);
    /* Observer::AssessOutrun requires 2 seconds in sight and over 8
       seconds with no visible unit closing, and no police ahead. */
    float dt=isfinite(f.dt) && f.dt>0 ? f.dt : 0;
    bool visible=active && !lost && f.patrol_visible;
    radio_state.visible_time=visible ? radio_state.visible_time+dt : 0;
    radio_state.separating_time=visible && !f.patrol_closing ? radio_state.separating_time+dt : 0;
    bool outrun=radio_state.visible_time>=2 && radio_state.separating_time>8 && !f.patrol_ahead;
    unsigned event = 0;
    if (f.busted) event = 95;
    else if (f.escaped) event = 108;
    else if (active && !radio_state.pursuit) event = 61;
    else if (active && lost != radio_state.lost) event = lost ? 106 : 107;
    else if (active && f.engaging_block && !radio_state.engaged) event = 80;
    else if (active && f.passed_block && radio_state.block && !radio_state.engaged && !f.roadblock) event = 152;
    else if (active && f.roadblock && !radio_state.block) event = 79;
    else if (outrun && !radio_state.outrun) event = 105;
    radio_state.outrun=outrun;

    bool ended = radio_state.pursuit && !active;
    radio_state.pursuit = active;
    radio_state.lost = lost;
    bool near_block=active && (f.roadblock || f.passed_block);
    radio_state.block = active && f.roadblock;
    radio_state.engaged = active && (f.engaging_block || (radio_state.engaged && near_block));
    if (radio.active) {
        mw_story_audio_pause(&radio, false);
        bool interrupted=ended || f.busted || f.escaped || (!f.driving && !radio_state.arrest) ||
            (f.driving && radio_state.arrest) || !mw_story_audio_update(&radio);
        if (interrupted || mw_story_audio_finished(&radio)) {
            if (!interrupted && radio_state.reply && !event) event=96;
            radio_state.reply=false;
            mw_story_audio_stop(&radio);
        }
    }
    radio_state.arrest = radio.active && radio_state.arrest;
    /* Keep at most one recent transition. A phone call consumes it, and
       a sighting change invalidates any queued report of the old state. */
    radio_state.pending_time-=dt;
    if (event || !active || story_audio.active || radio_state.pending_time<=0 ||
        (radio_state.pending==79 && !f.roadblock) ||
        (radio_state.pending==105 && !outrun)) radio_state.pending=0;
    if (story_audio.active || !game_audio.active || f.silent) return;
    if (radio.active) {
        if (event && active) {
            radio_state.pending=event;
            radio_state.pending_time=2.f;
        }
        return;
    }
    if (!event) event=radio_state.pending;
    radio_state.pending=0;
    if (!event) return;
    char path[128];
    snprintf(path, sizeof path, ROOT "speech/radio/%u_%u.nag", event, cursor[event]);
    if (mw_radio_start(&radio, path, &game_audio.stream)) {
        apply_speech();
        cursor[event] = (cursor[event] + 1) % variants[event];
        radio_state.arrest = event==95 || event==96;
        radio_state.reply = event==95;
    }
}

RockportCall rockport_audio_update(RockportAudioFrame frame)
{
    update_mix(frame);
    /* Resolve the request after device admission. Also handles a save
       restored between crossing the phone trigger and the first PCM block. */
    if (frame.driving && frame.phone_requested && !story_audio.active &&
        (!game_audio.active || !rockport_call_begin()))
        return AUDIO_CALL_FAILED;
    update_radio(frame);
    mw_story_audio_pause(&story_audio, !frame.driving);
    if (!story_audio.active || !frame.driving) return AUDIO_CALL_IDLE;
    if (!mw_story_audio_update(&story_audio)) {
        rockport_call_stop();
        return AUDIO_CALL_FAILED;
    }
    bool issued = mw_story_audio_issued_playback(&story_audio);
    if (issued && !phone_duck) {
        phone_duck=true;
        apply_levels();
    }
    if (!issued && isfinite(frame.dt) && frame.dt>0) phone_wait+=frame.dt;
    if ((!issued && phone_wait>=2.f) || mw_story_audio_finished(&story_audio)) {
        rockport_call_stop();
        if (!issued) return AUDIO_CALL_FAILED;
    }
    return issued ? AUDIO_CALL_PLAYING : AUDIO_CALL_IDLE;
}
