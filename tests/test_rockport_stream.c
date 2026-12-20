#include "rockport_stream.h"
#include <assert.h>

static int loads, invalidations, refreshes;
static bool refresh_ok = true;
static int collision_result;
static uint16_t section = 141;
static WorldCollisionRuntime collision;
static RockportStreamCache cache;

void streamed_world_invalidate_instances(StreamedWorld *w) { ++invalidations; }
StreamedWorldResult streamed_world_prepare(StreamedWorld *w, float x, float y,
                                            const StreamedWorldView *view)
{
    return STREAMED_WORLD_OK;
}
StreamedWorldResult streamed_world_sections(const StreamedWorld *w, uint16_t *ids,
                                             size_t capacity, size_t *count)
{
    assert(capacity);
    *count = 1;
    ids[0] = section;
    return STREAMED_WORLD_OK;
}
int world_collision_runtime_activate(WorldCollisionRuntime *w, const uint16_t *ids,
                                     size_t count, WorldCollisionAdmission *out)
{
    assert(count == 1 && ids[0] == section);
    ++loads;
    w->ready = !collision_result;
    return collision_result;
}
static bool refresh(void)
{
    ++refreshes;
    return refresh_ok;
}
static StreamedWorldResult frame(void)
{
    return rockport_stream_prepare(&cache, NULL, &collision, 0, 0, NULL, refresh);
}
int main(void)
{
    assert(frame() == STREAMED_WORLD_OK && loads == 1);
    assert(frame() == STREAMED_WORLD_OK && loads == 1);
    rockport_stream_changed(&cache, NULL);
    assert(invalidations == 1 && !cache.valid);
    assert(frame() == STREAMED_WORLD_OK && loads == 2 && refreshes == 2);
    section = 142;
    refresh_ok = false;
    assert(frame() == STREAMED_WORLD_IO && !cache.valid);
    section = 141;
    refresh_ok = true;
    assert(frame() == STREAMED_WORLD_OK && loads == 4);
    collision_result = -1;
    section = 143;
    assert(frame() == STREAMED_WORLD_IO && cache.collision_error == -1 && refreshes == 4);
    collision_result = 0;
    assert(frame() == STREAMED_WORLD_OK && !cache.collision_error && refreshes == 5);
}
