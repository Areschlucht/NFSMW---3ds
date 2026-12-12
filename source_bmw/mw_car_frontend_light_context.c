#include "mw_car_frontend_light_context.h"
#include <math.h>
#include <string.h>
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float real(const unsigned char *p)
{uint32_t bits=word(p);float value;memcpy(&value,&bits,4);return value;}
static uint32_t crc(const unsigned char *p,size_t n)
{uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=c>>1^((0u-(c&1u))&0xedb88320u);}return ~c;}
static bool record(const unsigned char *p,unsigned garage,MwCarHarmonicContext *out)
{
    static const uint32_t addresses[5]={0x8046123cu,0x804612c4u,0x804611b4u,0x804610a4u,0x8046112cu};
    if(word(p)!=garage||word(p+4)!=addresses[garage-1]||word(p+8)||word(p+12)||word(p+160))return false;
    for(unsigned i=164;i<176;i++)if(p[i])return false;
    MwCarHarmonicContext result={0};
    for(unsigned i=0;i<16;i++){
        result.colour[i]=real(p+16+i*4);result.direction[i]=real(p+80+i*4);
        if(!isfinite(result.colour[i])||!isfinite(result.direction[i]))return false;
        if((i>=12||i%4==3)&&(result.colour[i]!=0||result.direction[i]!=0))return false;
    }
    for(unsigned i=0;i<4;i++){result.eye[i]=real(p+144+i*4);if(result.eye[i]!=0)return false;}
    for(unsigned light=0;light<3;light++){
        float norm=0;for(unsigned axis=0;axis<3;axis++)norm+=result.direction[axis*4+light]*result.direction[axis*4+light];
        if(norm<.999f||norm>1.001f)return false;
    }
    if(out)*out=result;
    return true;
}
bool mw_car_frontend_light_contexts_open(MwCarFrontendLightContexts *out,const void *data,size_t bytes)
{
    if(!out||!data||bytes!=976)return false;
    const unsigned char *p=data;
    static const char dol[]="\x33\xc5\xea\xe6\x99\xf8\x71\xbe\xac\x05\x9b\x69\x32\x47\x5c\xad\x5e\x9f\x61\x0b\xb2\xb2\x29\x8e\x04\x6d\x04\x37\x57\xb9\x41\x66";
    static const char rigs[]="\x42\x3e\x86\x66\xc2\x35\xc4\x8c\xd5\x1e\x14\x65\xd0\x0c\xd4\x13\xd6\x61\xe2\x67\x15\xd4\x4d\xaf\xaa\x73\x2d\x43\xd6\x2b\x95\xaa";
    if(memcmp(p,"NFL1",4)||word(p+4)!=1||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16)||
       word(p+16)!=5||word(p+20)!=176||word(p+24)!=96||word(p+28)||memcmp(p+32,dol,32)||memcmp(p+64,rigs,32))return false;
    for(unsigned i=0;i<5;i++)if(!record(p+96+i*176,i+1,NULL))return false;
    *out=(MwCarFrontendLightContexts){p,bytes};return true;
}
bool mw_car_frontend_light_context(const MwCarFrontendLightContexts *bank,uint32_t garage,MwCarHarmonicContext *out)
{return bank&&bank->data&&bank->bytes==976&&out&&garage>=1&&garage<=5&&record(bank->data+96+(garage-1)*176,garage,out);}
