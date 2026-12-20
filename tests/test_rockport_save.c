#define _POSIX_C_SOURCE 200809L
#include "rockport_save.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static bool corrupt;
size_t __real_fwrite(const void *, size_t, size_t, FILE *);
size_t __wrap_fwrite(const void *src, size_t width, size_t count, FILE *file)
{
    size_t written = __real_fwrite(src, width, count, file);
    if (corrupt) fputc(0, file);
    return written;
}
static void check(const char *name, int expected)
{
    FILE *f = fopen(name, "rb");
    assert(f);
    for (unsigned i = 0; i < 1025; ++i) assert(fgetc(f) == expected);
    assert(fgetc(f) == EOF);
    fclose(f);
}
int main(int argc, char **argv)
{
    assert(argc == 2 && !chdir(argv[1]));
    unsigned char data[1025] = {0};
    assert(!rockport_save_publish("./", 0, ROCKPORT_STORY, data, sizeof data));
    for (int kind = 0; kind <= 1; ++kind) {
        const char *path = kind ? "career-00000001.nps" : "career-00000001.ncs";
        memset(data, 10, sizeof data);
        assert(rockport_save_publish("./", 1, kind, data, sizeof data));
        corrupt = true;
        memset(data, 20, sizeof data);
        assert(!rockport_save_publish("./", 1, kind, data, sizeof data));
        check(path, 10);
        corrupt = false;
        assert(rockport_save_publish("./", 1, kind, data, sizeof data));
        check(path, 20);
        check(kind ? "career-00000001.nps.bak" : "career-00000001.bak", 10);
    }
}
