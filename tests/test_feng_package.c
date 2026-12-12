#include "mw_feng_package.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t word(const unsigned char *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put(unsigned char *p,uint32_t w){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(w>>(i*8));}
static void reject(MwFengPackage *p,const void *data,size_t bytes){
    MwFengPackage before=*p;assert(!mw_feng_package_open(p,data,bytes));assert(!memcmp(p,&before,sizeof before));
}
static unsigned long cases;
static void test_file(const char *path){
    FILE *f=fopen(path,"rb");assert(f);assert(!fseek(f,0,SEEK_END));long length=ftell(f);assert(length>0);rewind(f);
    size_t bytes=(size_t)length;unsigned char *data=malloc(bytes),*bad=malloc(bytes);assert(data&&bad);assert(fread(data,1,bytes,f)==bytes);assert(!fclose(f));
    MwFengPackage p;memset(&p,0xa5,sizeof p);assert(mw_feng_package_open(&p,data,bytes));
    for(size_t n=0;n<bytes;n++){reject(&p,data,n);cases++;}
    reject(&p,NULL,bytes);reject(&p,data,0x4000001);cases+=2;
    memcpy(bad,data,bytes);put(bad,0);reject(&p,bad,bytes);cases++;
    memcpy(bad,data,bytes);put(bad+4,0xffffffff);reject(&p,bad,bytes);cases++;
    /* Root child extents and critical resource counts cannot escape parents. */
    for(size_t at=8;at<bytes;at+=8+(size_t)word(data+at+4)){
        assert(bytes-at>=8);memcpy(bad,data,bytes);put(bad+at+4,0xffffffff);reject(&p,bad,bytes);cases++;
    }
    memcpy(bad,data,bytes);size_t request=(size_t)(p.requests.data-data);put(bad+request,p.resource_count+1);reject(&p,bad,bytes);cases++;
    if(p.resource_count){memcpy(bad,data,bytes);put(bad+request+8,0xffffffff);reject(&p,bad,bytes);cases++;}
    if(p.object_count){
        MwFengObject first;assert(mw_feng_object(&p,0,&first));MwFengSpan tag;
        assert(mw_feng_object_tag(&first,"OP",&tag));size_t props=(size_t)(tag.data-data);
        memcpy(bad,data,bytes);put(bad+props+12,p.resource_count);reject(&p,bad,bytes);cases++;
        assert(mw_feng_object_tag(&first,"SA",&tag));size_t state=(size_t)(tag.data-data);
        memcpy(bad,data,bytes);put(bad+state+16,0x7fc00000);reject(&p,bad,bytes);cases++;
        MwFengObject old=first;assert(!mw_feng_object(&p,p.object_count,&first));assert(!memcmp(&first,&old,sizeof old));
        MwFengSpan span={data,17},before=span;assert(!mw_feng_object_tag(&first,"??",&span));assert(!memcmp(&span,&before,sizeof span));
        if(p.object_count>1){MwFengObject second;assert(mw_feng_object(&p,1,&second));assert(mw_feng_object_tag(&second,"OP",&tag));memcpy(bad,data,bytes);put(bad+(size_t)(tag.data-data),first.guid);reject(&p,bad,bytes);cases++;}
        bool parent_tested=false,field_tested=false;
        for(uint32_t i=0;i<p.object_count;i++){
            MwFengObject o;assert(mw_feng_object(&p,i,&o));
            if(o.has_parent&&!parent_tested){assert(mw_feng_object_tag(&o,"PA",&tag));memcpy(bad,data,bytes);put(bad+(size_t)(tag.data-data),o.guid);reject(&p,bad,bytes);cases++;parent_tested=true;}
            for(uint32_t j=0;j<o.script_count;j++){
                MwFengScriptView script;assert(mw_feng_object_script(&o,j,&script));
                if(script.track_count&&!field_tested){
                    for(size_t at=0;at<script.tags.bytes;){
                        const unsigned char *t=script.tags.data+at;size_t n=t[2]|(size_t)t[3]<<8;
                        if(t[0]=='F'&&t[1]=='I'){memcpy(bad,data,bytes);bad[(size_t)(t-data)+5]=20;reject(&p,bad,bytes);cases++;field_tested=true;break;}
                        at+=4+n;
                    }
                }
                for(uint32_t k=0;k<script.track_count;k++){
                    MwFengTrackView track;assert(mw_feng_script_track(&script,k,&track));
                    uint32_t result[4]={1,2,3,4},saved[4];memcpy(saved,result,sizeof saved);int32_t stamp=123;
                    assert(!mw_feng_track_key(&track,track.key_count,&stamp,result));assert(stamp==123&&!memcmp(saved,result,sizeof saved));
                }
            }
        }
    }
    free(bad);free(data);
}
int main(int argc,char **argv){assert(argc>1);for(int i=1;i<argc;i++)test_file(argv[i]);printf("Native FNG: %d originals, %lu rejected truncation/corruption cases, borrowed-view traversal pass.\n",argc-1,cases);return 0;}
