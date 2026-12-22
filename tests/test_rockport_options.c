#include "rockport_options.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    assert(argc == 2 && !chdir(argv[1]));
    RockportOptions o;
    rockport_options_load(&o, "./");
    assert(o.music == 10 && o.engine == 10 && !o.imperial && o.camera == 3);
    assert(o.speech==10 && o.effects==10);
    assert(rockport_options_adjust(&o,OPT_SPEECH,1) && o.speech==0);
    assert(rockport_options_adjust(&o,OPT_EFFECTS,-1) && o.effects==9);
    assert(!strcmp(rockport_option_label(&o,OPT_SPEECH),"SPEECH  0%"));
    assert(rockport_options_adjust(&o, OPT_CONTROLS, 1) && o.classic);
    assert(!rockport_options_adjust(&o, OPT_BACK, 1));
    assert(rockport_options_adjust(&o, OPT_MUSIC, 1) && o.music == 0);
    assert(rockport_options_adjust(&o, OPT_ENGINE, -1) && o.engine == 9);
    assert(rockport_options_adjust(&o, OPT_UNITS, 1) && o.imperial);
    assert(rockport_options_adjust(&o, OPT_CAMERA, 1) && o.camera == 0);
    assert(o.trax.pursuit && !o.trax.shuffle);
    assert(rockport_options_adjust(&o,OPT_PURSUIT,1));
    assert(rockport_options_adjust(&o,OPT_SHUFFLE,-1));
    assert(!strcmp(rockport_trax_artist(0),"Hush"));
    assert(!strcmp(rockport_trax_label(&o,0),"MENU  Fired Up"));
    rockport_trax_adjust(&o,0,1);
    assert(!strcmp(rockport_trax_label(&o,0),"DRIVE  Fired Up"));
    assert(rockport_options_save(&o, "./"));
    assert(rockport_options_adjust(&o, OPT_CAMERA, -1) && o.camera == 3);
    assert(rockport_options_save(&o, "./"));
    rockport_options_load(&o, "./");
    assert(!o.speech && o.effects==9);
    assert(!o.trax.pursuit && o.trax.shuffle && (o.trax.mask[1]&1) && !(o.trax.mask[0]&1));
    assert(o.classic && o.sequence == 2 && o.camera == 3 && o.engine == 9 && o.music == 0 && o.imperial);
    FILE *f = fopen("options-0.bin","r+b");
    assert(f && !fseek(f, 5, SEEK_SET) && fputc(1,f) == 1 && !fclose(f));
    rockport_options_load(&o, "./");
    assert(o.sequence == 1 && o.camera == 0 && o.engine == 9);
    assert(strstr(rockport_option_label(&o, OPT_UNITS),"MPH"));
    assert(strstr(rockport_option_label(&o, OPT_CAMERA),"BUMPER"));
    assert(!rockport_options_save(&o, "./missing/") && o.sequence == 1);
    unsigned char legacy[20]={'M','W','O','1',4,8,3,1,2};
    for (unsigned i=4; i<12; ++i) legacy[i+8]=~legacy[i];
    f=fopen("options-0.bin","wb");
    assert(f && fwrite(legacy,1,20,f)==20 && !fclose(f));
    rockport_options_load(&o,"./");
    assert(o.sequence==2 && o.music==4 && o.engine==8 && o.imperial && o.classic && o.camera==1);
    assert(o.trax.pursuit && !o.trax.shuffle && o.trax.mask[0]==mw_trax_defaults().mask[0]);
    assert(o.speech==10 && o.effects==10);
    unsigned char v2[36]={'M','W','O','2',5,3,12,2,3,0,0,0,1,0,0,0,2};
    for(unsigned i=4;i<20;i++)v2[i+16]=~v2[i];
    f=fopen("options-1.bin","wb");
    assert(f && fwrite(v2,1,sizeof v2,f)==sizeof v2 && !fclose(f));
    rockport_options_load(&o,"./");
    assert(o.sequence==3 && o.speech==10 && o.effects==10 && o.music==5 && o.engine==3);
    assert(o.trax.mask[0]==1 && o.trax.mask[1]==2 && o.trax.shuffle && o.trax.pursuit);
    MwTraxCursor cursor={0};
    uint32_t seen=0;
    for (unsigned i=0;i<MW_TRAX_COUNT;i++){
        unsigned song=mw_trax_pick(&cursor,MW_TRAX_ALL,true,i*17);
        assert(song>=1 && song<=MW_TRAX_COUNT);
        seen |= 1u<<(song-1);
    }
    assert(seen==MW_TRAX_ALL && mw_trax_pick(&cursor,0,true,0)==0);
    unsigned last=cursor.last;
    assert(mw_trax_pick(&cursor,MW_TRAX_ALL,true,0)!=last);
}
