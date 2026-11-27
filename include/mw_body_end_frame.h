#ifndef MW_BODY_END_FRAME_H
#define MW_BODY_END_FRAME_H
#include "mw_original_rigid_body.h"
#include "mw_vehicle_body_spec.h"
/* Exact original end-of-body phase consumers. Dimensions and radius are the
 * original physical constructor outputs, never artwork extents. */
bool mw_body_end_drag(MwOriginalRigidBody *,const MwVehicleBodySpec *,
    const float source_dimension[3],bool *wake_event);
bool mw_body_should_sleep(const MwOriginalRigidBody *,float source_radius,
    float source_sleep_velocity,unsigned source_contact_points,bool *sleep);
typedef struct {
    bool animating,had_object_collision,suspension_present;
    unsigned suspension_contact_count,body_contact_count;
    float dead_on_wheels;
} MwVehicleBodySleepInput;
/* Vehicle wrapper rejects animation/object contact, and refuses sleep while
 * suspension has contacts and original mDeadOnWheels<2. Base contact getter
 * returns body contacts + suspension contacts. Does not invent those providers. */
bool mw_vehicle_body_should_sleep(const MwOriginalRigidBody *,float source_radius,
    float source_sleep_velocity,const MwVehicleBodySleepInput *,bool *sleep);
#endif
