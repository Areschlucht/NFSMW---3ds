#ifndef MW_BODY_OBJECT_GRID_H
#define MW_BODY_OBJECT_GRID_H
#include "mw_body_object_collision.h"
enum {MW_BODY_OBJECT_GRID_CAPACITY=64,MW_BODY_OBJECT_GRID_PAIRS=2016};
typedef struct {float value,previous_value;int16_t previous,next;} MwBodyObjectGridNode;
typedef struct {MwBodyObjectOwner *owner;const MwBodyObjectActor *actor;uint32_t entity;bool registered;} MwBodyObjectGridSlot;
typedef struct {
 MwBodyObjectGridNode nodes[MW_BODY_OBJECT_GRID_CAPACITY*4];
 MwBodyObjectGridSlot slots[MW_BODY_OBJECT_GRID_CAPACITY];
 int16_t heads[2];bool initialized;
} MwBodyObjectGrid;
typedef struct {uint8_t source_index;MwBodyObjectOwner *owner;const MwBodyObjectActor *actor;} MwBodyObjectGridBody;
typedef struct {uint8_t a,b;} MwBodyObjectGridPair;
typedef struct {size_t pairs;unsigned x_cost,z_cost;bool x_axis;} MwBodyObjectGridResult;
void mw_body_object_grid_init(MwBodyObjectGrid *);
/* Actual constructor802330B4..E0 registration: source initial position and
   sqrt(dot(RBComplexParams.fdimension,fdimension)), before child geometry is
   created. Later UpdateGrid uses the complete primitive-list radius instead.
   Source AssignSlot index must be stable and unique. */
int mw_body_object_grid_register(MwBodyObjectGrid *,uint8_t source_index,
 MwBodyObjectOwner *,const MwBodyObjectActor *,const float source_position[3],
 float source_initial_radius);
/* Original RBGrid.Add/Remove and RigidBody.UpdateGrid/Update pair traversal.
   bodies is the COMPLETE actual source RigidBody list order for this tick,
   AFTER every owner OnBeginFrame, BEFORE any object pair/OnEndFrame. Stable
   source_index is the original64-slot Volatile body index; no visual ordering.
   Missing former owners are removed; reuse is identified by actual entity key.
   Reproduces source endpoint insertion ties, historical-value insertion sort,
   previous-adjacency cost choice (ties choose Z), and ordered pair orientation.
   Clears original world/object collision flags4/8 for all supplied bodies.
   Returns0 or negative invalid/budget; grid/body flags transactionally published.
   Pair processing must serialize this order before every owner's OnEndFrame.
   Articulation, ECollision dispatch and world OBB registration are distinct owners. */
int mw_body_object_grid_update(MwBodyObjectGrid *,const MwBodyObjectGridBody *,size_t,
 MwBodyObjectGridPair *,size_t,MwBodyObjectGridResult *);
#endif
