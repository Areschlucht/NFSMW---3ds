#ifndef MW_WHEEL_WORLD_H
#define MW_WHEEL_WORLD_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "mw_world_cache.h"
#include "mw_vehicle_dynamics.h"
/* Original WCollisionTri numeric layout. surface_key replaces the relocated
 * Attrib pointer with the unchanged source collection identity. */
typedef struct {
 float point0[3]; uint32_t surface_key;
 float point1[3]; uint32_t flags;
 float point2[3]; uint8_t surface_index,attributes; uint16_t reserved;
} MwWheelWorldTriangle;
typedef struct {
 MwWheelWorldTriangle face;
 uint32_t flags; /* original valid/miss/usage packed word */
 float y_offset;
 uint32_t surface_key;
} MwWheelWorldPosition;
typedef struct { uint32_t key; float lateral_grip,drive_grip,rolling_resistance,stick; } MwWheelWorldSurface;
typedef struct {
 MwWheelWorldPosition position;
 float plane[4];
 uint32_t sticky_surface_key;
 float surface_stick;
} MwWheelWorldWheel;
typedef struct {
 MwWheelWorldWheel wheels[4];
 const MwWheelWorldTriangle *triangles; size_t triangle_count;
 const MwWheelWorldSurface *surfaces; size_t surface_count;
 float radii[4],previous_compression[4],seconds,body_height;
 uint32_t unknown_surface_key;
 bool use_cache,original_cache_order;
} MwWheelWorld;
/* Source NWS1 surface catalogue; copies bounded scalars into caller storage.
 * Return0 success, -1 malformed, -2 capacity. No borrowed buffer or I/O. */
int mw_wheel_world_surfaces_open(const void *,size_t,MwWheelWorldSurface *,size_t,
 size_t *count,uint32_t *unknown_key);
/* Original GetTriList802F4CD0, flat preallocated equivalent of its face blocks.
 * Preserves cache/node/strip order; source material identities remain keys.
 * Return0 success, -1 malformed/unsupported CI, -2 capacity. No partial
 * triangle_count is admitted on failure. Cache original_order is required. */
int mw_wheel_world_build_triangles(const MwWorldCacheList *,const float center[3],
 float radius,MwWheelWorldTriangle *,size_t capacity,size_t *triangle_count);
/* Bounded numeric WWorldPos::Update (80308B8C) and its ORIGINAL tri-list
 * FindClosestFace (80308560), retaining face and plane across calls. A valid
 * previous face may survive a miss while material becomes source unknown.
 * Return 1 valid, 0 genuine miss, -1 malformed. No I/O or allocation. */
int mw_wheel_world_position_update(MwWheelWorldPosition *,float plane[4],
 const MwWheelWorldTriangle *,size_t,const float point[3],bool use_cache,
 bool keep_valid,uint32_t unknown_surface_key);
/* Compatible with MwVehicleDynamicsHooks.query. Uses its source physical
 * point/velocity, source wheel radius, previous compression and body height.
 * Requires original cache order and a complete source surface catalogue.
 * Missing source material keys resolve to the original unknown collection
 * (802EEFFC/80278C98), never to asphalt. Missing catalogue is rejected. */
bool mw_wheel_world_query(void *,unsigned,const MwPhysicsContactVector *,
 const MwPhysicsContactVector *,MwVehicleDynamicsQuery *);
/* Original Wheel::InitPosition8021C8D0 after body placement and actual collider
 * admission. matrix includes the body's original position (slot4C), linear and
 * angular are actual body velocity getters. Calls original numeric point/velocity
 * producer with ZERO CG offset, dt0 and cache disabled; preserves existing
 * WWorldPos/material state instead of inventing contacts. All four updates are
 * atomic. Radii, body_height, triangle/cache order and surface catalogue must
 * already be populated. Does not reset suspension compression or angular speed.
 * Optional query/point/velocity arrays receive source results in wheel order. */
bool mw_wheel_world_init_positions(MwWheelWorld *,const float matrix[16],
 const MwPhysicsContactVector mounts[4],const MwPhysicsContactVector *linear,
 const MwPhysicsContactVector *angular,MwVehicleDynamicsQuery queries[4],
 MwPhysicsContactVector points[4],MwPhysicsContactVector velocities[4]);
/* Source Wheel::UpdateTime, once AFTER original DoWheelForces, not per query. */
bool mw_wheel_world_end_frame(MwWheelWorld *,float seconds);
#endif
