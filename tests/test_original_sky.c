#include "nfs_scene.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc,char **argv)
{
    assert(argc==3);
    for(int pass=1;pass<argc;pass++){
        FILE *f=fopen(argv[pass],"rb");assert(f);
        assert(!fseek(f,0,SEEK_END));long size=ftell(f);assert(size>32);rewind(f);
        unsigned char *data=malloc((size_t)size);assert(data);
        assert(fread(data,1,(size_t)size,f)==(size_t)size);fclose(f);
        NfsScene scene;assert(nfs_scene_decode(data,(size_t)size,&scene));
        assert(scene.vertex_count==528&&scene.batch_count==15&&scene.texture_count==2);
        for(unsigned i=0;i<scene.vertex_count;i++)assert(scene.vertices[i].color[3]==1);
        assert(scene.textures[0].flags&1u); /* Actual cap/cloud pixels blend. */
        nfs_scene_free(&scene);free(data);
    }
    puts("Both original sky passes admitted by native scene reader.");return 0;
}
