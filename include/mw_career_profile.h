#ifndef MW_CAREER_PROFILE_H
#define MW_CAREER_PROFILE_H
#include "mw_career_garage.h"
#include "mw_career_ledger.h"
#include "mw_career_rivals.h"
#include "mw_career_series.h"
#include "mw_shop_awards.h"
#include "mw_upgrade_parts.h"
#include "mw_performance_bank.h"
enum {MW_CAREER_PROFILE_LEGACY_SAVE_BYTES=22528,MW_CAREER_PROFILE_V2_SAVE_BYTES=23104,MW_CAREER_PROFILE_SAVE_BYTES=23552};
typedef struct {
    MwCareerGarageSources garage;
    const MwCareerProgressionPack *progression;
    const MwCareerSeriesPack *series; /* optional for pre-chain native saves */
    const MwCareerRivalsPack *rivals; /* optional for pre-inbox native saves */
    const MwShopBaseline *baseline; /* paired optional original unlock sources */
    const MwShopAwards *awards;
    const MwShopPrices *prices; /* all three performance sources or none */
    const MwUpgradeParts *upgrade_parts;
    const MwPerformanceBank *performance;
} MwCareerProfileSources;
typedef struct {
    MwCareerLedger ledger;
    MwCareerRewardState rewards;
    MwCareerGarage garage;
    uint64_t generation;
    uint32_t source_prng;
    bool rewards_present;
    uint32_t rivals_crc,challenge_inbox,challenge_read;
    uint32_t series_crc,pending_event,pending_activity,pending_context,finished_placing;
    uint64_t pending_run;
    MwShopUnlockBank unlocks;
    uint32_t unlock_baseline_crc,unlock_awards_crc,unlock_entered_mask;
    bool unlocks_present,unlock_initial_pending;
    uint32_t performance_prices_crc,performance_parts_crc,performance_bank_crc,performance_car_mask;
    uint8_t performance_levels[MW_CAREER_GARAGE_CARS][MW_PERFORMANCE_TYPES];
    bool performance_present;
} MwCareerProfile;
typedef struct {
    uint32_t physical_key,installed_level,maximum,global_unlock_level,cost;
    bool unlocked,already_installed;
} MwCareerPerformanceQuote;
/* Ordinary career factory-car performance packages only. No stock0/Junkman,
   inventory/free-reinstall, trade-in or refund behavior is invented. Actual
   source global price level is GLOBAL_MAX - carMaximum + requestedLevel. */
bool mw_career_profile_performance_quote(const MwCareerProfile *,const MwCareerProfileSources *,
    uint32_t handle,uint32_t source_type,uint32_t requested_level,MwCareerPerformanceQuote *);
/* Root must actually be in the admitted shop. The complete candidate source
   physical profile must be admitted by the app before the trial is persisted
   and published. Logical purchase is full source cost, with no performance
   trade-in; already installed selection is rejected without another debit.
   Failure preserves both trial and prepared profile. */
bool mw_career_profile_buy_performance(const MwCareerProfile *,const MwCareerProfileSources *,
    uint32_t handle,uint32_t source_type,uint32_t requested_level,MwCareerProfile *trial,MwPerformanceProfile *prepared);
/* Full saved recipe for rendering/physics admission or a later car switch. */
bool mw_career_profile_performance(const MwCareerProfile *,const MwCareerProfileSources *,uint32_t handle,MwPerformanceProfile *);
/* Construct only after actual first purchase, with source flags/RNG snapshot.
   All old opening/ledger/reward files remain untouched. Runtime rendering and
   source physics must consume selected ownership's complete recipe. */
bool mw_career_profile_start(MwCareerProfile *,const MwCareerProfileSources *,const MwCareer *opening,uint32_t source_special_flags,uint32_t source_prng);
/* Actual initial uiRepSheetRivalBio construction admits EEnterBin16->15.
   New source-owned bank only; old saves with missing history are not inferred.
   Caller must admit that biography and atomically save this trial before
   publishing it. Repeated entry is rejected without modifying output. */
bool mw_career_profile_enter_initial_bin(const MwCareerProfile *,const MwCareerProfileSources *,MwCareerProfile *trial);
/* Caller supplies a distinct trial object at a stable address (prefer static/
   heap storage on3DS). Failure leaves trial unchanged. Persist complete trial
   atomically then publish it. No external acceptance callback is substituted
   for logical garage ownership, inventory or cash mutations. */
bool mw_career_profile_begin_race(const MwCareerProfile *,const MwCareerProfileSources *,uint32_t event,MwCareerProfile *trial,uint64_t *run);
/* Persist original RaceDone context and exact source Activity.Run target before
   reversible world commands. No next asset admission happens in these APIs.
   A queued target is cleared only by begin_race for that exact admitted target,
   or acknowledge_roam for a SET_ROAMING command after actual world restoration.
   Failed admission/reload leaves source event/run/prize intact and queued. */
bool mw_career_profile_queue_done(const MwCareerProfile *,const MwCareerProfileSources *,bool career_context,bool abandoned,bool running_postrace,MwCareerProfile *trial);
bool mw_career_profile_pending_transition(const MwCareerProfile *,const MwCareerProfileSources *,MwCareerSeriesTransition *);
bool mw_career_profile_acknowledge_roam(const MwCareerProfile *,const MwCareerProfileSources *,MwCareerProfile *trial);
bool mw_career_profile_cancel_race(const MwCareerProfile *,const MwCareerProfileSources *,MwCareerProfile *trial);
bool mw_career_profile_finish_race(const MwCareerProfile *,const MwCareerProfileSources *,uint64_t run,uint32_t event,unsigned placing,unsigned controller,unsigned mode,MwCareerProfile *trial,MwCareerLedgerResult *);
/* Actual source-owner notifications only; these helpers do not manufacture
   milestones, pursuit bounty, rival SMS or next-bin world activation. */
bool mw_career_profile_source_progress(const MwCareerProfile *,const MwCareerProfileSources *,unsigned bin,uint32_t challenges,uint32_t total_bounty,MwCareerProfile *trial);
bool mw_career_profile_rival_unlocked(const MwCareerProfile *,const MwCareerProfileSources *,MwCareerProfile *trial);
/* Actual generic rival state entry: queues its original challenge SMS and
   unlocks source boss races in ONE transaction. Inbox is this source subset;
   it does not pretend to implement unrelated150-slot SMS/voice scheduling. */
bool mw_career_profile_deliver_challenge(const MwCareerProfile *,const MwCareerProfileSources *,MwCareerProfile *trial);
bool mw_career_profile_read_challenge(const MwCareerProfile *,const MwCareerProfileSources *,unsigned bin,MwCareerProfile *trial);
bool mw_career_profile_accept_rival_done(const MwCareerProfile *,const MwCareerProfileSources *,MwCareerProfile *trial);
bool mw_career_profile_claim_reward(const MwCareerProfile *,const MwCareerProfileSources *,unsigned slot,MwCareerProfile *trial,MwCareerRewardCommand *);
bool mw_career_profile_confirm_rewards(const MwCareerProfile *,const MwCareerProfileSources *,bool autosave_required,MwCareerProfile *trial);
/* Source completed media/autosave/flow acknowledgment, never a fallback for a
   missing asset. MARKERS requires confirm_rewards and cannot use this API. */
bool mw_career_profile_flow_finished(const MwCareerProfile *,const MwCareerProfileSources *,bool autosave_required,MwCareerProfile *trial);
/* Logical current-car selection only, after actual full selected recipe has
   been admitted for render/physics by the caller; unavailable during races. */
bool mw_career_profile_select_car(const MwCareerProfile *,const MwCareerProfileSources *,uint32_t handle,MwCareerProfile *trial);
enum { MW_IMPOUND_NONE,MW_IMPOUND_BUST,MW_IMPOUND_ESCAPE };
unsigned mw_impound_strikes(const MwCareerProfile *,uint32_t handle);
bool mw_impound_locked(const MwCareerProfile *,uint32_t handle);
/* Apply exactly once to the trial produced by source_progress, before saving. */
bool mw_impound_event(MwCareerProfile *trial,int event);
typedef struct { uint32_t fee; bool marker; } MwReleaseQuote;
bool mw_impound_quote(const MwCareerProfile *,uint32_t handle,MwReleaseQuote *);
bool mw_impound_release(const MwCareerProfile *,const MwCareerProfileSources *,uint32_t handle,MwCareerProfile *trial);
bool mw_career_profile_valid(const MwCareerProfile *,const MwCareerProfileSources *);
/* One Alias-bound versioned source-checked NPS1 envelope embeds NCL, NRW and
   complete garage. One atomic file transaction covers reward+wallet+ownership.
   Readers reject partial/mismatched components without mutating the output. */
bool mw_career_profile_save(const MwCareerProfile *,const MwCareerProfileSources *,void *,size_t);
bool mw_career_profile_load(MwCareerProfile *,const MwCareerProfileSources *,uint32_t alias_id,const void *,size_t);
#endif
