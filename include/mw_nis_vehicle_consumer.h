#ifndef MW_NIS_VEHICLE_CONSUMER_H
#define MW_NIS_VEHICLE_CONSUMER_H
#include "mw_vehicle_initialization.h"
typedef struct {
    float previous_nis[16];
    float constraint_angle_degrees;
    bool has_position; /* original registry counter!=0; false retries first */
    float constrained_orientation[16]; /* actual body SetOrientation command */
} MwNisVehicleConsumer;
typedef struct {
    /* Actual IVehicle::Reset(position,forward), including ground placement and
       body/behavior reset. Mutate only supplied staged state; no side effects. */
    /* -1 native execution failure;0 original Reset returnedfalse but supplied
       its real fallback body;1 original Reset returnedtrue. Both0/1 commit. */
    int (*reset)(void *,const float position[3],const float forward[3],
        MwOriginalRigidBody *,MwVehicleBodyInitialization *);
    void *context;
} MwNisVehicleReset;
/* Original ctor default60; SetConstraintAngle802694EC clamps to[0,80]. */
bool mw_nis_vehicle_consumer_init(MwNisVehicleConsumer *,float constraint_degrees);
/* Original live setter; preserves animation/body history. */
bool mw_nis_vehicle_constraint(MwNisVehicleConsumer *,float constraint_degrees);
/* Complete numeric SuspensionSpline::SetNISPosition80252E74. Input is Bond,
   after original rigorous-ground+5 adjustment, never a display transform.
   First=true requires actual vehicle reset/ground provider. Subsequent calls
   retain bodyY/Yvelocity and constrain orientation against live rigid body.
   External suspension integration must run independently; no flat terrain or
   fabricated settling is performed. Every native output is atomic. */
bool mw_nis_vehicle_consume(MwNisVehicleConsumer *,MwOriginalRigidBody *,
    MwVehicleBodyInitialization *,const float incoming_bond[16],bool first,
    float seconds,const MwNisVehicleReset *);
/* Original body GetMatrix4 -> BuildRenderMatrix + actual BND model offset.
   Outputs original render/source XYZ. body_source excludes model-origin
   correction and is separate from the model transform. */
bool mw_nis_vehicle_render(const MwOriginalRigidBody *,const float model_offset[3],
    float model_source[16],float body_source[16]);
#endif
