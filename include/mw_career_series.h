#ifndef MW_CAREER_SERIES_H
#define MW_CAREER_SERIES_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct {const unsigned char *data;size_t bytes;uint32_t crc,count;} MwCareerSeriesPack;
typedef enum {MW_SERIES_SPECIAL_FINALIZATION=1,MW_SERIES_DISABLE_RACE_BARRIERS,MW_SERIES_ENABLE_BIN_BARRIERS,MW_SERIES_SET_ROAMING,MW_SERIES_RUN_ACTIVITY} MwCareerSeriesAction;
typedef struct {MwCareerSeriesAction action;uint32_t argument;} MwCareerSeriesCommand;
typedef struct {MwCareerSeriesCommand commands[4];unsigned count;bool running_postrace,running_postrace_written;} MwCareerSeriesTransition;
bool mw_career_series_open(MwCareerSeriesPack *,const void *,size_t);
bool mw_career_series_next(const MwCareerSeriesPack *,uint32_t event,uint32_t *target);
/* Original basicrace.done StateEnter. CareerRace/Abandoned/RunningPostRace
   belong to the actual activity CONTEXT. No win-counter/array-index inference.
   Commands require real corresponding world/activity owners; successful plan
   creation alone does not mean that finalization or an activity was consumed. */
bool mw_career_series_done(const MwCareerSeriesPack *,uint32_t event,bool career_context,bool abandoned,bool running_postrace,MwCareerSeriesTransition *);
#endif
