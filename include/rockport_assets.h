#ifndef ROCKPORT_ASSETS_H
#define ROCKPORT_ASSETS_H
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef NFS_ROMFS
#define ASSET_BASE "romfs:"
#define ROOT ASSET_BASE "/"
#else
#define ASSET_BASE "sdmc:/3ds/nfsmw-rockport"
#define ROOT ASSET_BASE "/"
#endif
static inline uint8_t *read_file(const char *path,size_t *size)
{
    FILE *f=fopen(path,"rb");if (!f) return NULL;
    if (fseek(f,0,SEEK_END)) { fclose(f);return NULL; }
    long n=ftell(f);
    if (n<1 || n>8*1024*1024 || fseek(f,0,SEEK_SET)) { fclose(f);return NULL; }
    uint8_t *data=malloc((size_t)n);
    if (!data) { fclose(f);return NULL; }
    bool ok=fread(data,1,(size_t)n,f)==(size_t)n && !ferror(f);fclose(f);
    if (!ok) { free(data);return NULL; }
    *size=(size_t)n;return data;
}
#endif
