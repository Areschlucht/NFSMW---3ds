#ifndef MW_ORIGINAL_ROAD_WALKER_H
#define MW_ORIGINAL_ROAD_WALKER_H
#include "mw_original_ai_roads.h"
#include "mw_original_road_grid.h"
typedef struct {float cost;MwOriginalAIPathSpot spot;float position[3];} MwOriginalRoadStart;
/* Caller-owned reusable acquisition scratch. No allocation during a search.
   seen_bytes must cover all original segment indices; insufficient start
   capacity rejects execution rather than discarding original candidates. */
typedef struct {
 const MwOriginalRoadNetwork *network;
 const MwOriginalRoadGrid *grid;
 unsigned char *seen;size_t seen_bytes;
 MwOriginalRoadStart *starts;size_t start_capacity;
 void *workspace;size_t workspace_bytes;
} MwOriginalRoadWalker;
size_t mw_original_road_walker_workspace_bytes(void);
size_t mw_original_road_walker_workspace_alignment(void);
/* Same original sort/traversal/scoring after actual candidate projection.
   Input records are sorted in place; output publishes only after success.
   Convenience entry allocates temporary workspace; production uses _work. */
bool mw_original_road_walk_candidates(const MwOriginalRoadNetwork *,MwOriginalRoadStart *,size_t,
 const float position[3],const float direction[3],float near_distance,float far_distance,
 int16_t previous_segment,int16_t previous_node,bool racing,MwOriginalAIPathSpot spots[3],bool *found);
bool mw_original_road_walk_candidates_work(const MwOriginalRoadNetwork *,MwOriginalRoadStart *,size_t,
 const float position[3],const float direction[3],float near_distance,float far_distance,
 int16_t previous_segment,int16_t previous_node,bool racing,void *workspace,size_t bytes,
 MwOriginalAIPathSpot spots[3],bool *found);
/* Signature matches the actual UpdateRoads required walker operation. */
bool mw_original_road_walk(void *,const float position[3],const float direction[3],
 float near_distance,float far_distance,int16_t previous_segment,int16_t previous_node,
 bool racing,MwOriginalAIPathSpot spots[3],bool *found);
#endif
