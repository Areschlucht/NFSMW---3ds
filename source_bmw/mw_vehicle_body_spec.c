#include "mw_vehicle_body_spec.h"
#include <math.h>
#include <string.h>
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t crc(const unsigned char *p,size_t n)
{uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
bool mw_vehicle_body_spec_open(MwVehicleBodySpec *out,const void *data,size_t size)
{
 if(!out||!data||size!=352)return false;
 const unsigned char *p=data;
 if(memcmp(p,"NBS1",4)||word(p+4)!=1||word(p+8)!=size||word(p+12)!=crc(p+16,size-16)||
 !word(p+16)||!word(p+20)||word(p+24)!=128||word(p+28)!=49)return false;
 static const unsigned char sha[32]={0x5b,0x69,0xc4,0x4f,0xfc,0xfc,0x70,0x13,0xa3,0xf2,0x49,0x00,0xb3,0x36,0x17,0x00,0x2b,0x1f,0x68,0xf2,0x48,0x4a,0x91,0x08,0xda,0xa5,0xbf,0xe5,0xd7,0x2a,0xd2,0x0c};
 if(memcmp(p+32,sha,32))return false;
 for(unsigned i=64;i<128;i++)if(p[i])return false;
 MwVehicleBodySpec s={.physical_key=word(p+16),.spec_key=word(p+20)};
 float *vectors[]={s.collision_box_pad,s.drag,s.world_moment_scale,s.object_moment_scale,
 s.ground_elasticity,s.object_elasticity,s.angular_drag,s.wall_elasticity,s.ground_moment_scale,s.local_cg,
 s.object_friction,s.wall_friction,s.ground_friction,&s.gravity,&s.natural_angular_damping,&s.sleep_velocity};
 unsigned at=128;
 for(unsigned i=0;i<16;i++){unsigned n=i<10?4:i<13?2:1;for(unsigned j=0;j<n;j++,at+=4){
 uint32_t b=word(p+at);float v;memcpy(&v,&b,4);if(!isfinite(v))return false;vectors[i][j]=v;}}
 s.base_material_key=word(p+324);s.default_collision_box_key=word(p+328);
 bool *flags[]={&s.no_ground_collisions,&s.immobile_object_collisions,&s.no_world_collisions,
 &s.instance_collisions_3d,&s.no_object_collisions};
 for(unsigned i=0;i<5;i++){uint32_t v=word(p+332+i*4);if(v>1)return false;*flags[i]=v!=0;}
 *out=s;return true;
}
