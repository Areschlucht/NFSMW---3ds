#ifndef MW_CAREER_PROGRESSION_H
#define MW_CAREER_PROGRESSION_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct {const unsigned char *data;size_t bytes;uint32_t refs;} MwCareerProgressionPack;
typedef struct {
    uint32_t key,index,required_wins,required_challenges,required_bounty;
    uint32_t world_first,world_count,boss_first,boss_count,initial_first,initial_count;
} MwCareerBin;
typedef struct {uint32_t key,cash_value;} MwCareerProgressionRace;
enum {MW_CAREER_RACES_WORLD=0,MW_CAREER_RACES_BOSS=1,MW_CAREER_RACES_INITIAL=2};
/* NCP1 is source-bound data, not a complete career interpreter. All views
   borrow immutable validated bytes. Failure leaves outputs unchanged. */
bool mw_career_progression_open(MwCareerProgressionPack *,const void *,size_t);
bool mw_career_progression_bin(const MwCareerProgressionPack *,unsigned bin_index,MwCareerBin *);
bool mw_career_progression_race(const MwCareerProgressionPack *,unsigned bin_index,
    unsigned list,unsigned index,MwCareerProgressionRace *);
/* Original check_rival script: actual Bin getters and player total bounty,
   compared against all three thresholds. This does not count/award wins,
   produce police bounty, complete milestones, or unlock races on its own. */
bool mw_career_progression_rival_ready(const MwCareerBin *,uint32_t wins,
    uint32_t challenges,uint32_t total_bounty);
/* Exact source initially-unlocked targets. Bin unlock_races enumerates
   engage.RaceTriggers in order and unlocks only InitiallyUnlocked==true. */
bool mw_career_progression_initial(const MwCareerProgressionPack *,unsigned bin_index,uint32_t event);
#endif
