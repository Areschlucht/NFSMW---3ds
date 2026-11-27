#include "mw_body_object_collision.h"
#include <math.h>
#include <string.h>
_Static_assert(sizeof(MwBodyObjectReaction)==24,"source collision reaction record");
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned k=0;k<8;k++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
bool mw_body_object_reactions_open(MwBodyObjectReactions *out,const void *data,size_t size){
 if(!out||!data||size!=224)return false;
 const unsigned char *p=data;
 if(memcmp(p,"NRX1",4)||word(p+4)!=1||word(p+8)!=size||word(p+12)!=crc(p+16,size-16)||
 !word(p+16)||word(p+20)!=0xb32682f1u||word(p+24)!=128||word(p+28)!=24)return false;
 static const unsigned char sha[32]={0x5b,0x69,0xc4,0x4f,0xfc,0xfc,0x70,0x13,0xa3,0xf2,0x49,0x00,0xb3,0x36,0x17,0x00,0x2b,0x1f,0x68,0xf2,0x48,0x4a,0x91,0x08,0xda,0xa5,0xbf,0xe5,0xd7,0x2a,0xd2,0x0c};
 if(memcmp(p+32,sha,32))return false;
 for(unsigned k=64;k<128;k++)if(p[k])return false;
 MwBodyObjectReactions r={.collection_key=word(p+16)};
 for(unsigned k=0;k<24;k++){
  uint32_t bits=word(p+128+k*4);float value;memcpy(&value,&bits,4);
  if(!isfinite(value))return false;
  memcpy((unsigned char *)r.reactions+k*4,&value,4);
 }
 *out=r;return true;
}

bool mw_body_object_reaction_bindings_open(MwBodyObjectReactionBindings *out,const void *data,size_t size){
 if(!out||!data||size<128)return false;
 const unsigned char *p=data;uint32_t count=word(p+28);
 if(memcmp(p,"NRB1",4)||word(p+4)!=1||word(p+8)!=size||word(p+12)!=crc(p+16,size-16)||
 !word(p+16)||word(p+20)!=0x22515733u||word(p+24)!=128||count>MW_BODY_OBJECT_REACTION_GOALS||
 size!=128u+count*8u||word(p+68)>1||word(p+72)!=0xb32682f1u||word(p+76)!=8)return false;
 static const unsigned char sha[32]={0x5b,0x69,0xc4,0x4f,0xfc,0xfc,0x70,0x13,0xa3,0xf2,0x49,0x00,0xb3,0x36,0x17,0x00,0x2b,0x1f,0x68,0xf2,0x48,0x4a,0x91,0x08,0xda,0xa5,0xbf,0xe5,0xd7,0x2a,0xd2,0x0c};
 if(memcmp(p+32,sha,32)||((word(p+68)!=0)!=(word(p+64)!=0)))return false;
 for(unsigned k=80;k<128;k++)if(p[k])return false;
 MwBodyObjectReactionBindings b={.ai_collection_key=word(p+16),.default_reaction_key=word(p+64),
 .count=count,.default_present=word(p+68)!=0};
 for(unsigned k=0;k<count;k++){
  if(!word(p+132+k*8))return false;
  b.goals[k]=(MwBodyObjectReactionGoal){word(p+128+k*8),word(p+132+k*8)};
 }
 *out=b;return true;
}
int mw_body_object_select_reactions(const MwBodyObjectReactionBindings *bindings,
 uint32_t old_goal,uint32_t new_goal,uint32_t driver,uint32_t *out){
 if(!bindings||!out||bindings->count>MW_BODY_OBJECT_REACTION_GOALS||
 (bindings->default_present!=(bindings->default_reaction_key!=0)))return -1;
 for(unsigned k=0;k<bindings->count;k++)if(!bindings->goals[k].reaction_key)return -1;
 if(old_goal==new_goal||driver<1||driver>3)return 0;
 uint32_t key=bindings->default_reaction_key;
 for(unsigned k=0;k<bindings->count;k++)if(bindings->goals[k].goal_key==new_goal){key=bindings->goals[k].reaction_key;break;}
 *out=key;return 1;
}
