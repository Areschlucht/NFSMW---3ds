#include "rockport_options.h"
#include <stdio.h>
#include <string.h>

/* Two small alternating slots. An interrupted write leaves the other slot
   untouched. The sequence and its inverse are stored little endian. */
static bool path(char out[160], const char *root, unsigned slot)
{
    int n = snprintf(out, 160, "%soptions-%u.bin", root, slot);
    return n >= 0 && n < 160;
}

static bool load_slot(RockportOptions *out, const char *root, unsigned slot)
{
    char name[160];
    if (!path(name, root, slot)) return false;
    FILE *f = fopen(name, "rb");
    if (!f) return false;
    uint8_t data[20];
    bool ok = fread(data, 1, sizeof data, f) == sizeof data && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    if (!ok || memcmp(data, "MWO1", 4)) return false;
    for (unsigned i = 4; i < 12; ++i)
        if ((data[i] ^ data[i+8]) != 255) return false;
    uint32_t sequence = 0;
    for (unsigned i = 0; i < 4; ++i) sequence |= (uint32_t)data[8+i] << (8*i);
    if ((sequence & 1) != slot || data[4]>10 || data[5]>10 || data[6]>3 || data[7]>3) return false;
    *out = (RockportOptions){data[4],data[5],data[6]&1,data[7],data[6]>>1,sequence};
    return true;
}

void rockport_options_load(RockportOptions *out, const char *root)
{
    RockportOptions second;
    *out = (RockportOptions){10,10,0,3,0,0};
    bool first = load_slot(out, root, 0);
    if (load_slot(&second, root, 1) && (!first || second.sequence - out->sequence < 0x80000000u))
        *out = second;
}

bool rockport_options_save(RockportOptions *o, const char *root)
{
    char name[160];
    uint32_t next = o->sequence + 1;
    if (!path(name, root, next & 1)) return false;
    uint8_t data[20] = {'M','W','O','1',o->music,o->engine,o->imperial | (o->classic << 1),o->camera};
    for (unsigned i = 0; i < 4; ++i) data[8+i] = next >> (i*8);
    for (unsigned i = 4; i < 12; ++i) data[i+8] = ~data[i];
    FILE *f = fopen(name, "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, sizeof data, f) == sizeof data;
    RockportOptions verify;
    if (fclose(f) || !ok || !load_slot(&verify, root, next & 1) ||
        verify.sequence != next || verify.music != o->music || verify.engine != o->engine ||
        verify.classic != o->classic || verify.camera != o->camera || verify.imperial != o->imperial) return false;
    o->sequence = next;
    return true;
}

bool rockport_options_adjust(RockportOptions *o, unsigned row, int direction)
{
    if (row == OPT_CONTROLS) { o->classic ^= 1; return true; }
    if (row < OPT_MUSIC || row > OPT_CAMERA) return false;
    uint8_t *fields[] = {&o->music, &o->engine, &o->imperial, &o->camera};
    unsigned ranges[] = {11,11,2,4};
    unsigned i = row - OPT_MUSIC, n = ranges[i];
    *fields[i] = (*fields[i] + (direction < 0 ? n-1 : 1)) % n;
    return true;
}

const char *rockport_option_label(const RockportOptions *o, unsigned row)
{
    static const char *views[] = {"BUMPER","HOOD","CLOSE","FAR"};
    static char labels[OPT_COUNT][32];
    switch (row) {
    case OPT_CONTROLS: return o->classic ? "CONTROLS  3DS" : "CONTROLS  GAMECUBE";
    case OPT_MUSIC: snprintf(labels[row],32,"MUSIC  %u%%",10u*o->music); break;
    case OPT_ENGINE: snprintf(labels[row],32,"ENGINE  %u%%",10u*o->engine); break;
    case OPT_UNITS: return o->imperial ? "SPEED  MPH" : "SPEED  KM/H";
    case OPT_CAMERA: snprintf(labels[row],32,"CAMERA  %s",views[o->camera]); break;
    case OPT_BACK: return "BACK";
    case OPT_EXIT: return "EXIT";
    default: return "";
    }
    return labels[row];
}
