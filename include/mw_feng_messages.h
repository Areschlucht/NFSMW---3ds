#ifndef MW_FENG_MESSAGES_H
#define MW_FENG_MESSAGES_H
#include "mw_feng_package.h"

/* Borrowed immutable original tag/record spans; no allocation, queue, platform
 * effects, pointer fixups or renderer. Failed lookup/open calls preserve out. */
typedef struct { MwFengSpan tags; uint32_t response_count,command_count; } MwFengMessageTable;
typedef struct { MwFengSpan tags; uint32_t message_id,command_count; } MwFengResponse;
typedef struct { MwFengSpan tags; uint32_t list_count; } MwFengTargets;
typedef struct { MwFengSpan guids; uint32_t message_id,count; } MwFengTargetList;
typedef struct { MwFengSpan records; uint32_t count; int32_t length_time_units; } MwFengEvents;
typedef struct { uint32_t message_id,target,time_units; } MwFengEvent;

typedef enum {
    MW_FENG_COMMAND_ACTION = 0,
    MW_FENG_COMMAND_CONDITION = 1,
    MW_FENG_COMMAND_NOOP = 2,
    MW_FENG_COMMAND_UNSUPPORTED = 3
} MwFengCommandKind;
typedef struct {
    uint32_t id,parameter,target;
    const char *string_parameter;
    size_t string_bytes; /* Excludes NUL; zero for integer parameters. */
    MwFengCommandKind kind;
} MwFengCommand;
typedef enum {
    MW_FENG_MESSAGES_OK = 0,
    MW_FENG_MESSAGES_INVALID = 1,
    MW_FENG_MESSAGES_UNSUPPORTED = 2,
    MW_FENG_MESSAGES_STOPPED = 3
} MwFengMessagesStatus;
typedef bool (*MwFengCommandVisitor)(void *,const MwFengCommand *);
typedef bool (*MwFengCurrentScript)(void *,uint32_t *script_id);
typedef bool (*MwFengEventVisitor)(void *,const MwFengEvent *);

/* Missing optional MsgR/PkgR/Targ/EV becomes a valid empty table/list. */
bool mw_feng_package_messages(const MwFengPackage *,MwFengMessageTable *);
bool mw_feng_object_messages(const MwFengObject *,MwFengMessageTable *);
bool mw_feng_package_targets(const MwFengPackage *,MwFengTargets *);
bool mw_feng_response_find(const MwFengMessageTable *,uint32_t message_id,MwFengResponse *);
bool mw_feng_response_command(const MwFengResponse *,uint32_t index,MwFengCommand *);
bool mw_feng_targets_find(const MwFengTargets *,uint32_t message_id,MwFengTargetList *);
bool mw_feng_target_guid(const MwFengTargetList *,uint32_t index,uint32_t *guid);

/* Raw authored commands include condition markers and explicit unsupported
 * IDs. Dispatch evaluates original nested IF/ELSE/ENDIF with caller-provided
 * current-script state; it emits only selected actions and skips original
 * command260's no-op. Effects and script existence checks remain caller-owned.
 * A visitor may stop; prior callbacks are not rolled back. Unknown executed
 * commands and absent conditional state return UNSUPPORTED, never guessed. */
MwFengMessagesStatus mw_feng_response_visit(const MwFengResponse *,MwFengCommandVisitor,void *);
MwFengMessagesStatus mw_feng_response_dispatch(const MwFengResponse *,MwFengCurrentScript,
                                              MwFengCommandVisitor,void *);

bool mw_feng_script_events(const MwFengScriptView *,MwFengEvents *);
bool mw_feng_event(const MwFengEvents *,uint32_t index,MwFengEvent *);
/* Exact original IssueScriptMessages interval: signed to<from emits nothing;
 * otherwise unsigned event times in [from,to), including to when it equals the
 * script length. Units are original1200/second. Raw destination words retained;
 * caller handles synchronous game notifications, queues and active-button event.
 * Events are visited in their authored order; callbacks do not advance a player. */
MwFengMessagesStatus mw_feng_events_visit(const MwFengEvents *,int32_t from,int32_t to,
                                         MwFengEventVisitor,void *);
#endif
