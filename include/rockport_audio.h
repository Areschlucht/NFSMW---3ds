#ifndef ROCKPORT_AUDIO_H
#define ROCKPORT_AUDIO_H
#include <stdbool.h>
#include <stdint.h>
#include "mw_trax.h"
#include "mw_score_intensity.h"

typedef enum { AUDIO_CALL_IDLE, AUDIO_CALL_PLAYING, AUDIO_CALL_FAILED } RockportCall;
typedef struct {
    bool silent, driving, cinematic, driving_overlay, skip;
    bool player_ready, scene_ready, trax_menu;
    unsigned preview;
    uint32_t race_event;
    bool opening_scene, phone_requested;
    float world_x, world_y;
    float traffic_left, traffic_right;
    MwScoreInput pursuit;
    bool roadblock, engaging_block, passed_block, escaped, busted;
    bool patrol_visible, patrol_ahead, patrol_closing;
    float dt, speed_mps, wheel_slip[4][2];
    bool nitrous, airborne;
    bool impact, impact_car, impact_side;
    float impact_magnitude;
    unsigned gear, transmission_level;
    uint32_t vehicle;
    float rpm, throttle, scene_time;
} RockportAudioFrame;

/* One shared sound device. Only the main thread calls this interface. */
void rockport_audio_seed(unsigned random);
void rockport_audio_trax(MwTrax config);
void rockport_audio_mix(unsigned speech, unsigned effects);
void rockport_audio_levels(unsigned music, unsigned engine);
void rockport_audio_stop(void);
void rockport_audio_effect(unsigned slot, float gain);
const char *rockport_audio_status(void);
bool rockport_call_begin(void);
void rockport_call_stop(void);
void rockport_scene_audio_load(const char *scene);
void rockport_scene_audio_close(void);
RockportCall rockport_audio_update(RockportAudioFrame frame);
#endif
