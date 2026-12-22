#include "rockport_options.h"
#include <stdio.h>
#include "mw_trax_catalog.inc"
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
    uint8_t data[40];
    size_t size=fread(data,1,sizeof data,f);
    bool ok = fgetc(f)==EOF && !ferror(f);
    fclose(f);
    bool legacy = size==20 && !memcmp(data,"MWO1",4);
    bool v2 = size==36 && !memcmp(data,"MWO2",4);
    bool v3 = size==40 && !memcmp(data,"MWO3",4);
    if (!ok || (!legacy && !v2 && !v3)) return false;
    if (v3 && (data[20]>10 || data[21]>10)) return false;
    unsigned span = legacy ? 8 : v2 ? 16 : 18;
    for (unsigned i=4; i<4+span; ++i)
        if ((data[i]^data[i+span])!=255) return false;
    uint32_t sequence = 0;
    for (unsigned i=0; i<4; ++i) sequence |= (uint32_t)data[8+i] << (8*i);
    if ((sequence & 1)!=slot || data[4]>10 || data[5]>10 ||
        data[6]>(legacy ? 3 : 15) || data[7]>3) return false;
    MwTrax trax=mw_trax_defaults();
    if (!legacy) {
        trax.pursuit=!!(data[6]&4);
        trax.shuffle=!!(data[6]&8);
        for (unsigned j=0; j<2; ++j) {
            uint32_t mask=0;
            for (unsigned i=0; i<4; ++i) mask |= (uint32_t)data[12+4*j+i]<<(8*i);
            if (mask & ~MW_TRAX_ALL) return false;
            trax.mask[j]=mask;
        }
    }
    *out = (RockportOptions){data[4],data[5],data[6]&1,data[7],(data[6]>>1)&1,sequence,trax,
        v3 ? data[20] : 10, v3 ? data[21] : 10};
    return true;
}

void rockport_options_load(RockportOptions *out, const char *root)
{
    RockportOptions second;
    *out = (RockportOptions){10,10,0,3,0,0,mw_trax_defaults(),10,10};
    bool first = load_slot(out, root, 0);
    if (load_slot(&second, root, 1) && (!first || second.sequence - out->sequence < 0x80000000u))
        *out = second;
}

bool rockport_options_save(RockportOptions *o, const char *root)
{
    char name[160];
    uint32_t next = o->sequence + 1;
    if (!path(name, root, next & 1)) return false;
    uint8_t data[40] = {'M','W','O','3',o->music,o->engine,o->imperial | (o->classic << 1),o->camera};
    for (unsigned i = 0; i < 4; ++i) data[8+i] = next >> (i*8);
    data[6] |= (o->trax.pursuit<<2) | (o->trax.shuffle<<3);
    for (unsigned j=0; j<2; ++j)
        for (unsigned i=0; i<4; ++i) data[12+4*j+i]=o->trax.mask[j]>>(8*i);
    data[20]=o->speech;
    data[21]=o->effects;
    for (unsigned i=4; i<22; ++i) data[i+18]=~data[i];
    FILE *f = fopen(name, "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, sizeof data, f) == sizeof data;
    RockportOptions verify;
    if (fclose(f) || !ok || !load_slot(&verify, root, next & 1) ||
        verify.sequence != next || verify.music != o->music || verify.engine != o->engine ||
        verify.speech!=o->speech || verify.effects!=o->effects ||
        verify.trax.mask[0]!=o->trax.mask[0] || verify.trax.mask[1]!=o->trax.mask[1] ||
        verify.trax.pursuit!=o->trax.pursuit || verify.trax.shuffle!=o->trax.shuffle ||
        verify.classic != o->classic || verify.camera != o->camera || verify.imperial != o->imperial) return false;
    o->sequence = next;
    return true;
}

bool rockport_options_adjust(RockportOptions *o, unsigned row, int direction)
{
    if (row == OPT_PURSUIT) { o->trax.pursuit = !o->trax.pursuit; return true; }
    if (row == OPT_SHUFFLE) { o->trax.shuffle = !o->trax.shuffle; return true; }
    if (row == OPT_CONTROLS) { o->classic ^= 1; return true; }
    if (row < OPT_MUSIC || row > OPT_CAMERA) return false;
    uint8_t *fields[] = {&o->music, &o->engine, &o->speech, &o->effects, &o->imperial, &o->camera};
    unsigned ranges[] = {11,11,11,11,2,4};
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
    case OPT_SPEECH: snprintf(labels[row],32,"SPEECH  %u%%",10u*o->speech); break;
    case OPT_EFFECTS: snprintf(labels[row],32,"EFFECTS  %u%%",10u*o->effects); break;
    case OPT_UNITS: return o->imperial ? "SPEED  MPH" : "SPEED  KM/H";
    case OPT_CAMERA: snprintf(labels[row],32,"CAMERA  %s",views[o->camera]); break;
    case OPT_TRAX: return "EA TRAX";
    case OPT_PURSUIT: return o->trax.pursuit ? "PURSUIT MUSIC  ON" : "PURSUIT MUSIC  OFF";
    case OPT_SHUFFLE: return o->trax.shuffle ? "PLAY ORDER  SHUFFLE" : "PLAY ORDER  IN ORDER";
    case OPT_BACK: return "BACK";
    case OPT_EXIT: return "EXIT";
    default: return "";
    }
    return labels[row];
}

static unsigned trax_mode(const RockportOptions *o, unsigned row)
{
    return ((o->trax.mask[0]>>row)&1) | (((o->trax.mask[1]>>row)&1)<<1);
}

void rockport_trax_adjust(RockportOptions *o, unsigned row, int direction)
{
    if (row>=MW_TRAX_COUNT) return;
    unsigned mode=(trax_mode(o,row)+(direction<0 ? 3 : 1))&3;
    uint32_t bit=1u<<row;
    for (unsigned j=0; j<2; ++j)
        o->trax.mask[j]=(o->trax.mask[j]&~bit) | ((mode>>j)&1 ? bit : 0);
}

const char *rockport_trax_label(const RockportOptions *o, unsigned row)
{
    static const char *const modes[]={"OFF","MENU","DRIVE","BOTH"};
    static char labels[MW_TRAX_COUNT][64];
    if (row>=MW_TRAX_COUNT) return "";
    snprintf(labels[row],64,"%s  %s",modes[trax_mode(o,row)],trax_catalog[row+1][0]);
    return labels[row];
}

const char *rockport_trax_artist(unsigned row)
{
    return row<MW_TRAX_COUNT ? trax_catalog[row+1][1] : "";
}
