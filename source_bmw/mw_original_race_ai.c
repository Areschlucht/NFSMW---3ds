#include "mw_original_race_ai.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
static float f32(float x){volatile float v=x;return v;}
bool mw_original_race_ai_suspension_steering(uint32_t style,float tires,float raw,float *maximum,float *turns){
    if(!maximum||!turns||!isfinite(tires)||!isfinite(raw))return false;
    float m=style==1?45:f32(45*tires);
    float t=f32(f32(m*raw)*.0027777778450399637f);
    if(!isfinite(m)||!isfinite(t))return false;
    *maximum=m;*turns=t;return true;
}
bool mw_original_race_ai_shortcut_skill(float base,float glue,float *out){
    if(!out||!isfinite(base)||!isfinite(glue))return false;
    float value=f32(base+glue);if(value<0)value=0;if(value>1)value=1;
    if(!isfinite(value))return false;
    *out=value;return true;
}
static void command(MwOriginalRaceAIGasBrakeOutput *o,uint32_t kind,float value,uint32_t gear){
    o->commands[o->count++]=(MwOriginalRaceAICommand){kind,gear,value};
}
bool mw_original_race_ai_gas_brake(const MwOriginalRaceAIGasBrakeInput *in,MwOriginalRaceAIGasBrakeOutput *out){
    if(!in||!out||!isfinite(in->desired_speed)||!isfinite(in->current_speed))return false;
    MwOriginalRaceAIGasBrakeOutput o={0};
    if(!(in->drive_flags&2u)||!in->input_present){*out=o;return true;}
    for(unsigned i=0;i<4;i++)command(&o,i,0,0);
    bool reversing=in->transmission_present&&in->is_reversing;
    if(in->transmission_present&&in->driver_class==1){
        bool neutral=in->current_gear==1;
        if(neutral!=in->in_shock)command(&o,MW_ORIGINAL_AI_SHIFT,0,in->in_shock?1:reversing?0:2);
        if(in->in_shock){*out=o;return true;}
    }
    if(!in->reversing_speed&&in->steering_behind){
        command(&o,MW_ORIGINAL_AI_GAS,1,0);command(&o,MW_ORIGINAL_AI_HANDBRAKE,1,0);
    }else if(in->desired_speed<.5f){
        command(&o,MW_ORIGINAL_AI_BRAKE,1,0);
    }else if(reversing){
        command(&o,in->current_speed<=1?MW_ORIGINAL_AI_GAS:MW_ORIGINAL_AI_BRAKE,1,0);
    }else if(in->current_speed < -1){
        command(&o,MW_ORIGINAL_AI_BRAKE,1,0);
    }else if(in->desired_speed>=in->current_speed){
        command(&o,MW_ORIGINAL_AI_GAS,1,0);
    }else if(fabsf(f32(in->desired_speed-in->current_speed))>2.5f||in->desired_speed<5){
        command(&o,MW_ORIGINAL_AI_BRAKE,1,0);
    }
    *out=o;return true;
}
bool mw_original_race_ai_target_speed(float error,float target,float *out){
    if(!out||!isfinite(error)||!isfinite(target))return false;
    float speed=fmaf(error,.5f,target);
    if(error<0){float minimum=f32(10*.4470300078392029f);if(speed<minimum)speed=minimum;}
    else{float maximum=f32(target*1.2000000476837158f),limit=f32(25*.4470300078392029f);if(maximum<limit)maximum=limit;if(speed>maximum)speed=maximum;}
    if(!isfinite(speed))return false;
    *out=speed;return true;
}
bool mw_original_race_ai_pid_init(MwOriginalRaceAIPidState *out){
    if(!out)return false;
    MwOriginalRaceAIPidState state={.frequency=30};*out=state;return true;
}
static bool pid_average_valid(const MwOriginalAIPidAverage *a){
    if(a->count>4||a->index>=4||!isfinite(a->total)||!isfinite(a->average))return false;
    for(unsigned i=0;i<4;i++)if(!isfinite(a->data[i]))return false;
    return true;
}
static bool pid_valid(const MwOriginalRaceAIPidState *s){
    return s&&pid_average_valid(&s->times)&&pid_average_valid(&s->integral)&&pid_average_valid(&s->derivative)&&
        isfinite(s->frequency)&&s->frequency>0&&isfinite(s->current_error)&&isfinite(s->previous_error)&&
        isfinite(s->throttle_brake)&&isfinite(s->previous_desired_speed);
}
static void pid_record_average(MwOriginalAIPidAverage *a,float value){
    if(a->count<4)a->count++;
    a->total=f32(f32(a->total+value)-a->data[a->index]);
    a->data[a->index]=value;a->average=f32(a->total/(float)a->count);
    if(++a->index>=4)a->index=0;
}
static void pid_record(MwOriginalRaceAIPidState *s,float error,float seconds){
    float previous=s->current_error;s->current_error=error;s->previous_error=previous;
    float delta=f32(error-previous);
    float integral=f32(seconds*fmaf(delta,.5f,previous));
    float derivative=f32(delta/seconds);
    pid_record_average(&s->times,seconds);pid_record_average(&s->integral,integral);pid_record_average(&s->derivative,derivative);
}
static float pid_clamp(float value,float low,float high){return value<low?low:value>high?high:value;}
bool mw_original_race_ai_pid_gas_brake(MwOriginalRaceAIPidState *state,
    const MwOriginalRaceAIPidInput *in,MwOriginalRaceAIGasBrakeOutput *out){
    if(!pid_valid(state)||!in||!out||!isfinite(in->seconds)||in->seconds<=0||
       !isfinite(in->controls.desired_speed)||!isfinite(in->controls.current_speed))return false;
    const MwOriginalRaceAIGasBrakeInput *c=&in->controls;
    MwOriginalRaceAIGasBrakeOutput o={0};MwOriginalRaceAIPidState s=*state;
    if(!(c->drive_flags&2u)||!c->input_present){*out=o;return true;}
    for(unsigned i=0;i<4;i++)command(&o,i,0,0);
    if(in->is_staging)s.throttle_brake=.800000011920929f;
    else if(!c->reversing_speed&&c->steering_behind){s.throttle_brake=1;command(&o,MW_ORIGINAL_AI_HANDBRAKE,1,0);}
    else{
        float error=f32(c->current_speed-c->desired_speed);pid_record(&s,error,in->seconds);
        if(c->desired_speed<.5f)s.throttle_brake=-1;
        else if(c->transmission_present&&c->is_reversing)s.throttle_brake=c->current_speed<=1?1:-1;
        else if(c->current_speed < -1)s.throttle_brake=-1;
        else{
            float integral=0;
            if(s.integral.count)integral=f32(f32(s.integral.total*(float)s.integral.count)/f32(s.frequency*s.times.total));
            integral=pid_clamp(integral,-5,5);
            float derivative=pid_clamp(s.derivative.average,-10,10);
            float delta=fmaf(derivative,-.10000000149011612f,
                fmaf(error,-.4000000059604645f,f32(integral*-.009999999776482582f)));
            s.throttle_brake=f32(s.throttle_brake+delta);
        }
    }
    s.previous_desired_speed=c->desired_speed;s.throttle_brake=pid_clamp(s.throttle_brake,-1,1);
    command(&o,MW_ORIGINAL_AI_GAS,pid_clamp(s.throttle_brake,0,1),0);
    command(&o,MW_ORIGINAL_AI_BRAKE,pid_clamp(-s.throttle_brake,0,1),0);
    if(!pid_valid(&s))return false;
    *state=s;*out=o;return true;
}
static float ai_skill_table(float skill,float low,float high){
    if(skill<0)return low;
    if(skill>=1)return high;
    return fmaf(f32(1-skill),low,f32(skill*high));
}
static float ai_speed_limit(float curvature,float grip,float slope,float top){
    float absolute=fabsf(curvature),scaled_slope=f32(slope*9.800000190734863f);
    float value=f32(f32(f32(absolute*f32(9.800000190734863f*4))*grip));
    value=fmaf(scaled_slope,scaled_slope,value);
    float root=mw_gekko_sqrt_newton2(value),numerator=f32(scaled_slope+root);
    float divisor=f32(numerator/(top>.10000000149011612f?top:.10000000149011612f));
    float curve=f32(absolute+absolute);if(divisor<curve)divisor=curve;
    return f32(numerator/divisor);
}
bool mw_original_race_ai_potential_speed(const MwOriginalRaceAISpeedInput *in,float *out){
    if(!in||!out||!isfinite(in->curvature)||!isfinite(in->skill)||!isfinite(in->start_grip)||
       !isfinite(in->end_grip)||!isfinite(in->top_speed)||!isfinite(in->ai_speed_multiplier))return false;
    float speed=in->top_speed;
    if(speed<=0)speed=0;
    else if(!in->is_drag){
        if(in->future_road_blocked){*out=0;return true;}
        float cornering=ai_skill_table(in->skill,.36000001430511475f,.8999999761581421f);
        float slope=f32(in->end_grip-in->start_grip);
        slope=fmaf(slope,cornering,in->start_grip);
        slope=f32(f32(slope-in->start_grip)/in->top_speed);
        speed=ai_speed_limit(in->curvature,in->start_grip,slope,in->top_speed);
    }
    float multiplier=in->ai_speed_multiplier;
    if(in->pursuit_present&&in->pursuit_is_jerk)multiplier=f32(multiplier*1.2000000476837158f);
    float scale=ai_skill_table(in->skill,.8500000238418579f,1);
    speed=f32(speed*f32(multiplier*scale));
    if(!isfinite(speed))return false;
    *out=speed;return true;
}
/* Dedicated original libm stage supplied by mw_ai_adaptive_pid. */
bool mw_ai_source_asin(float,float *);
static bool steer_average_valid(const MwOriginalAISteerAverage *a){
    if(a->count>5||a->index>=5||!isfinite(a->total)||!isfinite(a->average))return false;
    for(unsigned i=0;i<5;i++)if(!isfinite(a->data[i]))return false;
    return true;
}
static bool steer_error_valid(const MwOriginalAISteerError *e){
    return steer_average_valid(&e->times)&&steer_average_valid(&e->integral)&&steer_average_valid(&e->derivative)&&
        isfinite(e->frequency)&&e->frequency>0&&isfinite(e->current_error)&&isfinite(e->previous_error);
}
static void steer_record_average(MwOriginalAISteerAverage *a,float value){
    if(a->count<5)a->count++;
    a->total=f32(f32(a->total+value)-a->data[a->index]);
    a->data[a->index]=value;a->average=f32(a->total/(float)a->count);
    if(++a->index>=5)a->index=0;
}
static void steer_record(MwOriginalAISteerError *e,float error,float seconds){
    float previous=e->current_error,delta=f32(error-previous);
    e->current_error=error;e->previous_error=previous;
    steer_record_average(&e->times,seconds);
    steer_record_average(&e->integral,f32(seconds*fmaf(delta,.5f,previous)));
    steer_record_average(&e->derivative,f32(delta/seconds));
}
static float steer_integral(const MwOriginalAISteerError *e){
    return e->integral.count?f32(f32(e->integral.total*(float)e->integral.count)/f32(e->frequency*e->times.total)):0;
}
static bool ai_finite_vector(const float *v,unsigned count){for(unsigned i=0;i<count;i++)if(!isfinite(v[i]))return false;return true;}
static float ai_dot(const float a[3],const float b[3]){return fmaf(a[2],b[2],f32(f32(a[0]*b[0])+f32(a[1]*b[1])));}
static void ai_cross(const float a[3],const float b[3],float out[3]){
    out[0]=fmaf(a[1],b[2],-f32(a[2]*b[1]));
    out[1]=-fmaf(a[0],b[2],-f32(a[2]*b[0]));
    out[2]=-fmaf(a[1],b[0],-f32(a[0]*b[1]));
}
static void ai_unit(float vector[3]){
    float length=mw_gekko_sqrt_newton1(ai_dot(vector,vector));float inverse=length==0?0:f32(1/length);
    for(unsigned i=0;i<3;i++)vector[i]=f32(vector[i]*inverse);
}
static float heading_model(float angle){
    static const float values[10]={0,-1,-2.05f,-3.5f,-4.94f,-6.14f,-7.35f,-8.55f,-9.4f,-10};
    if(angle<=0)return values[0];
    if(angle>=27)return values[9];
    unsigned index=(unsigned)(angle/3);float low=(float)index*3;
    return fmaf(f32(f32(angle-low)/3),f32(values[index+1]-values[index]),values[index]);
}
static float steering_coefficient(float speed,unsigned term){
    static const float data[3][10]={
        {.328f,.22f,.148f,.115f,.09f,.074f,.057f,.049f,.043f,.04f},
        {.21f,.244f,.267f,.29f,.305f,.321f,.328f,.336f,.341f,.344f},
        {0,.075829f,.075829f,.073826f,.060403f,.04698f,.04698f,.040268f,.040268f,.040268f}};
    float x=f32(speed*f32(9.f/160.f));
    if(x<0)return data[term][0];
    if(x>=9)return data[term][9];
    unsigned index=(unsigned)x;float fraction=f32(x-(float)index);
    return fmaf(f32(1-fraction),data[term][index],f32(fraction*data[term][index+1]));
}
bool mw_original_race_ai_steering_init(MwOriginalRaceAISteeringState *out,bool special){
    if(!out)return false;
    MwOriginalRaceAISteeringState s={0};s.body.frequency=s.heading.frequency=30;
    if(!mw_ai_pid_construct(&s.adaptive,0,.10000000149011612f))return false;
    MwAiPIDParameters *p=&s.adaptive.parameters;p->time_slice=.10000000149011612f;
    for(unsigned i=0;i<3;i++){p->threshold[i]=.009999999776482582f;p->gain[i]=9.999999747378752e-6f;}
    p->coefficient_clamp[0][0]=special?.6000000238418579f:.4000000059604645f;
    p->coefficient_clamp[0][1]=special?1.2000000476837158f:1;
    p->coefficient_clamp[1][0]=special?.05000000074505806f:.009999999776482582f;
    p->coefficient_clamp[1][1]=special?.5f:.10000000149011612f;
    p->coefficient_clamp[2][0]=special?.019999999552965164f:.10000000149011612f;
    p->coefficient_clamp[2][1]=special?.6000000238418579f:.4000000059604645f;
    *out=s;return true;
}
bool mw_original_race_ai_steering_step(MwOriginalRaceAISteeringState *state,
    const MwOriginalRaceAISteeringInput *in,MwOriginalRaceAISteeringOutput *out){
    if(!state||!in||!out||!steer_error_valid(&state->body)||!steer_error_valid(&state->heading)||
       !isfinite(in->seconds)||in->seconds<=0||!isfinite(in->desired_speed)||!isfinite(in->speed_xz)||
       !isfinite(in->current_speed)||!isfinite(in->maximum_steering)||!isfinite(in->control_handbrake)||
       !ai_finite_vector(in->position,3)||!ai_finite_vector(in->destination,3)||
       !ai_finite_vector(in->forward,3)||!ai_finite_vector(in->linear_velocity,3))return false;
    MwOriginalRaceAISteeringOutput o={0};
    if(!(in->drive_flags&1u)||!in->input_present||(!in->reverse_override&&!in->suspension_present)){*out=o;return true;}
    if(!in->collision_body_present||!in->suspension_present||in->maximum_steering<=0)return false;
    command(&o.controls,MW_ORIGINAL_AI_STEERING,0,0);command(&o.controls,MW_ORIGINAL_AI_STEERING_VERTICAL,0,0);
    if(in->desired_speed==0&&in->speed_xz<1){*out=o;return true;}
    MwOriginalRaceAISteeringState s=*state;
    float destination[3],forward[3],velocity[3],cross[3];
    memcpy(destination,in->destination,sizeof(destination));
    if(in->reverse_override&&in->driver_class==1){
        if(!in->road_nav_destination_present||!ai_finite_vector(in->road_nav_destination,3))return false;
        memcpy(destination,in->road_nav_destination,sizeof(destination));
        o.destination_present=true;memcpy(o.destination,destination,sizeof(destination));
    }
    for(unsigned i=0;i<3;i++)destination[i]=f32(destination[i]-in->position[i]);
    destination[1]=0;ai_unit(destination);memcpy(forward,in->forward,sizeof(forward));forward[1]=0;ai_unit(forward);
    float steering;
    if(in->reverse_override){
        ai_cross(forward,destination,cross);float angle;
        if(!mw_ai_source_asin(pid_clamp(cross[1],-1,1),&angle))return false;
        steering=f32(angle/f32(in->maximum_steering*6.2831854820251465f));
        o.steering_behind_present=true;
        if(in->transmission_present&&in->is_reversing)steering=-steering;
        else if(ai_dot(destination,forward)<-.20000000298023224f){
            steering=steering<0?-1:1;o.steering_behind=true;
        }else if(in->control_handbrake==0)steering=f32(steering+0);
    }else{
        memcpy(velocity,in->linear_velocity,sizeof(velocity));velocity[1]=0;
        if(in->speed_xz>.009999999776482582f)ai_unit(velocity);
        float mix=pid_clamp(in->speed_xz,0,1),heading[3];
        for(unsigned i=0;i<3;i++)heading[i]=f32(f32(velocity[i]*mix)+f32(forward[i]*f32(1-mix)));
        ai_unit(heading);ai_cross(forward,destination,cross);float angle;
        if(!mw_ai_source_asin(pid_clamp(cross[1],-1,1),&angle))return false;
        float body_error=f32(f32(angle*.15915493667125702f)*6.2831854820251465f);
        steer_record(&s.body,body_error,in->seconds);ai_cross(heading,destination,cross);
        if(!mw_ai_source_asin(pid_clamp(cross[1],-1,1),&angle))return false;
        float heading_error=f32(f32(angle*.15915493667125702f)*6.2831854820251465f);
        steer_record(&s.heading,heading_error,in->seconds);
        float integral=pid_clamp(fmaf(1,steer_integral(&s.body),f32(0*steer_integral(&s.heading))),-.5f,.5f);
        float derivative=pid_clamp(fmaf(1,s.body.derivative.average,f32(0*s.heading.derivative.average)),-10,10);
        s.adaptive.terms[0]=s.body.current_error;s.adaptive.terms[1]=integral;s.adaptive.terms[2]=derivative;
        float signed_derivative=f32(s.body.current_error*derivative)<0?-fabsf(derivative):fabsf(derivative);
        float setpoint=heading_model(fabsf(f32(s.body.current_error*57.2957763671875f)));
        if(!mw_ai_pid_update(&s.adaptive,setpoint,f32(signed_derivative*57.2957763671875f),in->seconds,-99999,in->source_tick))return false;
        if(in->speed_xz<10)for(unsigned i=0;i<3;i++)s.adaptive.coefficient[i]=steering_coefficient(in->speed_xz,i);
        float output;if(!mw_ai_pid_output(&s.adaptive,&output))return false;
        steering=f32(output/f32(in->maximum_steering*6.2831854820251465f));
        o.steering_behind_present=true;
        if(in->transmission_present&&in->is_reversing){
            steering=in->current_speed<0?(steering<0?1:-1):0;
        }
    }
    if(!isfinite(steering)||!steer_error_valid(&s.body)||!steer_error_valid(&s.heading))return false;
    command(&o.controls,MW_ORIGINAL_AI_STEERING,pid_clamp(steering,-1,1),0);
    *state=s;*out=o;return true;
}
bool mw_original_race_ai_reverse(bool *reversing_speed,const MwOriginalRaceAIReverseInput *in,
    MwOriginalRaceAIGasBrakeOutput *out){
    if(!reversing_speed||!in||!out||!isfinite(in->current_speed)||!ai_finite_vector(in->position,3)||
       !ai_finite_vector(in->destination,3)||!ai_finite_vector(in->forward,3))return false;
    MwOriginalRaceAIGasBrakeOutput o={0};bool next=*reversing_speed;
    if((in->drive_flags&4u)&&!in->reverse_override&&in->transmission_present){
        if(!in->is_reversing&&in->current_speed>=15)next=false;
        else{
            next=true;float direction[3];
            for(unsigned i=0;i<3;i++)direction[i]=f32(in->destination[i]-in->position[i]);
            ai_unit(direction);float facing=ai_dot(in->forward,direction);
            if(in->is_reversing&&facing>0)command(&o,MW_ORIGINAL_AI_SHIFT,0,2);
            else if(!in->is_reversing&&facing<-.7070000171661377f)command(&o,MW_ORIGINAL_AI_SHIFT,0,0);
        }
    }
    *reversing_speed=next;*out=o;return true;
}
static void ai_spline_evaluate(const float control[4][3],const float basis[4][4],float t,float out[3]){
    float matrix[4][3];
    for(unsigned row=0;row<4;row++)for(unsigned axis=0;axis<3;axis++){
        float value=f32(basis[row][1]*control[1][axis]);
        value=fmaf(basis[row][0],control[0][axis],value);
        value=fmaf(basis[row][2],control[2][axis],value);
        matrix[row][axis]=fmaf(basis[row][3],control[3][axis],value);
    }
    float squared=f32(t*t),cubed=f32(squared*t);
    for(unsigned axis=0;axis<3;axis++){
        float value=f32(matrix[0][axis]*cubed);
        value=fmaf(matrix[1][axis],squared,value);
        value=fmaf(matrix[2][axis],t,value);
        out[axis]=fmaf(matrix[3][axis],1,value);
    }
}
bool mw_original_race_ai_spline_sample(const float points[4][3],float t,MwOriginalRaceAISplineSample *out){
    if(!points||!out||!isfinite(t))return false;
    for(unsigned i=0;i<4;i++)if(!ai_finite_vector(points[i],3))return false;
    static const float basis[4][4]={{-1,3,-3,1},{3,-6,3,0},{-3,3,0,0},{1,0,0,0}};
    static const float derivative[4][4]={{0,0,0,0},{-3,9,-9,3},{6,-12,6,0},{-3,3,0,0}};
    static const float second[4][4]={{0,0,0,0},{0,0,0,0},{-6,18,-18,6},{6,-12,6,0}};
    MwOriginalRaceAISplineSample s={0};ai_spline_evaluate(points,basis,t,s.position);
    ai_spline_evaluate(points,derivative,t,s.derivative);ai_spline_evaluate(points,second,t,s.second_derivative);
    float squared=fmaf(s.derivative[0],s.derivative[0],f32(s.derivative[2]*s.derivative[2]));
    float length=mw_gekko_sqrt_newton1(squared),cubed=f32(f32(length*length)*length);
    float numerator=fmaf(s.derivative[0],s.second_derivative[2],-f32(s.second_derivative[0]*s.derivative[2]));
    float bounded=pid_clamp(cubed,-9.999999747378752e-5f,9.999999747378752e-5f);
    s.curvature_xz=cubed==bounded?1000:f32(numerator/cubed);
    if(!ai_finite_vector(s.position,3)||!ai_finite_vector(s.derivative,3)||!ai_finite_vector(s.second_derivative,3)||!isfinite(s.curvature_xz))return false;
    *out=s;return true;
}
bool mw_original_race_ai_road_spline(const float nodes[2][3],const unsigned char segment[22],float out[4][3]){
    if(!nodes||!segment||!out||!ai_finite_vector(nodes[0],3)||!ai_finite_vector(nodes[1],3))return false;
    unsigned end=(unsigned)segment[12]<<8|segment[13],start=(unsigned)segment[14]<<8|segment[15];
    float end_length=f32((float)end*6.00748899159953e-5f),start_length=f32((float)start*6.00748899159953e-5f);
    float points[4][3];
    for(unsigned i=0;i<3;i++){
        points[0][i]=nodes[0][i];points[3][i]=nodes[1][i];
        points[1][i]=f32(nodes[0][i]+f32(start_length*(float)(int8_t)segment[19+i]));
        points[2][i]=f32(nodes[1][i]+f32(end_length*(float)(int8_t)segment[16+i]));
    }
    for(unsigned i=0;i<4;i++)if(!ai_finite_vector(points[i],3))return false;
    memcpy(out,points,sizeof(points));return true;
}
bool mw_original_race_ai_seek(MwOriginalRaceAISeekState *state,const MwOriginalRaceAISeekInput *in,
    const MwOriginalRaceAISeekHooks *hooks,bool *refreshed){
    if(!state||!in||!hooks||!refreshed||!hooks->update_roads||!hooks->construct_clone_current||
       !hooks->set_path_type||!hooks->set_nav_type||!hooks->advance||!hooks->destroy_clone||!isfinite(state->last_update)||
       !ai_finite_vector(state->position,3)||!isfinite(in->source_clock)||!ai_finite_vector(in->world_velocity,3))return false;
    if(!hooks->update_roads(hooks->context))return false;
    if(f32(in->source_clock-state->last_update)<=.33000001311302185f){*refreshed=false;return true;}
    MwOriginalRaceAISeekConfig config={.lane_type=3,.path_type=0,
        .race_filter=in->perpetrator_is_racing&&in->source_racer_filter_enabled,
        .cop_filter=!in->perpetrator_is_racing&&(!!(in->current_segment_flags&2)==!!(in->current_segment_flags&0x20))};
    bool valid=false;
    if(!hooks->construct_clone_current(hooks->context,&config,&valid))return false;
    if(!hooks->set_path_type(hooks->context,0)||!hooks->set_nav_type(hooks->context,2)){hooks->destroy_clone(hooks->context);return false;}
    MwOriginalRaceAISeekState next=*state;bool update=false,ok=true;
    if(valid){
        next.last_update=in->source_clock;
        float factor=7.800000190734863f;
        if(in->pursuit_present&&in->pursuit_is_jerk)factor=f32(factor*.4000000059604645f);
        float speed=mw_gekko_sqrt_newton1(ai_dot(in->world_velocity,in->world_velocity));
        float distance=fmaf(speed,factor,8);if(distance>500)distance=500;
        static const float direction[3]={0};
        ok=isfinite(distance)&&hooks->advance(hooks->context,distance,direction,0,next.position)&&ai_finite_vector(next.position,3);
        update=ok;
    }
    hooks->destroy_clone(hooks->context);
    if(!ok)return false;
    *state=next;*refreshed=update;return true;
}
static bool ai_controls_valid(const MwOriginalRaceAIControls *c){
    return c&&isfinite(c->gas)&&isfinite(c->brake)&&isfinite(c->handbrake)&&isfinite(c->steering)&&isfinite(c->steering_vertical);
}
static bool ai_apply_controls(MwOriginalRaceAIControls *controls,const MwOriginalRaceAIGasBrakeOutput *commands){
    if(commands->count>MW_ORIGINAL_AI_MAX_COMMANDS)return false;
    for(unsigned i=0;i<commands->count;i++){
        const MwOriginalRaceAICommand *c=&commands->commands[i];
        if(!isfinite(c->value))return false;
        switch(c->kind){
            case MW_ORIGINAL_AI_GAS:controls->gas=c->value;break;
            case MW_ORIGINAL_AI_BRAKE:controls->brake=c->value;break;
            case MW_ORIGINAL_AI_HANDBRAKE:controls->handbrake=c->value;break;
            case MW_ORIGINAL_AI_STEERING_VERTICAL:controls->steering_vertical=c->value;break;
            case MW_ORIGINAL_AI_STEERING:controls->steering=c->value;break;
            default:return false;
        }
    }
    return ai_controls_valid(controls);
}
bool mw_original_race_ai_driver_init(MwOriginalRaceAIDriverState *out,bool human_drag,
    const MwOriginalRaceAIControls *controls,bool reversing_speed,bool steering_behind){
    if(!out||!ai_controls_valid(controls))return false;
    MwOriginalRaceAIDriverState s={.controls=*controls,.reversing_speed=reversing_speed,.steering_behind=steering_behind};
    if(!mw_original_race_ai_steering_init(&s.steering,human_drag)||!mw_original_race_ai_pid_init(&s.gas_brake))return false;
    *out=s;return true;
}
bool mw_original_race_ai_driver_step(MwOriginalRaceAIDriverState *state,
    const MwOriginalRaceAISteeringInput *input,bool is_staging,
    const MwOriginalRaceAIDriverHooks *hooks,MwOriginalRaceAIDriverOutput *out){
    if(!state||!input||!hooks||!out||!ai_controls_valid(&state->controls))return false;
    MwOriginalRaceAIDriverState s=*state;MwOriginalRaceAIDriverOutput o={0};
    MwOriginalRaceAISteeringInput in=*input;bool reversing=false;uint32_t gear=0;
    if(in.transmission_present&&(!hooks->transmission_state||!hooks->transmission_state(hooks->context,&reversing,&gear)))return false;
    MwOriginalRaceAIReverseInput reverse={.current_speed=in.current_speed,.drive_flags=in.drive_flags,
        .reverse_override=in.reverse_override,.transmission_present=in.transmission_present,.is_reversing=reversing};
    memcpy(reverse.position,in.position,sizeof(reverse.position));memcpy(reverse.destination,in.destination,sizeof(reverse.destination));memcpy(reverse.forward,in.forward,sizeof(reverse.forward));
    if(!mw_original_race_ai_reverse(&s.reversing_speed,&reverse,&o.reverse))return false;
    for(unsigned i=0;i<o.reverse.count;i++){
        if(o.reverse.commands[i].kind!=MW_ORIGINAL_AI_SHIFT||!hooks->shift||
           !hooks->shift(hooks->context,o.reverse.commands[i].gear)||
           !hooks->transmission_state(hooks->context,&reversing,&gear))return false;
    }
    in.is_reversing=reversing;in.control_handbrake=s.controls.handbrake;
    if(!mw_original_race_ai_steering_step(&s.steering,&in,&o.steering)||!ai_apply_controls(&s.controls,&o.steering.controls))return false;
    if(o.steering.steering_behind_present)s.steering_behind=o.steering.steering_behind;
    MwOriginalRaceAIPidInput gas={.controls={.drive_flags=in.drive_flags,.driver_class=in.driver_class,
        .current_gear=gear,.desired_speed=in.desired_speed,.current_speed=in.current_speed,
        .input_present=in.input_present,.transmission_present=in.transmission_present,.is_reversing=reversing,
        .reversing_speed=s.reversing_speed,.steering_behind=s.steering_behind},.seconds=in.seconds,.is_staging=is_staging};
    if(!mw_original_race_ai_pid_gas_brake(&s.gas_brake,&gas,&o.gas_brake)||!ai_apply_controls(&s.controls,&o.gas_brake))return false;
    *state=s;*out=o;return true;
}
