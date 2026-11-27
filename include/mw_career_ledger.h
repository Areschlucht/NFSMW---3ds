#ifndef MW_CAREER_LEDGER_H
#define MW_CAREER_LEDGER_H
#include "mw_career_progression.h"
enum {MW_CAREER_LEDGER_WINS=256,MW_CAREER_LEDGER_SAVE_BYTES=2048};
typedef enum {MW_LEDGER_ROAM,MW_LEDGER_RIVAL_DONE,MW_LEDGER_MARKERS,
    MW_LEDGER_REGION_UNLOCK,MW_LEDGER_AUTOSAVE,MW_LEDGER_RIVAL_BIO,
    MW_LEDGER_BLACKLIST_MOVIE,MW_LEDGER_RAPSHEET_MOVIE,MW_LEDGER_FLOW_EXIT} MwCareerLedgerPhase;
typedef struct {
    uint32_t alias_id,pack_crc,current_bin,cash,total_bounty;
    uint32_t won_count,won[MW_CAREER_LEDGER_WINS];
    uint32_t completed_challenges[16],boss_placements[16];
    uint32_t entered_mask,done_mask,rival_unlocked_mask;
    MwCareerLedgerPhase phase;
    uint32_t flow_bin,special_flags;
    uint64_t run_serial,active_run;
    uint32_t active_event;
    bool result_finished,cash_latched;
} MwCareerLedger;
typedef struct {
    uint32_t unique_world_wins,completed_challenges,total_bounty;
    uint32_t required_wins,required_challenges,required_bounty,boss_placements,boss_count;
    bool rival_ready,rival_unlocked,bin_done;
} MwCareerLedgerSummary;
typedef struct {uint32_t cash_awarded;bool first_event_win,bin_done;} MwCareerLedgerResult;
/* Begin only AFTER actual opening purchase, with its real remaining balance.
   Separate sidecar: this module never overwrites/migrates an existing NCS save. */
bool mw_career_ledger_start(MwCareerLedger *,const MwCareerProgressionPack *,uint32_t alias_id,uint32_t cash,uint32_t source_special_flags);
bool mw_career_ledger_summary(const MwCareerLedger *,const MwCareerProgressionPack *,unsigned bin,MwCareerLedgerSummary *);
bool mw_career_ledger_event_available(const MwCareerLedger *,const MwCareerProgressionPack *,uint32_t event);
bool mw_career_ledger_begin_race(MwCareerLedger *,const MwCareerProgressionPack *,uint32_t event,uint64_t *run);
bool mw_career_ledger_cancel_race(MwCareerLedger *);
/* Accept only actual local career result/ranking. run comes from begin_race;
   exactly one successful result per run. Later runs may pay the same event
   again; a duplicate finish within one run cannot award or advance twice. */
bool mw_career_ledger_finish_race(MwCareerLedger *,const MwCareerProgressionPack *,
    uint64_t run,uint32_t event,unsigned placing,unsigned local_controller,
    unsigned original_mode,MwCareerLedgerResult *);
/* Actual source RefreshProgress counts and player bounty/profile observations,
   never estimates from distance/time/race rewards. Missing producers do not
   grant these. Snapshot may include completed normal milestones AND speedtraps. */
bool mw_career_ledger_source_progress(MwCareerLedger *,unsigned bin,uint32_t completed_challenges,uint32_t total_bounty);
bool mw_career_ledger_source_wallet(MwCareerLedger *,uint32_t cash);
/* Call AFTER real check_rival transition/SMS/rival state entry is consumed. */
bool mw_career_ledger_rival_unlocked(MwCareerLedger *,const MwCareerProgressionPack *);
/* Original rival-accept UI issues EEnterBin(CurrentBin-1), then StartFlow(1).
   Here that transition requires actual completed-bin state and explicit Accept.
   New-bin activation/milestone/speedtrap/baseline effects must be admitted by
   caller before committing its ledger copy. Final bin1 remains story-owned. */
bool mw_career_ledger_accept_rival_done(MwCareerLedger *,const MwCareerProgressionPack *);
/* Actual reward card/region/autosave/bio/movie/exit acknowledgment, or explicit source
   accepted skip. Media/award failure must not call this. Original MC gate is
   MemoryCard::ShouldDoAutoSave(false); never fabricate a successful save. */
bool mw_career_ledger_flow_finished(MwCareerLedger *,bool autosave_required);
const char *mw_career_ledger_flow_asset(const MwCareerLedger *,char *buffer,size_t);
bool mw_career_ledger_save(const MwCareerLedger *,const MwCareerProgressionPack *,void *,size_t);
bool mw_career_ledger_load(MwCareerLedger *,const MwCareerProgressionPack *,uint32_t alias_id,const void *,size_t);
#endif
