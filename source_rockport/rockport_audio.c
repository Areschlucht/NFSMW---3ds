#include "rockport_audio.h"
#include "rockport_assets.h"
#include <string.h>
#include "mw_story_audio.h"
#include "mw_beginning_audio.h"
#include "mw_nis_rev.h"
#include "mw_game_audio.h"
#include "mw_music_playlist.h"
#include "mw_score_player.h"

static MwScorePlayer score;

static MwStoryAudio story_audio;
static MwBeginningAudio beginning_audio;
static uint32_t engine_audio_attempted_key;
static MwGameAudio game_audio;
static unsigned music_segment;
static bool music_failed;
static MwRevCurve *nis_rev;

static unsigned music_level = 10, engine_level = 10;

static void apply_levels(void)
{
    if (!game_audio.active || !game_audio.stream.ndsp_ready) return;
    float music = music_level * .1f, engine = engine_level * .1f;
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
    mw_story_audio_stop(&story_audio);
    mw_beginning_audio_close(&beginning_audio);
    mw_game_audio_stop(&game_audio);
    engine_audio_attempted_key=0;
    score = (MwScorePlayer){.bank=score.bank};
}
static void update_mix(RockportAudioFrame frame)
{
    if(frame.silent){if(game_audio.active)rockport_audio_stop();return;}
    /* Preserve separate menu and driving cursors across visits. A phone
       queue borrows NDSP, so defer ownership changes until it closes. */
    static unsigned cursor[2];
    static bool driving;
    /* Opening scenes can follow the menu directly, before the first drive. */
    /* Pause and the in-drive inbox retain the current playlist, without
       feeding throttle or advancing phone speech while gameplay is stopped. */
    bool wanted = frame.driving || frame.cinematic || (frame.driving_overlay && driving);

    if (!frame.driving_overlay)
        mw_score_observe(&score, &frame.pursuit, frame.dt);
    bool chase = frame.driving_overlay ? score.playing :
        frame.driving && frame.pursuit.active && !score.blocked;
    bool change = !story_audio.active && (wanted != driving || chase != score.playing ||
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
                    change = false;
                }
            }
            /* Older installations may lack the banks. Do not retry every frame. */
            if (change) score.blocked = true;
        } else if (chase && game_audio.active) {
            score.blocked = true;
        }
        if (change) {
            if (switched || !score.playing || frame.skip)
                music_segment = cursor[driving] = mw_music_next(cursor[driving], driving);
            score.playing = false;
            if (game_audio.active) {
                snprintf(path, sizeof(path), ROOT "music/mw_music_%03u.nag", music_segment);
                if (!mw_game_audio_change_music(&game_audio, path)) rockport_audio_stop();
            }
        }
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
        }
    }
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
    if (score.playing) return "PURSUIT MUSIC";
    return mw_game_audio_issued(&game_audio) ? "DOWN: NEXT MUSIC TRACK" : NULL;
}

bool rockport_call_begin(void)
{
    return mw_story_audio_start_shared(&story_audio, ROOT "speech/cellcall10.nvs",
                                       10, &game_audio.stream);
}

void rockport_call_stop(void)
{
    mw_story_audio_stop(&story_audio);
}

RockportCall rockport_audio_update(RockportAudioFrame frame)
{
    update_mix(frame);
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
