#include "rockport_audio.h"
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
static struct {
    bool pursuit, lost, block, engaged, arrest;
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

static void apply_levels(void)
{
    if (!game_audio.active || !game_audio.stream.ndsp_ready) return;
    float music = playlist_silent ? 0 : music_level * .1f, engine = engine_level * .1f;
    float music_mix[12] = {music, music}, engine_mix[12] = {engine, engine};
    ndspChnSetMix(0, music_mix);
    if (beginning_audio.active) ndspChnSetMix(1, engine_mix);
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
    mw_beginning_audio_close(&beginning_audio);
    mw_impact_close(&impacts);
    mw_game_audio_stop(&game_audio);
    engine_audio_attempted_key=0;
    previewing=false;
    score = (MwScorePlayer){.bank=score.bank};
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
    bool disabled = !chase && !mask;
    bool excluded = !chase && mask && music_segment &&
        !(mask & (1u<<(music_segment-1)));
    bool change = !story_audio.active && (restore || wanted != driving || chase != score.playing ||
        excluded || disabled != playlist_silent ||
        (frame.skip && !frame.driving_overlay && !chase));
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
        if (change) {
            playlist_silent = !mask;
            if (mask && (switched || (!restore && !score.playing) || frame.skip || !music_segment ||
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
        char path[160];snprintf(path,sizeof(path),ROOT "music/mw_music_%03u.nag",music_segment);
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
            (void)mw_game_audio_load_boost(&game_audio,ROOT "audio/nitrous.nag");
            (void)mw_impact_open(&impacts,ROOT "audio/impacts.nip");
        }
    }
    /* Native attenuation until the original distance and wheel controllers
       are available. Never retrigger a running wave to change its gain. */
    bool live = frame.driving && frame.player_ready;
    if (!live) mw_impact_silence(&impacts);
    else if (frame.impact && frame.impact_magnitude>0 && isfinite(frame.impact_magnitude)) {
        float gain=0;
        unsigned event=mw_impact_select(frame.impact_car,frame.impact_side,
                                        frame.impact_magnitude,++impact_counter,&gain);
        (void)mw_impact_play(&impacts,event,gain);
    }
    float siren=0, skid=0;
    if (live && frame.pursuit.active && !frame.pursuit.cooldown &&
        isfinite(frame.pursuit.distance_m) && frame.pursuit.distance_m>=0)
        siren=.55f*fmaxf(0,1-frame.pursuit.distance_m/120.f);
    if (live && !frame.airborne && isfinite(frame.lateral_mps))
        skid=.45f*fminf(1,fmaxf(0,(fabsf(frame.lateral_mps)-2.f)/6.f));
    mw_game_audio_loop_gain(&game_audio,5,siren);
    mw_game_audio_loop_gain(&game_audio,6,skid);
    /* Approximate wind pressure until the original FX_WIND curve is decoded. */
    float air = live && isfinite(frame.speed_mps) ?
        fminf(1, fmaxf(0, (frame.speed_mps-5.f)/60.f)) : 0;
    mw_game_audio_air(&game_audio,.25f*air*air,live && frame.nitrous);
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
    (void)mw_game_audio_effect(&game_audio, slot, gain);
}

const char *rockport_audio_status(void)
{
    if (story_audio.active) return "PHONE CALL";
    if (music_failed || mw_game_audio_muted(&game_audio)) return "AUDIO UNAVAILABLE";
    if (!music_level || playlist_silent) return NULL;
    if (score.playing) return "PURSUIT MUSIC";
    return mw_game_audio_issued(&game_audio) ? "DOWN: NEXT MUSIC TRACK" : NULL;
}

bool rockport_call_begin(void)
{
    if (radio.active) mw_story_audio_stop(&radio);
    return mw_story_audio_start_shared(&story_audio, ROOT "speech/cellcall10.nvs",
                                       10, &game_audio.stream);
}

void rockport_call_stop(void)
{
    mw_story_audio_stop(&story_audio);
}

/* Only dispatch fresh transitions. Phone speech has exclusive priority on
   channel 10. Terminal reports may interrupt earlier pursuit chatter. */
static void update_radio(RockportAudioFrame f)
{
    static unsigned cursor[109];
    static const unsigned variants[109] = {
        [61]=10, [79]=4, [80]=4, [95]=9, [106]=7, [107]=6, [108]=6
    };
    if (f.driving_overlay && !f.busted && !radio_state.arrest) {
        if (radio.active) mw_story_audio_pause(&radio, true);
        return;
    }
    bool active = f.driving && f.pursuit.active;
    bool lost = active && (f.pursuit.searching || f.pursuit.cooldown);
    unsigned event = 0;
    if (f.busted) event = 95;
    else if (f.escaped) event = 108;
    else if (active && !radio_state.pursuit) event = 61;
    else if (active && lost != radio_state.lost) event = lost ? 106 : 107;
    else if (active && f.engaging_block && !radio_state.engaged) event = 80;
    else if (active && f.roadblock && !radio_state.block) event = 79;

    bool ended = radio_state.pursuit && !active;
    radio_state.pursuit = active;
    radio_state.lost = lost;
    radio_state.block = active && f.roadblock;
    radio_state.engaged = active && f.engaging_block;
    if (radio.active) {
        mw_story_audio_pause(&radio, false);
        if (ended || f.busted || f.escaped || (!f.driving && !radio_state.arrest) ||
            (f.driving && radio_state.arrest) || !mw_story_audio_update(&radio) ||
            mw_story_audio_finished(&radio))
            mw_story_audio_stop(&radio);
    }
    radio_state.arrest = radio.active && radio_state.arrest;
    if (!event || story_audio.active || radio.active || !game_audio.active || f.silent) return;
    char path[128];
    snprintf(path, sizeof path, ROOT "speech/radio/%u_%u.nag", event, cursor[event]);
    if (mw_radio_start(&radio, path, &game_audio.stream)) {
        cursor[event] = (cursor[event] + 1) % variants[event];
        radio_state.arrest = f.busted;
    }
}

RockportCall rockport_audio_update(RockportAudioFrame frame)
{
    update_mix(frame);
    update_radio(frame);
    mw_story_audio_pause(&story_audio, !frame.driving);
    if (!story_audio.active || !frame.driving) return AUDIO_CALL_IDLE;
    if (!mw_story_audio_update(&story_audio)) {
        rockport_call_stop();
        return AUDIO_CALL_FAILED;
    }
    bool issued = mw_story_audio_issued_playback(&story_audio);
    if (mw_story_audio_finished(&story_audio)) rockport_call_stop();
    return issued ? AUDIO_CALL_PLAYING : AUDIO_CALL_IDLE;
}
