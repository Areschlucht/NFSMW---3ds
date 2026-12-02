#ifndef MW_TRIGGER_SPHERE_H
#define MW_TRIGGER_SPHERE_H
#include <stdbool.h>
/* Original WTriggerManager.CheckCollideRB8030654C type2 sphere branch.
   Positions/velocity use the original Y-up body frame. source_speed and radius
   are actual IRigidBody getter results, not render mesh dimensions. This is
   only the nondirectional sphere branch; actor flags/latches/events are owned
   by the trigger manager and caller. */
typedef struct {
    float trigger_center[3],trigger_radius;
    float body_position[3],body_velocity[3],body_radius,source_speed,seconds;
} MwTriggerSphereObservation;
/* Returns false on unsupported/nonfinite input without changing inside. */
bool mw_trigger_sphere_body(const MwTriggerSphereObservation *,bool *inside);
/* Actual type3 radius-trigger path: XZ broadphase plus original vertical slab.
   source_height is WTrigger+14, not an invented marker height. Radius-only
   GTrigger construction writes source_height=4*Radius. */
bool mw_trigger_cylinder_body(const MwTriggerSphereObservation *,float source_height,bool *inside);
/* Actual RigidBody.GetSpeed802670D8: full3D velocity length, not forward speed. */
bool mw_trigger_body_speed(const float velocity[3],float *speed);
#endif
