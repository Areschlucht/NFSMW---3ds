#include "mw_nis_vehicle_body.h"
#include "mw_body_collision_shapes.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t word(const unsigned char*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float real(const unsigned char*p){uint32_t v=word(p);float f;memcpy(&f,&v,4);return f;}
static int16_t half(const unsigned char*p){return (int16_t)((unsigned)p[0]|(unsigned)p[1]<<8);}
static uint32_t crc(const unsigned char*p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static bool hash(const unsigned char *p,const char *hex){for(unsigned i=0;i<32;i++){unsigned v=0;for(unsigned j=0;j<2;j++){unsigned x=(unsigned char)*hex++;if(x>='0'&&x<='9')x-='0';else x=x-'a'+10;v=v*16+x;}if(p[i]!=v)return false;}return true;}
bool mw_nis_vehicle_body_open(MwNisVehicleBodyProfile *out,const void *nbi,size_t ni,
    const void *nbs,size_t ns,const void *nvp,size_t nv,const void *ndp,size_t nd,const void *bounds,size_t nb){
    const unsigned char *p=nbi,*b=bounds;
    if(!out||!p||ni!=160||!b||nb<64||memcmp(p,"NBI1",4)||word(p+4)!=1||word(p+8)!=ni||word(p+12)!=crc(p+16,ni-16)||word(p+24)!=128||word(p+28)||p[150]||p[151]||p[158]||p[159]||
       !hash(p+32,"5b69c44ffcfc7013a3f24900b33617002b1f68f2484a9108daa5bfe5d72ad20c")||
       !hash(p+96,"33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166"))return false;
    MwNisVehicleBodyProfile v={.physical_key=word(p+16),.model_key=word(p+20)};MwBodyCollisionCompound compound;
    if(!v.physical_key||!v.model_key||mw_body_collision_compound_open(bounds,nb,v.model_key,&compound)||
       !mw_vehicle_body_spec_open(&v.spec,nbs,ns)||!mw_vehicle_source_params_open(&v.owner,nvp,nv)||
       !mw_vehicle_dynamics_params_open(&v.wheels,ndp,nd)||v.spec.physical_key!=v.physical_key||
       v.owner.physical_key!=v.physical_key||v.wheels.physical_key!=v.physical_key||v.owner.chassis_key!=v.wheels.chassis_key)return false;
    int16_t extent[3],extra[3];float tensor[3];
    for(unsigned i=0;i<3;i++){
        extent[i]=half(p+144+i*2);extra[i]=half(p+152+i*2);tensor[i]=real(p+132+i*4);
        if(extent[i]!=half(b+32+i*2)||extra[i]!=half(b+40+i*2))return false;
    }
    if(!mw_original_rigid_body_parameters(real(p+128),extent,tensor,&v.body)||v.body.mass!=v.wheels.mass||!mw_vehicle_model_offset(extra,v.model_offset))return false;
    *out=v;return true;
}
static bool read(const char *root,const char *name,const char *ext,unsigned char **out,size_t *size){
    char path[1024];int n=snprintf(path,sizeof(path),"%s/physics/%s.%s",root,name,ext);if(n<0||(size_t)n>=sizeof(path))return false;
    FILE *f=fopen(path,"rb");if(!f)return false;bool ok=false;
    if(!fseek(f,0,SEEK_END)){long length=ftell(f);if(length>0&&length<=65536&&!fseek(f,0,SEEK_SET)){
        unsigned char *p=malloc((size_t)length);if(p&&fread(p,1,(size_t)length,f)==(size_t)length){*out=p;*size=(size_t)length;ok=true;}else free(p);
    }}fclose(f);return ok;
}
static bool basename48(const unsigned char *p){unsigned n=0;for(;n<48&&p[n];n++)if(!((p[n]>='a'&&p[n]<='z')||(p[n]>='A'&&p[n]<='Z')||(p[n]>='0'&&p[n]<='9')||p[n]=='_'||p[n]=='-'))return false;if(!n||n==48)return false;for(;n<48;n++)if(p[n])return false;return true;}
bool mw_nis_vehicle_body_load(MwNisVehicleBodyProfile *out,const char *root,uint32_t key,char *error,size_t capacity){
    if(!out||!root||!key)return false;
    unsigned char *binding=NULL,*data[5]={0};size_t n=0,sizes[5]={0};bool ok=read(root,"body-bindings","ndb",&binding,&n);
    char profile[48]={0},bounds[48]={0};uint32_t model=0;
    if(ok){ok=n>=16&&!memcmp(binding,"NDB1",4)&&word(binding+4)==1&&word(binding+12)==104;uint32_t count=ok?word(binding+8):0;ok=ok&&count&&count<=256&&n==16+(size_t)count*104;uint32_t previous=0;
        for(unsigned i=0;ok&&i<count;i++){
            const unsigned char *r=binding+16+i*104;uint32_t k=word(r);ok=k&&word(r+4)&&(!i||k>previous)&&basename48(r+8)&&basename48(r+56);previous=k;
            if(ok&&k==key){model=word(r+4);memcpy(profile,r+8,48);memcpy(bounds,r+56,48);}
        }ok=ok&&model;
    }
    const char *ext[]={"nbi","nbs","nvp","ndp","bnd"};
    for(unsigned i=0;ok&&i<5;i++)ok=read(root,i==4?bounds:profile,ext[i],data+i,sizes+i);
    MwNisVehicleBodyProfile next;
    if(ok)ok=mw_nis_vehicle_body_open(&next,data[0],sizes[0],data[1],sizes[1],data[2],sizes[2],data[3],sizes[3],data[4],sizes[4])&&next.physical_key==key&&next.model_key==model;
    if(ok)*out=next;else if(error&&capacity)snprintf(error,capacity,"Missing/mismatched NIS body profile %08lx",(unsigned long)key);
    free(binding);for(unsigned i=0;i<5;i++)free(data[i]);return ok;
}
bool mw_nis_vehicle_body_reset_result(const MwNisVehicleBodyProfile *p,const MwVehicleGroundPlacementHooks *hooks,
    const float position[3],const float forward[3],MwOriginalRigidBody *out,MwVehicleBodyInitialization *initialization,bool *ready){
    if(!p||!hooks||!position||!forward||!out||!initialization||!ready)return false;
    MwVehicleGroundPlacementInput input={.halfextent_y=p->body.halfextent[1],.gravity=p->spec.gravity,.mass=p->body.mass,.has_suspension=true};
    memcpy(input.position,position,12);memcpy(input.forward,forward,12);
    MwPhysicsContactVector mounts[4];mw_physics_contact_mounts(&p->wheels.dimensions,p->wheels.track_width,p->wheels.front_axle,p->wheels.wheel_base,input.halfextent_y,mounts);
    for(unsigned i=0;i<4;i++){input.wheel_local[i][0]=mounts[i].x;input.wheel_local[i][1]=mounts[i].y;input.wheel_local[i][2]=mounts[i].z;}
    for(unsigned i=0;i<2;i++){input.spring_stiffness_lb_inches[i]=p->wheels.axles[i].spring_stiffness;input.ride_height_inches[i]=p->wheels.axles[i].ride_height_inches;}
    MwVehicleBodyConstruction construction={.physical=p->body,.simable_type=1,.active=true};
    memcpy(construction.local_cg,p->spec.local_cg,12);memcpy(construction.drag,p->spec.drag,12);memcpy(construction.angular_drag,p->spec.angular_drag,12);memcpy(construction.position,position,12);
    MwOriginalRigidBody body;MwVehicleBodyInitialization init;MwVehicleGroundPlacement pose;
    bool ok=mw_vehicle_spawn_matrix(forward,NULL,construction.matrix)&&mw_vehicle_body_construct(&construction,&body,&init)&&
        mw_vehicle_ground_placement(&input,hooks,&pose)&&mw_vehicle_body_place(&body,&init,1,pose.matrix,pose.position);
    if(ok){*out=body;*initialization=init;*ready=pose.grounded;}return ok;
}
bool mw_nis_vehicle_body_reset(const MwNisVehicleBodyProfile *p,const MwVehicleGroundPlacementHooks *hooks,
    const float position[3],const float forward[3],MwOriginalRigidBody *out,MwVehicleBodyInitialization *initialization){
    if(!out||!initialization)return false;
    MwOriginalRigidBody b;MwVehicleBodyInitialization init;bool ready;
    if(!mw_nis_vehicle_body_reset_result(p,hooks,position,forward,&b,&init,&ready)||!ready)return false;
    *out=b;*initialization=init;return true;
}
