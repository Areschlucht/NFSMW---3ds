#ifndef MW_OPPONENT_SELECTION_H
#define MW_OPPONENT_SELECTION_H
#include "mw_race_ai.h"
enum { MW_OPPONENT_POOL_MAX=256, MW_OPPONENT_UNIQUE_MAX=2 };
typedef struct {const unsigned char *data;size_t bytes;uint32_t count,rows_at,strings_at;} MwOpponentPool;
typedef struct {uint32_t physical_key,model_key;const char *model;bool random_opponent;float stock[3],maximum[3];} MwOpponentCandidate;
/* Borrowed source-bound cache, constructed by original Physics::Info::Init. */
bool mw_opponent_pool_open(MwOpponentPool *,const void *,size_t);
bool mw_opponent_pool_get(const MwOpponentPool *,unsigned,MwOpponentCandidate *);
bool mw_opponent_pool_find(const MwOpponentPool *,uint32_t physical_key,MwOpponentCandidate *);
/* Original bSetRandomSeed: stores the input and warms up with bRandom(1).
   Normal source startup supplies low32(OSGetTick)+0x12345678; replay supplies
   its recorded raw seed. The 3DS caller supplies its real platform tick. */
uint32_t mw_opponent_seed_reset(uint32_t raw_seed);
uint32_t mw_opponent_seed_from_ticker(uint32_t ticker);
/* Actual source performance candidate intersection + RandomOpponent filter,
   full-range swap shuffle and first two unique types. Zero candidates fails
   atomically. performance is the actual current player rating, not a car tier. */
bool mw_opponent_select(const MwOpponentPool *,const float performance[3],
    uint32_t *seed,MwOpponentCandidate selected[MW_OPPONENT_UNIQUE_MAX],unsigned *count);
/* Current app has no upgrade purchases: actual source stock rating for its
   physical key is used here. Upgraded cars must call select with actual current
   computed ratings instead. Assignment preserves original actor order and
   cycles the selected2types as the original racer initialization does. */
bool mw_opponent_select_stock_race(const MwOpponentPool *,const MwRaceAIPack *,
    uint32_t event,uint32_t player_physical_key,uint32_t *seed,MwRaceAISelection *);
#endif
