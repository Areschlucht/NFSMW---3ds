#include "mw_feng_resource.h"
#include "mw_feng_package.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FIXTURE_BYTES = 128+8*8*4 };
static const uint32_t KEY = 0x0cd55e13u;

static void put(unsigned char *p, uint32_t value)
{
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
    p[2] = (unsigned char)(value >> 16);
    p[3] = (unsigned char)(value >> 24);
}

static uint32_t get(const unsigned char *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void repair(unsigned char *p, size_t bytes)
{
    uint32_t crc = 0xffffffffu;
    for (size_t i = 16; i < bytes; i++) {
        crc ^= p[i];
        for (unsigned j = 0; j < 8; j++)
            crc = (crc >> 1) ^ ((0u-(crc & 1u)) & 0xedb88320u);
    }
    put(p+12, ~crc);
}

static void digest(unsigned char *p, const char *hex)
{
    for (unsigned i = 0; i < 32; i++) {
        unsigned value = 0;
        assert(sscanf(hex+i*2, "%2x", &value) == 1);
        p[i] = (unsigned char)value;
    }
}

static void fixture(unsigned char *p, unsigned source)
{
    static const char *const hashes[] = {
        "980351c79b54ea5f4f4d368a0a4e542b44a74f30c48386c1b60858a4fe5e50e2",
        "b1329f35739503b13cff4838766f511b1f5e8fec28d37112da9efbc63cb0438a",
        "bc3c7c33d8b2620deaa5506da8c43c7cecd6fa5ea3d3f369d8baf4bbee753920"
    };
    assert(source < 3);
    memset(p, 0, FIXTURE_BYTES);
    memcpy(p, "NFR1", 4);
    put(p+4, 1);
    put(p+8, FIXTURE_BYTES);
    put(p+16, KEY);
    put(p+20, 8);
    put(p+24, 8);
    put(p+28, 1);
    put(p+32, 128);
    put(p+36, 256);
    put(p+40, 2);
    put(p+44, 7);
    digest(p+48, hashes[source]);
    for (unsigned i = 80; i < 112; i++)
        p[i] = (unsigned char)i;
    for (unsigned i = 128; i < FIXTURE_BYTES; i++)
        p[i] = (unsigned char)(i*17u+3u);
    repair(p, FIXTURE_BYTES);
}

static void rejected(const void *p, size_t bytes, uint32_t key)
{
    MwFengTexture out;
    memset(&out, 0xa5, sizeof(out));
    unsigned char before[sizeof(out)];
    memcpy(before, &out, sizeof(out));
    assert(!mw_feng_resource_open(&out, p, bytes, key));
    assert(!memcmp(before, &out, sizeof(out)));
}

static void fixture_checks(void)
{
    unsigned char data[FIXTURE_BYTES], bad[FIXTURE_BYTES], unaligned[FIXTURE_BYTES+1];
    for (unsigned source = 0; source < 3; source++) {
        fixture(data, source);
        MwFengTexture view = {0};
        assert(mw_feng_resource_open(&view, data, sizeof(data), KEY));
        assert(view.width == 8 && view.height == 8 && view.texture_key == KEY);
        assert(view.source_alpha_test == 2 && view.source_blend == 7);
        assert(view.source == source+1 && view.bytes == sizeof(data) && view.pixel_bytes == 256);
        assert(view.data == data && view.pixels == data+128);
        assert(view.source_sha256 == data+48 && view.rgba_sha256 == data+80);
        memcpy(unaligned+1, data, sizeof(data));
        assert(mw_feng_resource_open(&view, unaligned+1, sizeof(data), KEY));
        assert(view.pixels == unaligned+129);
    }
    fixture(data, 0);
    rejected(NULL, sizeof(data), KEY);
    rejected(data, sizeof(data), 0);
    rejected(data, sizeof(data), KEY^1u);
    rejected(data, (size_t)-1, KEY);
    assert(!mw_feng_resource_open(NULL, data, sizeof(data), KEY));
    for (unsigned n = 0; n < sizeof(data); n++) {
        /* Exact header-prefix allocation lets ASan detect an accidental read
         * beyond the caller's supplied size before the whole header exists. */
        unsigned char *short_data = malloc(n ? n : 1);
        assert(short_data);
        memcpy(short_data, data, n);
        rejected(short_data, n, KEY);
        free(short_data);
    }
    static const struct { unsigned offset; uint32_t value; } invalid[] = {
        {4, 0}, {4, 2}, {8, FIXTURE_BYTES+1}, {16, KEY^1u},
        {20, 0}, {20, 4}, {20, 12}, {20, 2048}, {20, 0xffffffffu},
        {24, 0}, {24, 9}, {24, 0xffffffffu}, {28, 0}, {28, 2},
        {32, 0}, {32, 127}, {32, 132}, {32, 0xffffffffu},
        {36, 0}, {36, 255}, {36, 257}, {36, 0xffffffffu},
        {40, 256}, {44, 256}
    };
    for (unsigned i = 0; i < sizeof(invalid)/sizeof(invalid[0]); i++) {
        memcpy(bad, data, sizeof(data));
        put(bad+invalid[i].offset, invalid[i].value);
        repair(bad, sizeof(bad));
        rejected(bad, sizeof(bad), KEY);
    }
    for (unsigned i = 48; i < 80; i++) {
        memcpy(bad, data, sizeof(data));
        bad[i] ^= 1;
        repair(bad, sizeof(bad));
        rejected(bad, sizeof(bad), KEY);
    }
    for (unsigned i = 112; i < 128; i++) {
        memcpy(bad, data, sizeof(data));
        bad[i] = 1;
        repair(bad, sizeof(bad));
        rejected(bad, sizeof(bad), KEY);
    }
    memcpy(bad, data, sizeof(data));
    bad[0] ^= 1;
    rejected(bad, sizeof(bad), KEY);
    memcpy(bad, data, sizeof(data));
    bad[12] ^= 1;
    rejected(bad, sizeof(bad), KEY);
    memcpy(bad, data, sizeof(data));
    bad[sizeof(bad)-1] ^= 1;
    rejected(bad, sizeof(bad), KEY);
    /* Explicitly document the trust boundary: the runtime does not compute
     * SHA256 or decode RGBA. A repaired CRC is not pixel authentication. */
    repair(bad, sizeof(bad));
    MwFengTexture view;
    assert(mw_feng_resource_open(&view, bad, sizeof(bad), KEY));
    bad[80] ^= 1;
    repair(bad, sizeof(bad));
    assert(mw_feng_resource_open(&view, bad, sizeof(bad), KEY));
}

int main(int argc, char **argv)
{
    fixture_checks();
    size_t files = 0, payloads = 0, truncations = 0;
    for (int i = 1; i < argc; i++) {
        FILE *file = fopen(argv[i], "rb");
        assert(file && !fseek(file, 0, SEEK_END));
        long length = ftell(file);
        assert(length >= 128 && length <= 128+1024*1024*4 && !fseek(file, 0, SEEK_SET));
        size_t bytes = (size_t)length;
        unsigned char *data = malloc(bytes), *bad = malloc(bytes+1);
        assert(data && bad && fread(data, 1, bytes, file) == bytes && fgetc(file) == EOF && !fclose(file));
        const char *base = strrchr(argv[i], '/');
        base = base ? base+1 : argv[i];
        char *end = NULL;
        unsigned long parsed = strtoul(base, &end, 16);
        assert(end == base+8 && !strcmp(end, ".nfr") && parsed <= 0xffffffffu);
        uint32_t key = (uint32_t)parsed;
        MwFengTexture view = {0};
        assert(mw_feng_resource_open(&view, data, bytes, key));
        assert(view.data == data && view.bytes == bytes && view.pixels == data+128);
        assert(view.pixel_bytes == bytes-128 && view.pixels[view.pixel_bytes-1] == data[bytes-1]);
        assert(view.source_sha256 == data+48 && view.rgba_sha256 == data+80);
        for (size_t n = 0; n < bytes; n++)
            rejected(data, n, key);
        truncations += bytes;
        rejected(data, bytes, key^1u);
        memcpy(bad+1, data, bytes);
        assert(mw_feng_resource_open(&view, bad+1, bytes, key));
        assert(view.pixels == bad+129);
        const size_t payload_probes[] = {128, 128+(bytes-128)/2, bytes-1};
        for (unsigned probe = 0; probe < 3; probe++) {
            memcpy(bad, data, bytes);
            bad[payload_probes[probe]] ^= 1;
            rejected(bad, bytes, key);
        }
        memcpy(bad, data, bytes);
        bad[48] ^= 1;
        repair(bad, bytes);
        rejected(bad, bytes, key);
        /* Native metadata returned to Python for comparison with the private
         * converter manifest, rather than assuming success means equal fields. */
        printf("resource %08x %u %u %u %u %u %zu %zu\n", key, view.width, view.height,
               view.source_alpha_test, view.source_blend, view.source, view.pixel_bytes, view.bytes);
        payloads += get(data+36);
        files++;
        free(bad);
        free(data);
    }
    printf("PASS %zu %zu %zu\n", files, payloads, truncations);
    return 0;
}
