#include "mw_ambience.h"
#include <assert.h>
#include <stdio.h>
int main(int argc,char **argv)
{
    uint8_t map[MW_AMBIENCE_BYTES]={0};
    assert(mw_ambient_clip(NULL,0,0,0)==35);
    map[128]=1;
    map[138]=1;
    map[80]=2;
    assert(mw_ambient_clip(map,sizeof map,-400,200)==37);
    assert(mw_ambient_clip(map,sizeof map-1,-400,200)==35);
    map[136]=1; /* cycle */
    assert(mw_ambient_clip(map,sizeof map,-400,200)==35);
    map[137]=255;
    assert(mw_ambient_clip(map,sizeof map,-400,200)==35);
    if(argc==3){
        FILE *f=fopen(argv[2],"rb");
        assert(f && fread(map,1,sizeof map,f)==sizeof map && fgetc(f)==EOF);
        fclose(f);
        const int probes[][3]={{-4040,240,35},{3540,-420,36},{4260,140,37},
          {-1220,2460,32},{-320,2920,34},{240,-440,33},{-140,-420,31},
          {820,-860,39},{580,-860,38}};
        for(unsigned i=0;i<9;i++)
            assert(mw_ambient_clip(map,sizeof map,probes[i][0],probes[i][1])==(unsigned)probes[i][2]);
    }
    return 0;
}
