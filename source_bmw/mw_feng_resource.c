#include "mw_feng_resource.h"
#include <string.h>

enum { HEADER_BYTES = 128, MAX_SIDE = 1024,
       MAX_BYTES = HEADER_BYTES + MAX_SIDE * MAX_SIDE * 4 };

static uint32_t word(const unsigned char *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint32_t crc32_bytes(const unsigned char *p, size_t bytes)
{
    uint32_t crc = ~0u;
    while (bytes--) {
        crc ^= *p++;
        for (unsigned bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

static bool source_matches(const unsigned char *source, const char *hex)
{
    for (unsigned i = 0; i < 32; i++) {
        unsigned hi = (unsigned char)hex[i*2], lo = (unsigned char)hex[i*2+1];
        hi = hi >= 'a' ? hi-'a'+10 : hi-'0';
        lo = lo >= 'a' ? lo-'a'+10 : lo-'0';
        if (source[i] != hi*16+lo)
            return false;
    }
    return true;
}

static bool dimension(uint32_t side)
{
    return side >= 8 && side <= MAX_SIDE && !(side & (side-1));
}

bool mw_feng_resource_open(MwFengTexture *out, const void *data, size_t bytes,
                           uint32_t expected_texture_key)
{
    if (!out || !data || !expected_texture_key || bytes < HEADER_BYTES || bytes > MAX_BYTES)
        return false;
    const unsigned char *p = data;
    if (memcmp(p, "NFR1", 4) || word(p+4) != 1 || word(p+8) != bytes ||
        word(p+16) != expected_texture_key || word(p+28) != 1 ||
        word(p+32) != HEADER_BYTES || word(p+40) > 255 || word(p+44) > 255)
        return false;
    uint32_t width = word(p+20), height = word(p+24);
    if (!dimension(width) || !dimension(height))
        return false;
    size_t pixel_bytes = (size_t)width*height*4;
    if (word(p+36) != pixel_bytes || bytes != HEADER_BYTES+pixel_bytes)
        return false;
    for (unsigned i = 112; i < HEADER_BYTES; i++)
        if (p[i])
            return false;
    static const char *const source_hashes[] = {
        "980351c79b54ea5f4f4d368a0a4e542b44a74f30c48386c1b60858a4fe5e50e2",
        "b1329f35739503b13cff4838766f511b1f5e8fec28d37112da9efbc63cb0438a",
        "bc3c7c33d8b2620deaa5506da8c43c7cecd6fa5ea3d3f369d8baf4bbee753920"
    };
    uint32_t source = 0;
    for (unsigned i = 0; i < 3; i++)
        if (source_matches(p+48, source_hashes[i])) {
            source = i+1;
            break;
        }
    if (!source || word(p+12) != crc32_bytes(p+16, bytes-16))
        return false;
    MwFengTexture value = {0};
    value.data = p;
    value.pixels = p+HEADER_BYTES;
    value.source_sha256 = p+48;
    value.rgba_sha256 = p+80;
    value.bytes = bytes;
    value.pixel_bytes = pixel_bytes;
    value.texture_key = expected_texture_key;
    value.width = width;
    value.height = height;
    value.source_alpha_test = word(p+40);
    value.source_blend = word(p+44);
    value.source = source;
    *out = value;
    return true;
}
