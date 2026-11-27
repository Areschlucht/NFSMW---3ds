#ifndef MW_RACE_SESSION_H
#define MW_RACE_SESSION_H
#include "mw_alias.h"
#include "mw_event_catalog.h"
#include "mw_race_knockout.h"
typedef enum { MW_SESSION_IDLE,MW_SESSION_LOADING,MW_SESSION_READY,MW_SESSION_RUNNING,
    MW_SESSION_PAUSED,MW_SESSION_FINISHED,MW_SESSION_CANCELLED,
    MW_SESSION_KNOCKOUT_PENDING,MW_SESSION_KNOCKED_OUT } MwRaceSessionPhase;
typedef struct {
    MwRaceSessionPhase phase;
    uint32_t alias_id,event_key;
    uintptr_t player_actor;
    MwEventNode source_start;
    MwRaceRoute route;
    MwRaceProgress progress;
    uint32_t checkpoint_keys[1024];
    int32_t original_type;
    MwRaceKnockoutParameters knockout;
    uintptr_t knockout_actors[MW_RACE_KNOCKOUT_MAX_RACERS];
    MwRaceProgress *knockout_progress[MW_RACE_KNOCKOUT_MAX_RACERS];
    bool *knockout_flags[MW_RACE_KNOCKOUT_MAX_RACERS];
    uint32_t knockout_pending_lap;
    bool knockout_admitted,knockout_final;
} MwRaceSession;
/* Startup-only listing of source courses with supported progress rules.
   This is preparation eligibility, not a claim that an event can start. */
bool mw_race_session_courses(const MwEventCatalog *,bool localized_only,uint32_t *,size_t,size_t *);
/* Native port lifecycle, not a recovered original career interpreter. Initialize
   to zero. Only P2P/circuit are supported; other source rules remain unimplemented.
   Session owns its ordered keys, and must not be copied/moved after preparation. */
bool mw_race_session_prepare(MwRaceSession *,const MwEventCatalog *,uint32_t,const MwAliasStore *,uintptr_t);
bool mw_race_session_prepare_knockout(MwRaceSession *,const MwEventCatalog *,
    const MwRaceKnockoutParameters *,const MwAliasStore *,uintptr_t);
/* Register real, fully admitted native player/NPCs before start. Player is
   roster0, subsequent identities must match the exact source Opponents keys.
   No missing actor/model/collision may be represented by an invented slot. */
bool mw_race_session_knockout_admit(MwRaceSession *,const MwRaceKnockoutParticipant *,size_t);
/* Call for EACH admitted player or NPC lap crossing, in chronological order,
   after that actor's actual progress advanced. A player lap/finish pauses this
   session at KNOCKOUT_PENDING until this transaction succeeds. All external
   elimination/notification effects must stage through hooks. Bound native
   progress/knocked flags commit only after all source requests succeed; failure
   restores all bindings. Final player finish additionally requires one survivor.
   This supplies no missing original AI/narrowphase or fabricated race rank. */
bool mw_race_session_knockout_lap(MwRaceSession *,uintptr_t completed_actor,
    uint32_t finished_lap,const MwRaceKnockoutParticipant *,size_t,
    const MwRaceKnockoutHooks *,MwRaceKnockoutOutcome *);
/* All three admissions must be confirmed for THIS event. No implicit fallback
   for missing collision, renderer or event activation data. */
bool mw_race_session_admit(MwRaceSession *,bool render_ready,bool collision_ready,bool activation_ready);
/* Caller starts after its countdown/intro policy completes. No movie auto-skip. */
bool mw_race_session_start(MwRaceSession *);
bool mw_race_session_pause(MwRaceSession *);
bool mw_race_session_resume(MwRaceSession *);
bool mw_race_session_tick(MwRaceSession *,uint64_t delta_us);
/* Call only for an authoritative trigger-entry notification. This API supplies
   no point/radius detector or original actor-shape implementation. */
MwRaceEvent mw_race_session_enter(MwRaceSession *,uintptr_t actor,uint32_t gate);
bool mw_race_session_cancel(MwRaceSession *);
#endif
