#include "mw_harmonic_raw.h"
#include <math.h>
#include <string.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|(unsigned)p[1]<<8);}
static float f32(const unsigned char *p){uint32_t b=u32(p);float f;memcpy(&f,&b,4);return f;}
static double f64(const unsigned char *p)
{uint64_t b=(uint64_t)u32(p)|(uint64_t)u32(p+4)<<32;double f;memcpy(&f,&b,8);return f;}
static uint32_t crc32(const unsigned char *p,size_t n)
{uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=c>>1^(0xedb88320u&(0u-(c&1u)));}return ~c;}
static uint32_t rotr(uint32_t x,unsigned n){return x>>n|x<<(32-n);}
static void sha_block(uint32_t h[8],const unsigned char p[64])
{
    static const uint32_t k[64]={
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t w[64];for(unsigned i=0;i<16;i++)w[i]=(uint32_t)p[i*4]<<24|(uint32_t)p[i*4+1]<<16|(uint32_t)p[i*4+2]<<8|p[i*4+3];
    for(unsigned i=16;i<64;i++){uint32_t a=w[i-15],b=w[i-2];w[i]=w[i-16]+(rotr(a,7)^rotr(a,18)^(a>>3))+w[i-7]+(rotr(b,17)^rotr(b,19)^(b>>10));}
    uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],v=h[7];
    for(unsigned i=0;i<64;i++){
        uint32_t t=v+(rotr(e,6)^rotr(e,11)^rotr(e,25))+((e&f)^(~e&g))+k[i]+w[i];
        uint32_t s=(rotr(a,2)^rotr(a,13)^rotr(a,22))+((a&b)^(a&c)^(b&c));
        v=g;g=f;f=e;e=d+t;d=c;c=b;b=a;a=t+s;
    }
    h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=v;
}
static bool sha_matches(const unsigned char *p,size_t n,const unsigned char digest[32])
{
    uint32_t h[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    uint64_t bits=(uint64_t)n*8;size_t at=0;
    while(n-at>=64){sha_block(h,p+at);at+=64;}
    unsigned char tail[128]={0};size_t left=n-at;memcpy(tail,p+at,left);tail[left]=128;
    size_t bytes=left<56?64:128;
    for(unsigned i=0;i<8;i++)tail[bytes-1-i]=(unsigned char)(bits>>(i*8));
    sha_block(h,tail);if(bytes==128)sha_block(h,tail+64);
    for(unsigned i=0;i<32;i++)if(digest[i]!=(unsigned char)(h[i/4]>>(24-(i%4)*8)))return false;
    return true;
}
bool mw_harmonic_raw_part(const MwHarmonicRaw *r,uint32_t index,MwHarmonicRawPart *out)
{
    if(!r||!r->data||!out||index>=r->part_count)return false;
    const unsigned char *p=r->data+r->part_offset+(size_t)index*256;
    MwHarmonicRawPart q={.name=(const char *)p,.source_offset=u32(p+48),.source_bytes=u32(p+52),.wheel_group=u32(p+56),.adapter_flags=u32(p+60)};
    unsigned n=0;for(;n<48&&p[n];n++){unsigned c=p[n];if(!((c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'))return false;}
    if(!n||n==48||!q.source_bytes||q.source_offset>UINT32_MAX-q.source_bytes||q.wheel_group>4||q.adapter_flags>2||
       (!q.adapter_flags&&q.wheel_group)||(q.adapter_flags&&!q.wheel_group))return false;
    for(unsigned i=n;i<48;i++)if(p[i])return false;
    for(unsigned i=0;i<16;i++){
        q.source_header[i]=f32(p+64+i*4);q.current_adapter[i]=f64(p+128+i*8);
        if(!isfinite(q.source_header[i])||!isfinite(q.current_adapter[i]))return false;
        if(i==0||i==5){if(q.current_adapter[i]!=1&&q.current_adapter[i]!=-1)return false;}
        else if(i==10||i==15){if(q.current_adapter[i]!=1)return false;}
        else if(i<12&&q.current_adapter[i]!=0)return false;
    }
    *out=q;return true;
}
bool mw_harmonic_raw_corner(const MwHarmonicRaw *r,uint32_t index,MwHarmonicRawCorner *out)
{
    if(!r||!r->data||!out||index>=r->corner_count)return false;
    const unsigned char *p=r->data+r->corner_offset+(size_t)index*32;MwHarmonicRawCorner q={0};
    for(unsigned a=0;a<3;a++){q.vertex.position[a]=(int16_t)u16(p+a*2);q.vertex.normal[a]=(int8_t)p[6+a];}
    q.part=r->version==2?p[10]:u16(p+10);q.material_key=u32(p+12);q.original_material_key=u32(p+16);
    q.flags_known=r->version==2;q.source_strip_flags=q.flags_known?(uint16_t)(p[9]|(unsigned)p[11]<<8):0;
    q.position_index=u16(p+20);q.normal_index=u16(p+22);q.colour0_index=u16(p+24);q.colour1_index=u16(p+26);q.uv_index=u16(p+28);q.descriptor=u16(p+30);
    if((r->version!=1&&r->version!=2)||(r->version==1&&p[9])||q.part>=r->part_count||!q.original_material_key||(!q.material_key&&q.original_material_key!=0xd6d6080au)||
       q.colour0_index!=q.colour1_index||(q.descriptor>>8)!=22)return false;
    *out=q;return true;
}
static void current_values(const MwHarmonicRaw *r,uint32_t i,double viewer[3],double normal[3])
{
    const unsigned char *v=r->data+r->corner_offset+(size_t)i*32;
    unsigned part=r->version==2?v[10]:u16(v+10);
    const unsigned char *p=r->data+r->part_offset+(size_t)part*256;
    double source[3],n[3];
    for(unsigned a=0;a<3;a++){
        double sign=f64(p+128+a*5*8);
        source[a]=(int16_t)u16(v+a*2)/2048.;source[a]=source[a]*sign+f64(p+128+(12+a)*8);
        n[a]=(int8_t)v[6+a]/64.;n[a]*=sign;
    }
    viewer[0]=source[0];viewer[1]=source[2];viewer[2]=-source[1];
    normal[0]=n[0];normal[1]=n[2];normal[2]=-n[1];
}
static bool same_float(float v,const unsigned char *p)
{uint32_t bits;memcpy(&bits,&v,4);return bits==u32(p);}
bool mw_harmonic_raw_open(MwHarmonicRaw *out,const void *data,size_t bytes,const void *body,size_t body_bytes,const void *rig,size_t rig_bytes)
{
    if(!out||!data||!body||!rig||bytes<160||bytes>UINT32_MAX||body_bytes<32||!rig_bytes||rig_bytes>4*1024*1024)return false;
    const unsigned char *p=data,*n=body,*w=rig;uint32_t format=u32(p+4),nv=u32(p+16),np=u32(p+20),version=u32(n+4),nt=u32(n+16),nb=u32(n+12);
    if(!((format==1&&!memcmp(p,"NHR1",4))||(format==2&&!memcmp(p,"NHR2",4)))||u32(p+8)!=bytes||u32(p+12)!=crc32(p+16,bytes-16)||
       !nv||nv>MW_HARMONIC_RAW_MAX_CORNERS||!np||np>MW_HARMONIC_RAW_MAX_PARTS||u32(p+24)!=256||u32(p+28)!=32||
       u32(p+32)!=160||u32(p+36)!=160+np*256||bytes!=160+(size_t)np*256+(size_t)nv*32)return false;
    for(unsigned i=44;i<64;i++)if(p[i])return false;
    unsigned source_bits=0;for(unsigned i=64;i<96;i++)source_bits|=p[i];if(!source_bits)return false;
    if(memcmp(n,"NFM1",4)||(version!=1&&version!=2)||u32(n+8)!=nv||nv%3||!nt||nt>128||!nb||nb>2048||nb>nv||u32(n+28)||
       u32(n+20)!=body_bytes-32||body_bytes!=32+(size_t)nt*16+(size_t)nb*16+(size_t)nv*(version==1?32:48)||
       u32(n+24)!=u32(p+40)||u32(n+24)!=crc32(n+32,body_bytes-32)||!sha_matches(n,body_bytes,p+96)||!sha_matches(rig,rig_bytes,p+128))return false;
    if(rig_bytes<128||memcmp(w,"NWA1",4)||u32(w+4)!=1||u32(w+8)!=4||u32(w+12)!=nb||u32(w+16)!=96+nb*4||
       rig_bytes!=128+(size_t)nb*4||u32(w+20)!=crc32(w+32,rig_bytes-32)||u32(w+24)!=u32(p+40)||u32(w+28))return false;
    MwHarmonicRaw r={.data=p,.bytes=bytes,.version=format,.corner_count=nv,.part_count=np,.part_offset=160,.corner_offset=160+np*256,
        .scene_crc=u32(p+40),.geometry_sha256=p+64,.nfm_sha256=p+96,.rig_sha256=p+128};
    for(uint32_t i=0;i<np;i++){MwHarmonicRawPart part;if(!mw_harmonic_raw_part(&r,i,&part))return false;}
    for(uint32_t i=0;i<nv;i++){MwHarmonicRawCorner corner;if(!mw_harmonic_raw_corner(&r,i,&corner))return false;}
    double low[3]={0},high[3]={0};
    for(uint32_t i=0;i<nv;i++){
        double viewer[3],normal[3];current_values(&r,i,viewer,normal);
        for(unsigned a=0;a<3;a++){
            if(!isfinite(viewer[a])||!isfinite(normal[a]))return false;
            if(!i||viewer[a]<low[a])low[a]=viewer[a];
            if(!i||viewer[a]>high[a])high[a]=viewer[a];
        }
    }
    for(unsigned a=0;a<3;a++){
        r.center_viewer[a]=(low[a]+high[a])*.5;
        double extent=(high[a]-low[a])*.5;if(extent>r.half_extent)r.half_extent=extent;
    }
    if(!isfinite(r.half_extent)||r.half_extent<=0)return false;
    size_t vertices=32+(size_t)(nt+nb)*16;uint32_t first=0,groups=0;
    for(uint32_t b=0;b<nb;b++){
        const unsigned char *batch=n+32+(size_t)nt*16+(size_t)b*16;
        uint32_t count=u32(batch+4),group=u32(w+128+b*4);
        if(u32(batch)!=first||!count||count%3||count>nv-first||u32(batch+8)>=nt||u32(batch+12)||group>4)return false;
        groups|=1u<<group;
        for(uint32_t i=first;i<first+count;i++){
            const unsigned char *corner=p+r.corner_offset+(size_t)i*32;
            unsigned part_index=r.version==2?corner[10]:u16(corner+10);
            const unsigned char *part=p+r.part_offset+(size_t)part_index*256;
            if(u32(part+56)!=group)return false;
            double viewer[3],normal[3];current_values(&r,i,viewer,normal);
            const unsigned char *actual=n+vertices+(size_t)i*(version==1?32:48);
            for(unsigned a=0;a<3;a++)if(!same_float((float)((viewer[a]-r.center_viewer[a])/r.half_extent),actual+a*4)||
                !same_float((float)normal[a],actual+12+a*4))return false;
        }
        first+=count;
    }
    if(first!=nv||groups!=31)return false;
    *out=r;return true;
}
