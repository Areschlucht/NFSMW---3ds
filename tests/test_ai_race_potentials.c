#include "mw_ai_race_potentials.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned char *load(const char *path,size_t *size){FILE*f=fopen(path,"rb");assert(f&&!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0);rewind(f);unsigned char*p=malloc((size_t)n);assert(p&&fread(p,1,(size_t)n,f)==(size_t)n&&!fclose(f));*size=(size_t)n;return p;}
static void put(unsigned char*p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static uint32_t crc(const unsigned char*p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
int main(int argc,char **argv){
 assert(argc==2);size_t n;unsigned char *data=load(argv[1],&n);MwAIRacePotentialPack p;assert(mw_ai_race_potential_pack_open(&p,data,n)&&p.count==44&&p.skills==66);
 MwAIRacePotentialVehicle owner,player,gti;float acceleration[10];bool valid;
 assert(mw_ai_race_potential_stock(&p,0xe32ad9bb,&owner,acceleration,&valid)&&valid);
 assert(mw_ai_race_potential_stock(&p,0x5bff2fb0,&player,NULL,NULL));
 assert(mw_ai_race_potential_stock(&p,0x79054b53,&gti,acceleration,&valid)&&valid&&fabsf(gti.top_speed-77.2168960571289f)<.000001f);
 assert(acceleration[0]>0&&acceleration[9]>0);
 float skill=-1;assert(mw_ai_race_potential_skill(&p,0x653c0870,&skill)&&skill==0);
 assert(!mw_ai_race_potential_skill(&p,0xdeadbeef,&skill)&&skill==0);
 MwAIRacePotentialsInput in={.manager_present=true,.event_present=true,.perpetrator_racer_present=true,.perpetrator_attrib_present=true,.manager_mode=2,.event_skill=skill,.owner=owner,.players=&player,.player_count=1};
 MwAIRacePotentials s={0};assert(mw_ai_race_compute_potentials(&in,&s));
 assert(s.performance_bias[0]==0&&s.performance_bias[1]==0&&s.performance_bias[2]==0);
 assert(s.top_speed==player.top_speed&&s.start_grip==player.static_grip[0]&&s.end_grip>s.start_grip);
 in.event_skill=1;assert(mw_ai_race_compute_potentials(&in,&s));
 assert(s.performance_bias[0]==1&&s.performance_bias[1]==1&&s.performance_bias[2]==1);
 assert(s.top_speed==owner.top_speed&&s.start_grip==owner.static_grip[0]);
 player.performance_present=false;s.performance_bias[0]=.25f;s.performance_bias[1]=.5f;s.performance_bias[2]=.75f;
 assert(mw_ai_race_compute_potentials(&in,&s)&&s.performance_bias[0]==.25f&&s.performance_bias[1]==.5f&&s.performance_bias[2]==.75f);
 in.manager_mode=1;assert(mw_ai_race_compute_potentials(&in,&s)&&s.performance_bias[0]==0&&s.performance_bias[1]==0&&s.performance_bias[2]==0);
 in.pursuit=true;assert(mw_ai_race_compute_potentials(&in,&s)&&s.usable_nos==1&&s.bottle_time==owner.nos_capacity);
 MwAIRacePotentials saved=s;in.owner.mass=0;assert(!mw_ai_race_compute_potentials(&in,&s)&&!memcmp(&s,&saved,sizeof s));
 unsigned char *bad=malloc(n);assert(bad);MwAIRacePotentialPack before=p;
 const unsigned offsets[]={16,20,24,28,32,64,96,128+4,128+20,128+36,128+92};const uint32_t corrupt[]={0,0,0,4097,0,0,0,2,0,0,1};
 for(unsigned i=0;i<sizeof offsets/sizeof *offsets;i++){memcpy(bad,data,n);put(bad+offsets[i],corrupt[i]);put(bad+12,crc(bad+16,n-16));assert(!mw_ai_race_potential_pack_open(&p,bad,n)&&!memcmp(&p,&before,sizeof p));}
 memcpy(bad,data,n);memcpy(bad+224,bad+128,4);put(bad+12,crc(bad+16,n-16));assert(!mw_ai_race_potential_pack_open(&p,bad,n)&&!memcmp(&p,&before,sizeof p));
 free(bad);free(data);puts("AI potentials: actual stock/raw top-speed providers, source opponent skill, player limiting/bias/retention, NOS branches and atomic malformed-cache guards PASS");return 0;
}
