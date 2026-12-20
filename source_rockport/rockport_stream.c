#include "rockport_stream.h"
#include <string.h>

void rockport_stream_changed(RockportStreamCache *cache, StreamedWorld *world)
{
    cache->valid = false;
    streamed_world_invalidate_instances(world);
}

StreamedWorldResult rockport_stream_prepare(RockportStreamCache *cache, StreamedWorld *world,
    WorldCollisionRuntime *collision, float x, float y, const StreamedWorldView *view,
    bool (*refresh)(void))
{
    cache->collision_error = 0;
    StreamedWorldResult result = streamed_world_prepare(world, x, y, view);
    if (result != STREAMED_WORLD_OK) return result;

    uint16_t sections[ROCKPORT_SECTION_CAPACITY];
    size_t count = 0;
    result = streamed_world_sections(world, sections, ROCKPORT_SECTION_CAPACITY, &count);
    if (result != STREAMED_WORLD_OK) return result;
    if (cache->valid && collision->ready && count == cache->count &&
        !memcmp(sections, cache->sections, count * sizeof(*sections)))
        return STREAMED_WORLD_OK;

    /* Activation can compact the arena before physics rebuilds its lookup.
       Publish the cache key only after both operations succeed. */
    cache->valid = false;
    WorldCollisionAdmission admission;
    cache->collision_error = world_collision_runtime_activate(collision, sections, count, &admission);
    if (cache->collision_error || !refresh()) return STREAMED_WORLD_IO;
    memcpy(cache->sections, sections, count * sizeof(*sections));
    cache->count = count;
    cache->valid = true;
    return STREAMED_WORLD_OK;
}
