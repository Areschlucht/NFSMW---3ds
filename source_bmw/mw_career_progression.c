#include "mw_career_progression.h"
#include <string.h>
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
bool mw_career_progression_bin(const MwCareerProgressionPack *v,unsigned bin,MwCareerBin *out){
    if(!v||!v->data||!out||bin<1||bin>16)return false;
    const unsigned char *p=v->data+128+(bin-1)*48;
    MwCareerBin b={.key=word(p),.index=word(p+4),.required_wins=word(p+8),
        .required_challenges=word(p+12),.required_bounty=word(p+16),
        .world_first=word(p+20),.world_count=word(p+24),.boss_first=word(p+28),
        .boss_count=word(p+32),.initial_first=word(p+36),.initial_count=word(p+40)};
    *out=b;return true;
}
bool mw_career_progression_race(const MwCareerProgressionPack *v,unsigned bin,
    unsigned list,unsigned index,MwCareerProgressionRace *out){
    MwCareerBin b;
    if(!out||list>MW_CAREER_RACES_INITIAL||!mw_career_progression_bin(v,bin,&b))return false;
    uint32_t first=list==0?b.world_first:list==1?b.boss_first:b.initial_first;
    uint32_t count=list==0?b.world_count:list==1?b.boss_count:b.initial_count;
    if(index>=count||first>=v->refs||index>=v->refs-first)return false;
    const unsigned char *p=v->data+128+16*48+(size_t)(first+index)*8;
    *out=(MwCareerProgressionRace){word(p),word(p+4)};return true;
}
bool mw_career_progression_initial(const MwCareerProgressionPack *v,unsigned bin,uint32_t event){
    MwCareerBin b;if(!event||!mw_career_progression_bin(v,bin,&b))return false;
    for(uint32_t i=0;i<b.initial_count;i++){MwCareerProgressionRace r;
        if(!mw_career_progression_race(v,bin,MW_CAREER_RACES_INITIAL,i,&r))return false;
        if(r.key==event)return true;
    }return false;
}
bool mw_career_progression_rival_ready(const MwCareerBin *b,uint32_t wins,
    uint32_t challenges,uint32_t bounty){
    return b&&b->index>=1&&b->index<=16&&wins>=b->required_wins&&
        challenges>=b->required_challenges&&bounty>=b->required_bounty;
}
bool mw_career_progression_open(MwCareerProgressionPack *out,const void *data,size_t bytes){
    if(!out||!data||bytes<128+16*48||bytes>65536)return false;
    const unsigned char *p=data;uint32_t refs=word(p+20);
    static const unsigned char hashes[96]={
        0x7a,0xc9,0x81,0x13,0xd9,0x31,0xcd,0x90,0xc6,0x8d,0xbd,0xb8,0xe6,0xba,0x94,0xc6,0x43,0xee,0xf8,0x5a,0x9a,0xf0,0x76,0xa5,0xf2,0xe7,0x1a,0xc4,0x07,0x2d,0x9a,0xb6,
        0x5b,0x69,0xc4,0x4f,0xfc,0xfc,0x70,0x13,0xa3,0xf2,0x49,0x00,0xb3,0x36,0x17,0x00,0x2b,0x1f,0x68,0xf2,0x48,0x4a,0x91,0x08,0xda,0xa5,0xbf,0xe5,0xd7,0x2a,0xd2,0x0c,
        0x33,0xc5,0xea,0xe6,0x99,0xf8,0x71,0xbe,0xac,0x05,0x9b,0x69,0x32,0x47,0x5c,0xad,0x5e,0x9f,0x61,0x0b,0xb2,0xb2,0x29,0x8e,0x04,0x6d,0x04,0x37,0x57,0xb9,0x41,0x66};
    if(memcmp(p,"NCP1",4)||word(p+4)!=1||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16)||
       word(p+16)!=16||refs>4096||word(p+24)!=48||word(p+28)!=8||
       bytes!=128+16*48+(uint64_t)refs*8||memcmp(p+32,hashes,sizeof(hashes)))return false;
    MwCareerProgressionPack v={p,bytes,refs};uint32_t cursor=0;
    for(unsigned bin=1;bin<=16;bin++){
        MwCareerBin b;if(!mw_career_progression_bin(&v,bin,&b)||!b.key||b.index!=bin||word(p+128+(bin-1)*48+44))return false;
        uint32_t starts[3]={b.world_first,b.boss_first,b.initial_first},counts[3]={b.world_count,b.boss_count,b.initial_count};
        for(unsigned list=0;list<3;list++){
            if(starts[list]!=cursor||counts[list]>refs-cursor)return false;
            for(uint32_t i=0;i<counts[list];i++){
                MwCareerProgressionRace r;if(!mw_career_progression_race(&v,bin,list,i,&r)||!r.key)return false;
                for(uint32_t j=0;j<i;j++){MwCareerProgressionRace prior;
                    if(!mw_career_progression_race(&v,bin,list,j,&prior)||prior.key==r.key)return false;
                }
            }cursor+=counts[list];
        }
    }
    if(cursor!=refs)return false;
    *out=v;return true;
}
