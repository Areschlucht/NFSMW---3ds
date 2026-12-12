// Compiled only by compare_upstream_shift_state.py, after recovered declarations.
// Test inputs and observations; no substitute implementation of the reference.
static uint32_t random_state=0x20051211;
static unsigned random_value(){random_state^=random_state<<13;random_state^=random_state>>17;random_state^=random_state<<5;return random_state;}
static uint32_t bits(float value){uint32_t out;std::memcpy(&out,&value,4);return out;}
static unsigned differences,commits,clutch_steps,observations;
static const char *first_field="";
static unsigned current_sequence,current_frame,current_gear,input_mode;
static float input_time,input_duration,current_dt,current_engine,current_shaft,current_throttle;
static void check(unsigned expected,unsigned actual,const char *field){
    observations++;
    if(expected!=actual){if(!differences){first_field=field;
        std::fprintf(stderr,"sequence=%u frame=%u field=%s expected=%u actual=%u gear=%u mode=%u remaining=%.9g duration=%.9g dt=%.9g engine=%.9g shaft=%.9g throttle=%.9g\n",
            current_sequence,current_frame,field,expected,actual,current_gear,input_mode,input_time,input_duration,current_dt,current_engine,current_shaft,current_throttle);
    }differences++;}
}
static void scalar(float expected,float actual,const char *field){check(bits(expected),bits(actual),field);}
int main(){
    const float durations[]={0,.0000005f,.000001f,.05f,.25f};
    const float steps[]={0,1.f/120,1.f/60,.025f,.05f,.25f,.5f};
    for(unsigned sequence=0;sequence<256;sequence++){
        EngineRacer reference;
        for(unsigned gear=0;gear<10;gear++)reference.mTranyInfo.ratios[gear]=gear==1?0:float(20+random_value()%400)/100;
        reference.mTranyInfo.shift_speed=float(random_value()%101)/100;
        reference.mGear=sequence%10;
        reference.mClutch.mState=static_cast<Clutch::State>(sequence%3);
        reference.mClutch.mEngageTime=durations[sequence%5];
        reference.mClutch.mTime=reference.mClutch.mEngageTime;
        MwPhysicsTransmissionShiftState native_shift={reference.mGear,unsigned(reference.mClutch.mState),0};
        MwPhysicsTransmissionClutchState native_clutch={unsigned(reference.mClutch.mState),reference.mClutch.mTime,reference.mClutch.mEngageTime};
        for(unsigned frame=0;frame<512;frame++){
            // Includes repeated/current, reverse, neutral and the declared G_MAX sentinel.
            current_sequence=sequence;current_frame=frame;
            int requested=int(random_value()%11);
            auto accepted=reference.OnGearChange(static_cast<GearID>(requested));
            bool actual=mw_physics_transmission_commit_gear(&native_shift,requested,reference.mTranyInfo.ratios,10,reference.mTranyInfo.shift_speed);
            check(accepted==SHIFT_STATUS_NORMAL,actual,"gear accepted");
            check(reference.mGear,native_shift.gear_slot,"gear slot");
            check(reference.mClutch.mState,native_shift.clutch_state,"gear disengage");
            scalar(reference.mGearShiftTimer,native_shift.shift_delay,"shift timer");commits++;
            native_clutch.mode=native_shift.clutch_state;
            float dt=steps[(sequence+frame)%7],idle=800;
            float threshold=RPM2RPS(reference.mGear==G_REVERSE?2400.f:800.f)+RPM2RPS(idle);
            const float speeds[]={0,threshold,std::nextafter(threshold,0.f),std::nextafter(threshold,INFINITY),500};
            reference.mAngularVelocity=speeds[random_value()%5];
            reference.mTransmissionVelocity=speeds[random_value()%5];
            const float throttles[]={0,std::nextafter(.1f,0.f),.1f,1};
            reference.mThrottle=throttles[random_value()%4];
            current_gear=reference.mGear;input_mode=native_clutch.mode;input_time=native_clutch.remaining_seconds;input_duration=native_clutch.duration_seconds;
            current_dt=dt;current_engine=reference.mAngularVelocity;current_shaft=reference.mTransmissionVelocity;current_throttle=reference.mThrottle;
            float expected=reference.clutch_stage(dt,idle),coupling=0;
            bool valid=mw_physics_transmission_clutch_update(&native_clutch,native_shift.gear_slot,dt,
                reference.mAngularVelocity,reference.mTransmissionVelocity,reference.mThrottle,idle,&coupling);
            check(1,valid,"clutch admitted");
            scalar(expected,coupling,"pre-transition coupling");
            check(reference.mClutch.mState,native_clutch.mode,"clutch mode");
            scalar(reference.mClutch.mTime,native_clutch.remaining_seconds,"clutch remaining");
            scalar(reference.mClutch.mEngageTime,native_clutch.duration_seconds,"clutch duration");
            native_shift.clutch_state=native_clutch.mode;clutch_steps++;
        }
    }
    std::printf("{\"sequences\":256,\"frames_per_sequence\":512,\"gear_commits\":%u,\"clutch_steps\":%u,\"observations\":%u,\"differences\":%u,\"first_different_field\":\"%s\"}\n",commits,clutch_steps,observations,differences,first_field);
}
