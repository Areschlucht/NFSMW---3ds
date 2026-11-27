#ifndef MW_VEHICLE_BODY_SPEC_H
#define MW_VEHICLE_BODY_SPEC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Source rigidbodyspecs collection, with inheritance resolved by exporter.
   Full four-lane vectors retained even when a consumer uses xyz only. */
typedef struct {
 uint32_t physical_key,spec_key;
 float collision_box_pad[4],drag[4],world_moment_scale[4],object_moment_scale[4];
 float ground_elasticity[4],object_elasticity[4],angular_drag[4],wall_elasticity[4];
 float ground_moment_scale[4],local_cg[4];
 float object_friction[2],wall_friction[2],ground_friction[2];
 float gravity,natural_angular_damping,sleep_velocity;
 uint32_t base_material_key,default_collision_box_key;
 bool no_ground_collisions,immobile_object_collisions,no_world_collisions;
 bool instance_collisions_3d,no_object_collisions;
} MwVehicleBodySpec;
bool mw_vehicle_body_spec_open(MwVehicleBodySpec *,const void *,size_t);
#endif
