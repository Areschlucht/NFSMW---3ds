#include "mw_nis_rev.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc,char **argv)
{
    size_t size=4+3*sizeof(MwRevPoint);
    MwRevCurve *c=malloc(size);
    assert(c);
    c->count=3;
    c->points[0]=(MwRevPoint){0,1000,0};
    c->points[1]=(MwRevPoint){1,3000,100};
    c->points[2]=(MwRevPoint){1,4000,75};
    float rpm,load;
    assert(mw_rev_valid(c,size)&&!mw_rev_valid(c,size-1));
    assert(mw_rev_sample(c,1,&rpm,&load)&&rpm==4000&&load==.75f);
    assert(mw_rev_sample(c,.5f,&rpm,&load)&&rpm==2000&&load==.5f);
    assert(!mw_rev_sample(c,1.1f,&rpm,&load));
    c->points[2].time=.5f;
    assert(!mw_rev_valid(c,size));
    c->count=0;
    assert(!mw_rev_valid(c,size)&&!mw_rev_sample(c,0,&rpm,&load));
    free(c);
    for(int i=1;i<argc;i++){
        FILE *f=fopen(argv[i],"rb");
        assert(f&&fseek(f,0,SEEK_END)==0);
        long bytes=ftell(f);
        assert(bytes>0);
        rewind(f);
        c=malloc(bytes);
        assert(c&&fread(c,1,bytes,f)==(size_t)bytes&&mw_rev_valid(c,bytes));
        fclose(f);
        for(unsigned j=0;j<c->count;j++){
            assert(mw_rev_sample(c,c->points[j].time,&rpm,&load));
            assert(rpm>0&&load>=0&&load<=1);
        }
        free(c);
    }
}
