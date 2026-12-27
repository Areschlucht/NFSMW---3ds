#include "mw_pursuit_owner.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <float.h>
#include <string.h>
static float single(float x){volatile float f=x;return f;}
bool mw_pursuit_owner_busted_timer(float *timer,float increment){
    if(!timer||!isfinite(*timer)||!isfinite(increment))return false;
    float value=single(*timer+increment);if(!isfinite(value))return false;
    *timer=value>=0?value:0;return true;
}
bool mw_pursuit_owner_should_end(bool target,float evade,uint32_t status,bool busted,bool bailed,bool ready,bool *out){
    if(!out||!isfinite(evade))return false;
    *out=!target||evade>=1||status==4||((busted||bailed)&&!ready);return true;
}
bool mw_pursuit_owner_finish_task(MwPursuitOwner *s,const MwPursuitOwnerTail *p,float dt,MwPursuitOwnerCommands *out){
    if(!s||!p||!out||!isfinite(dt)||dt<=0||!isfinite(s->time_since_seen)||
       !isfinite(s->hidden_time)||!isfinite(s->mode_timer)||!isfinite(s->cooldown_required)||s->cooldown_required<=7||
       !isfinite(s->evade_level)||!isfinite(s->pursuit_meter)||!isfinite(s->spawn_timer)||!isfinite(s->backup_timer)||s->status>4||
       !isfinite(p->actual_nearest_3d)||!isfinite(p->actual_target_speed_mps)||!isfinite(p->actual_bust_speed_mps)||
       !isfinite(p->hidden_multiplier)||p->hidden_multiplier<0||!isfinite(p->spawn_interval)||
       !isfinite(p->inner_distance)||!isfinite(p->middle_distance)||!isfinite(p->outer_distance)||
       (p->has_level&&(p->inner_distance<=15||p->middle_distance<=0||p->outer_distance<=p->middle_distance||single(100.0f*.2777777910232544f)==p->actual_bust_speed_mps)))return false;
    for(unsigned i=0;i<3;i++)if(!isfinite(p->actual_target_position[i]))return false;
    MwPursuitOwner next=*s;MwPursuitOwnerCommands commands={0};
    next.perp_in_sight=next.time_since_seen<7;
    if(p->has_perp){
        if((p->hidden_from_cars||p->hidden_from_helicopters)&&!next.perp_in_sight)
            next.hidden_time=fmaf(dt,p->has_level?p->hidden_multiplier:1,next.hidden_time);
        if(next.perp_in_sight){next.hidden_time=0;for(unsigned i=0;i<3;i++)next.last_known_position[i]=p->actual_target_position[i];}
    }
    float combined=single(next.time_since_seen+next.hidden_time);
    if(next.time_since_seen>7){
        float fraction=single(combined/next.cooldown_required);next.evade_level=fraction;next.pursuit_meter=-1;
        if(!next.cooldown_displayed){
            next.evade_level=0;
            if(next.mode_timer>2.5f){
                next.status=2;next.mode_timer=0;next.cooldown_displayed=true;next.backup_timer=0;next.force_heli_search=true;
                if(next.spawn_timer>p->spawn_interval)next.spawn_timer=p->spawn_interval;
                commands.cooldown_started=true;commands.report_cooldown_infraction=p->is_player;
            }
        }else{
            if(fraction<.05000000074505806f)next.evade_level=.05000000074505806f;
            else if(fraction>=1){next.status=4;next.evade_level=1;commands.notify_player_evaded=p->is_player&&p->has_player_hud;}
        }
    }else{
        if(next.time_since_seen>.28999999165534973f){
            float scaled=single(next.time_since_seen*.0714285746216774f);
            float value=single(-.5f-scaled);if(value<-1)value=-1;if(value>-.5f)value=-.5f;next.pursuit_meter=value;
        }else if(p->has_level){
            float distance=p->actual_nearest_3d;next.pursuit_meter=0;
            if(distance>p->middle_distance){
                float numerator=single(distance-p->middle_distance),denominator=single(p->outer_distance-p->middle_distance);
                float value=single(single(numerator/denominator)*.4000000059604645f);
                value=single(-.10000000149011612f-value);if(value<-.5f)value=-.5f;if(value>-.10000000149011612f)value=-.10000000149011612f;
                next.pursuit_meter=value;
            }else if(distance<p->inner_distance&&p->actual_target_speed_mps<=single(70.0f*.4470272660255432f)){
                float numerator=single(p->inner_distance-distance),denominator=single(p->inner_distance-15.0f);
                float close=single(numerator/denominator);if(close<0)close=0;if(close>1)close=1;
                float upper=single(100.0f*.2777777910232544f);
                float slow=single(single(upper-p->actual_target_speed_mps)/single(upper-p->actual_bust_speed_mps));
                if(slow<0)slow=0;
                if(slow>1)slow=1;
                float meter=fmaf(close,.30000001192092896f,single(slow*.699999988079071f));
                next.pursuit_meter=fmaf(meter,.4000000059604645f,.10000000149011612f);
            }
        }
        if(next.cooldown_displayed){
            next.evade_level=single(next.evade_level*.9300000071525574f);
            if(next.evade_level<.05000000074505806f)next.evade_level=.05000000074505806f;
            if(next.mode_timer>2.5f){next.force_heli_search=false;next.mode_timer=0;next.cooldown_displayed=false;next.status=0;}
        }else next.evade_level=0;
    }
    float remaining=single(next.cooldown_required-combined);if(remaining<0)remaining=0;
    float maximum=single(next.cooldown_required-7);if(remaining>maximum)remaining=maximum;next.cooldown_remaining=remaining;
    if(next.busted||next.bailed)next.evade_level=0;
    if(!isfinite(next.hidden_time)||!isfinite(combined)||!isfinite(next.evade_level)||!isfinite(next.cooldown_remaining))return false;
    *s=next;*out=commands;return true;
}
static uint32_t owner_word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float owner_real(const unsigned char *p){uint32_t x=owner_word(p);float f;memcpy(&f,&x,4);return f;}
static uint32_t owner_crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static bool owner_hash(const unsigned char *p,const char *s){for(unsigned i=0;i<32;i++){unsigned a=(unsigned char)s[i*2],b=(unsigned char)s[i*2+1];a=a>='a'?a-'a'+10:a-'0';b=b>='a'?b-'a'+10:b-'0';if(p[i]!=a*16+b)return false;}return true;}
static const unsigned char *owner_row(const MwPursuitOwnerPack *p,uint32_t key){for(unsigned i=0;i<p->levels;i++){const unsigned char *r=p->data+p->levels_at+i*128;if(owner_word(r)==key)return r;}return NULL;}
bool mw_pursuit_owner_pack_open(MwPursuitOwnerPack *out,const void *data,size_t bytes){
    if(!out||!data||bytes<128||bytes>16384)return false;
    const unsigned char *p=data;
    if(memcmp(p,"NPO1",4)||owner_word(p+4)!=1||owner_word(p+8)!=bytes||owner_word(p+12)!=owner_crc(p+16,bytes-16)||
       !owner_hash(p+48,"5b69c44ffcfc7013a3f24900b33617002b1f68f2484a9108daa5bfe5d72ad20c")||
       !owner_hash(p+80,"33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166"))return false;
    MwPursuitOwnerPack pack={.data=p,.bytes=bytes,.levels=owner_word(p+16),.levels_at=owner_word(p+20),.free_count=owner_word(p+24),.free_at=owner_word(p+28),
        .race_count=owner_word(p+32),.race_at=owner_word(p+36),.escalation_key=owner_word(p+40),.crc=owner_word(p+12)};
    if(!pack.levels||pack.levels>64||pack.levels_at!=128||!pack.free_count||pack.free_count>10||!pack.race_count||pack.race_count>10||!pack.escalation_key||owner_word(p+44)||
       pack.free_at!=128+pack.levels*128||pack.race_at!=pack.free_at+pack.free_count*4||bytes!=pack.race_at+pack.race_count*4)return false;
    for(unsigned i=112;i<128;i++)if(p[i])return false;
    uint32_t previous=0;
    for(unsigned i=0;i<pack.levels;i++){
        const unsigned char *r=p+pack.levels_at+i*128;uint32_t key=owner_word(r);
        if(!key||key<=previous||owner_word(r+48)>INT32_MAX)return false;
        for(unsigned off=4;off<48;off+=4)if(!isfinite(owner_real(r+off)))return false;
        for(unsigned off=52;off<112;off+=4)if(!isfinite(owner_real(r+off))||owner_real(r+off)<=0)return false;
        if(!isfinite(owner_real(r+112)))return false;
        if(owner_word(r+116)>INT32_MAX||owner_word(r+120)>INT32_MAX||owner_word(r+124))return false;
        if(owner_real(r+4)<0||owner_real(r+12)<=15||owner_real(r+16)<=0||owner_real(r+20)<=owner_real(r+16)||owner_real(r+24)<=0||owner_real(r+28)<=0||owner_real(r+44)<0)return false;
        previous=key;
    }
    for(unsigned i=0;i<pack.free_count;i++)if(!owner_row(&pack,owner_word(p+pack.free_at+i*4)))return false;
    for(unsigned i=0;i<pack.race_count;i++)if(!owner_row(&pack,owner_word(p+pack.race_at+i*4)))return false;
    *out=pack;return true;
}
bool mw_pursuit_owner_select(const MwPursuitOwnerPack *p,uint32_t escalation,float heat,bool race,bool pursuit_race,MwPursuitOwnerLevel *out,unsigned *heat_index){
    if(!p||!p->data||!out||!heat_index||escalation!=p->escalation_key||!isfinite(heat)||heat<1||heat>=11)return false;
    unsigned level=(unsigned)heat;bool use_race=race&&!pursuit_race;
    unsigned count=use_race?p->race_count:p->free_count,at=use_race?p->race_at:p->free_at;
    if(level>count)return false;
    const unsigned char *r=owner_row(p,owner_word(p->data+at+(level-1)*4));if(!r)return false;
    MwPursuitOwnerLevel row={.key=owner_word(r),.hidden_multiplier=owner_real(r+4),.spawn_interval=owner_real(r+8),.inner_distance=owner_real(r+12),
        .middle_distance=owner_real(r+16),.outer_distance=owner_real(r+20),.cooldown_required=owner_real(r+24),.heat_divisor=owner_real(r+28),
        .engagement_range=owner_real(r+32),.backup_seconds=owner_real(r+36),.bust_speed_kmh=owner_real(r+40),.bonus_window=owner_real(r+44),.rep_per_bucket=owner_word(r+48)};
    for(unsigned i=0;i<15;i++)row.source_heat_time[i]=owner_real(r+52+i*4);
    row.vision_near=owner_real(r+112);row.num_required_to_evade=owner_word(r+116);row.backup_trigger_count=owner_word(r+120);
    *out=row;*heat_index=level;return true;
}
bool mw_pursuit_owner_heat(float heat,float dt,float divisor,float scale,float base,float maximum,float *out){
    if(!out||!isfinite(heat)||!isfinite(dt)||dt<=0||!isfinite(divisor)||divisor<=0||!isfinite(scale)||scale<=0||!isfinite(base)||!isfinite(maximum)||base>maximum)return false;
    float period=single(divisor*scale),increment=single(dt/period),value=single(heat+increment);
    if(!isfinite(period)||period<=0||!isfinite(value))return false;
    if(value<base)value=base;
    if(value>maximum)value=maximum;
    *out=value;return true;
}
bool mw_pursuit_owner_can_show_busted(const MwPursuitOwner *s,bool *out){
    if(!s||!out||!isfinite(s->mode_timer))return false;
    *out=!s->cooldown_displayed||s->mode_timer>2.5f;return true;
}
void mw_pursuit_sight_start(MwPursuitSight *s){if(s)*s=(MwPursuitSight){.refresh_timer=0,.time_since_seen=99,.cone_cosine=-.30000001192092896f};}
static float sight_square(const float v[3]){return fmaf(v[2],v[2],single(single(v[0]*v[0])+single(v[1]*v[1])));}
static float sight_dot(const float a[3],const float b[3]){return fmaf(a[2],b[2],single(single(a[0]*b[0])+single(a[1]*b[1])));}
bool mw_pursuit_sight_can_see(MwPursuitSight *s,const MwPursuitSightObservation *p,MwPursuitWorldRay ray,void *context,bool *out){
    if(!s||!p||!out||!p->target_exists||!p->target_active||!isfinite(s->cone_cosine)||!isfinite(p->source_vision_near)||!isfinite(p->source_vision_far))return false;
    for(unsigned i=0;i<3;i++)if(!isfinite(p->actual_cop_position[i])||!isfinite(p->actual_cop_forward[i])||!isfinite(p->actual_target_position[i]))return false;
    MwPursuitSight next=*s;bool hidden=p->has_perp&&p->hidden_from_cars;
    if(hidden&&next.hidden_latch){*out=false;return true;}
    next.hidden_latch=false;float near=-1,far=-1;
    if(p->attached_pursuit&&p->has_perp&&p->has_level){near=p->source_vision_near;far=p->source_vision_far;}
    if(far<0){near=50;far=150;}
    float delta[3];for(unsigned i=0;i<3;i++)delta[i]=single(p->actual_target_position[i]-p->actual_cop_position[i]);
    float distance=mw_gekko_sqrt_newton1(sight_square(delta)),reciprocal=distance==0?0:single(1.0f/distance),direction[3];
    for(unsigned i=0;i<3;i++)direction[i]=single(delta[i]*reciprocal);
    bool blocked=distance>=far;
    if(!blocked&&distance>=near)blocked=sight_dot(p->actual_cop_forward,direction)<=next.cone_cosine;
    if(p->attached_pursuit&&!p->pursuit_meter_can_show_busted)blocked=true;
    if(!blocked){
        if(!ray)return false;
        float from[4],to[4];for(unsigned i=0;i<3;i++){from[i]=p->actual_cop_position[i];to[i]=p->actual_target_position[i];}
        from[1]=single(from[1]+.5f);to[1]=single(to[1]+.5f);from[3]=to[3]=1;
        bool hit;if(!ray(context,from,to,3,&hit))return false;blocked=hit;
    }
    if(blocked&&hidden)next.hidden_latch=true;
    *s=next;*out=!blocked;return true;
}
bool mw_pursuit_sight_step(MwPursuitSight *s,const MwPursuitSightObservation *p,float dt,MwPursuitWorldRay ray,void *context){
    if(!s||!p||!isfinite(dt)||dt<=0||!isfinite(s->refresh_timer)||!isfinite(s->time_since_seen))return false;
    MwPursuitSight next=*s;
    if(!p->target_exists||!p->target_active){next.refresh_timer=.25f;next.time_since_seen=.25f;}
    else{
        next.refresh_timer=single(next.refresh_timer+dt);next.time_since_seen=single(next.time_since_seen+dt);
        if(!isfinite(next.refresh_timer)||!isfinite(next.time_since_seen))return false;
        if(next.refresh_timer>=.25f){
            next.refresh_timer=single(next.refresh_timer-.25f);bool visible;
            if(!mw_pursuit_sight_can_see(&next,p,ray,context,&visible))return false;
            if(visible)next.time_since_seen=-.25f;
        }
    }
    *s=next;return true;
}
bool mw_pursuit_owner_bust_increment(bool busted,bool sight,bool bailed,bool body,uint32_t invulnerability,bool moment,float dt,float speed,float threshold,float distance,float *out){
    if(!out||!isfinite(dt)||dt<=0||!isfinite(speed)||!isfinite(threshold)||!isfinite(distance))return false;
    float increment;
    if(busted)increment=single(dt*.25f);
    else if(!sight||bailed)increment=single(dt*-.5f);
    else{
        bool special=body&&invulnerability==1;float radius=special?single(15.0f*6.0f):15.0f;
        if((special||speed<threshold)&&distance<radius){increment=single(dt*.25f);if(special)increment=single(increment*4.0f);}
        else increment=single(dt*-.5f);
        if(moment)increment=0;
    }
    *out=increment;return true;
}
bool mw_pursuit_owner_admit_bust(MwPursuitOwner *s,float timer,bool *out){
    if(!s||!out||!isfinite(timer))return false;
    *out=!s->busted&&!s->bailed&&timer>5;
    if(*out){s->busted=true;s->status=3;}
    return true;
}
bool mw_pursuit_check_start(const MwPursuitStartObservation *p,bool *out){
    if(!p||!out||!isfinite(p->actual_world_seconds)||!isfinite(p->actual_last_traffic_hit_seconds)||!isfinite(p->actual_911_time_remaining)||
       !isfinite(p->actual_heat)||p->actual_heat<0||p->actual_heat>=2147483648.0f||!isfinite(p->actual_speed_mps))return false;
    bool traffic=p->actual_last_traffic_hit_seconds>0&&single(p->actual_world_seconds-p->actual_last_traffic_hit_seconds)<1;
    *out=p->has_perp&&p->actual_target_visible&&((p->has_vehicle_ai&&p->actual_target_has_pursuit)||p->actual_911_time_remaining>0||traffic||
        (uint32_t)p->actual_heat>3||p->actual_speed_mps>=single(65.0f*.4470272660255432f));return true;
}
bool mw_pursuit_owner_backup(MwPursuitOwner *s,float dt,bool *relock)
{
    if(!s||!relock||!isfinite(dt)||dt<=0||!isfinite(s->backup_timer))return false;
    *relock=false;
    /* Branches at 80034F94..80034FAC skip the entire timer block. */
    if(s->busted||!s->perp_in_sight||s->bailed||s->status!=1)return true;
    float remaining=single(s->backup_timer-dt);
    if(!isfinite(remaining))return false;
    s->backup_timer=remaining;
    if(remaining<0){s->status=0;*relock=true;}
    return true;
}
void mw_pursuit_owner_start(MwPursuitOwner *s,MwPursuitEngagement *e){
    if(s)*s=(MwPursuitOwner){.time_since_seen=-5,.cooldown_required=60,.perp_in_sight=true};
    if(e)*e=(MwPursuitEngagement){0};
}
bool mw_pursuit_owner_lock_level(MwPursuitOwner *s,MwPursuitEngagement *e,const MwPursuitOwnerLevel *level){
    if(!s||!e||!level||!level->key||!isfinite(level->cooldown_required)||level->num_required_to_evade>INT32_MAX||level->backup_trigger_count>INT32_MAX)return false;
    e->num_required_to_evade=level->num_required_to_evade;e->backup_trigger_count=level->backup_trigger_count;e->fully_engaged_evaded=0;s->cooldown_required=level->cooldown_required;return true;
}
bool mw_pursuit_owner_observe_cops(MwPursuitOwner *s,MwPursuitEngagement *e,const MwPursuitCopObservation *cops,size_t count,const float target[3],bool has_level,float range,float backup,float dt){
    if(!s||!e||(!cops&&count)||count>32||!target||!isfinite(dt)||dt<=0||!isfinite(s->time_since_seen)||!isfinite(range)||!isfinite(backup)||
       e->num_required_to_evade>INT32_MAX||e->fully_engaged_evaded>INT32_MAX||e->backup_trigger_count>INT32_MAX)return false;
    for(unsigned axis=0;axis<3;axis++)if(!isfinite(target[axis]))return false;
    for(size_t i=0;i<count;i++){
        if(!isfinite(cops[i].actual_time_since_seen))return false;
        for(unsigned axis=0;axis<3;axis++)if(!isfinite(cops[i].actual_position[axis]))return false;
    }
    MwPursuitOwner next=*s;MwPursuitEngagement engaged=*e;next.time_since_seen=single(next.time_since_seen+dt);
    if(!isfinite(next.time_since_seen))return false;
    engaged.fully_engaged=0;engaged.within_engagement_mask=0;engaged.nearest_3d=engaged.nearest_2d=FLT_MAX;
    float actual_range=has_level?range:150;
    for(size_t i=0;i<count;i++){
        const MwPursuitCopObservation *cop=cops+i;if(!cop->active||cop->destroyed)continue;
        if(cop->has_pursuit_ai&&cop->actual_time_since_seen<next.time_since_seen)next.time_since_seen=cop->actual_time_since_seen;
        float delta[3];for(unsigned axis=0;axis<3;axis++)delta[axis]=single(cop->actual_position[axis]-target[axis]);
        float three=mw_gekko_sqrt_newton1(sight_square(delta));
        float two=mw_gekko_sqrt_newton1(fmaf(delta[0],delta[0],single(delta[2]*delta[2])));
        if(!isfinite(three)||!isfinite(two))return false;
        if(fabsf(delta[1])<1.5f&&two<engaged.nearest_2d)engaged.nearest_2d=two;
        if(three<engaged.nearest_3d)engaged.nearest_3d=three;
        if(three<actual_range){
            if(!cop->support_vehicle)engaged.fully_engaged++;
            if(cop->has_pursuit_ai&&next.status!=2)engaged.within_engagement_mask|=1u<<i;
        }
    }
    int64_t remaining=(int64_t)engaged.num_required_to_evade-engaged.fully_engaged_evaded;
    if(remaining<=0){if(engaged.num_required_to_evade==INT32_MAX)return false;engaged.num_required_to_evade++;remaining++;}
    int64_t additional=(int64_t)engaged.fully_engaged-remaining;
    if(additional>0){if((uint64_t)engaged.num_required_to_evade+(uint64_t)additional>INT32_MAX)return false;engaged.num_required_to_evade+=(uint32_t)additional;}
    if(engaged.num_required_to_evade&&next.status==0&&remaining<=(int64_t)engaged.backup_trigger_count){
        next.status=1;next.backup_timer=backup;
    }
    *s=next;*e=engaged;return true;
}
