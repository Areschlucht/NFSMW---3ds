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
    assert(rockport_options_adjust(&o, OPT_CONTROLS, 1) && o.classic);
    assert(!rockport_options_adjust(&o, OPT_BACK, 1));
    assert(rockport_options_adjust(&o, OPT_MUSIC, 1) && o.music == 0);
    assert(rockport_options_adjust(&o, OPT_ENGINE, -1) && o.engine == 9);
    assert(rockport_options_adjust(&o, OPT_UNITS, 1) && o.imperial);
    assert(rockport_options_adjust(&o, OPT_CAMERA, 1) && o.camera == 0);
    assert(rockport_options_save(&o, "./"));
    assert(rockport_options_adjust(&o, OPT_CAMERA, -1) && o.camera == 3);
    assert(rockport_options_save(&o, "./"));
    rockport_options_load(&o, "./");
    assert(o.classic && o.sequence == 2 && o.camera == 3 && o.engine == 9 && o.music == 0 && o.imperial);
    FILE *f = fopen("options-0.bin","r+b");
    assert(f && !fseek(f, 5, SEEK_SET) && fputc(1,f) == 1 && !fclose(f));
    rockport_options_load(&o, "./");
    assert(o.sequence == 1 && o.camera == 0 && o.engine == 9);
    assert(strstr(rockport_option_label(&o, OPT_UNITS),"MPH"));
    assert(strstr(rockport_option_label(&o, OPT_CAMERA),"BUMPER"));
    assert(!rockport_options_save(&o, "./missing/") && o.sequence == 1);
}
