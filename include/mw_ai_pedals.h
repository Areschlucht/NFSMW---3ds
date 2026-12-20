#ifndef MW_AI_PEDALS_H
#define MW_AI_PEDALS_H
#include "mw_original_race_ai.h"
#include "driving_controller.h"

/* The lightweight driving controller has no transmission interface.
   Supply the forward-driving input branch only, preserving steering. */
static inline bool mw_ai_forward_pedals(DriveInput *input,float desired,float current)
{
    MwOriginalRaceAIGasBrakeInput state={.drive_flags=2,.input_present=true,
        .desired_speed=desired,.current_speed=current};
    MwOriginalRaceAIGasBrakeOutput out;
    if(!mw_original_race_ai_gas_brake(&state,&out))return false;
    for(unsigned i=0;i<out.count;i++){
        MwOriginalRaceAICommand cmd=out.commands[i];
        if(cmd.kind==MW_ORIGINAL_AI_GAS)input->throttle=cmd.value;
        if(cmd.kind==MW_ORIGINAL_AI_BRAKE)input->brake=cmd.value;
        if(cmd.kind==MW_ORIGINAL_AI_HANDBRAKE)input->handbrake=cmd.value!=0;
    }
    return true;
}
#endif
