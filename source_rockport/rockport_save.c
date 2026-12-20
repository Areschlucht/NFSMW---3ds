#include "rockport_save.h"
#include "mw_alias_files.h"
#include <stdio.h>
#include <string.h>

static bool save_path(char *out, size_t capacity, const char *root,
                      uint32_t alias, const char *suffix)
{
    int n = snprintf(out, capacity, "%scareer-%08lx%s", root, (unsigned long)alias, suffix);
    return n >= 0 && (size_t)n < capacity;
}

static bool check_pending(const char *path, const unsigned char *data, size_t bytes)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    unsigned char block[512];
    while (bytes) {
        size_t n = bytes < sizeof block ? bytes : sizeof block;
        if (fread(block, 1, n, f) != n || memcmp(block, data, n)) break;
        bytes -= n;
        data += n;
    }
    bool match = !bytes && fgetc(f) == EOF && !ferror(f);
    return fclose(f) == 0 && match;
}

bool rockport_save_publish(const char *root, uint32_t alias, RockportSaveKind kind,
                           const void *data, size_t bytes)
{
    if (!root || !alias || !data || !bytes ||
        (kind != ROCKPORT_STORY && kind != ROCKPORT_PROFILE)) return false;
    bool profile = kind == ROCKPORT_PROFILE;
    char path[160], pending[160], backup[160];
    if (!save_path(path, sizeof path, root, alias, profile ? ".nps" : ".ncs") ||
        !save_path(pending, sizeof pending, root, alias, profile ? ".nps.pending" : ".pending") ||
        !save_path(backup, sizeof backup, root, alias, profile ? ".nps.bak" : ".bak"))
        return false;
    FILE *f = fopen(pending, "wb");
    if (!f) return false;
    bool written = fwrite(data, 1, bytes, f) == bytes && fflush(f) == 0;
    if (fclose(f) || !written || !check_pending(pending, data, bytes)) return false;
    return mw_alias_files_publish(path, pending, backup) == MW_ALIAS_FILES_OK;
}
