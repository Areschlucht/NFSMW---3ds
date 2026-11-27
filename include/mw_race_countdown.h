#ifndef MW_RACE_COUNTDOWN_H
#define MW_RACE_COUNTDOWN_H
#include <stdbool.h>
#include <stdint.h>
/* Numeric state of original Countdown. Time is the original pause-aware
   4000Hz tick, not OS wall time. Keep advancing the display after GO. */
typedef struct {int32_t value;uint32_t second_tick;} MwRaceCountdown;
typedef struct {
    uint32_t animation;
    int32_t number;
    bool number_present,go_text,countdown_done,start_sound;
    bool driver_controls_present,driver_controls_locked;
    bool input_lock_present,input_locked;
} MwRaceCountdownCommands;
void mw_race_countdown_init(MwRaceCountdown *);
/* Original BeginCountdown also requests input lock; caller commits that action
   only after its actual original frontend/controller admission. */
bool mw_race_countdown_begin(MwRaceCountdown *,MwRaceCountdownCommands *);
/* frontend_ready means all original group/main/shadow references are present.
   Commands represent actual original UI/message/controller boundaries. This
   does not synthesize audio success or finish a race. 0 and INT32_MAX are
   original invalid/paused clock sentinels. Arithmetic preserves tick wrapping. */
bool mw_race_countdown_update(MwRaceCountdown *,uint32_t source_tick,
    bool frontend_ready,MwRaceCountdownCommands *);
bool mw_race_countdown_seconds(const MwRaceCountdown *,uint32_t source_tick,float *);
#endif
