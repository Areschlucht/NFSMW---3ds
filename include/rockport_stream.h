#ifndef ROCKPORT_STREAM_H
#define ROCKPORT_STREAM_H
#include "streamed_world.h"
#include "world_collision_runtime.h"

enum { ROCKPORT_SECTION_CAPACITY = 147 };
typedef struct {
    uint16_t sections[ROCKPORT_SECTION_CAPACITY];
    size_t count;
    bool valid;
    int collision_error;
} RockportStreamCache;

/* World activation controls both visible instances and physics groups.
   Switching event snapshots must invalidate both, even at the same position. */
void rockport_stream_changed(RockportStreamCache *, StreamedWorld *);
StreamedWorldResult rockport_stream_prepare(RockportStreamCache *, StreamedWorld *,
    WorldCollisionRuntime *, float x, float y, const StreamedWorldView *, bool (*refresh)(void));
#endif
