#ifndef MW_FENG_RESOURCE_H
#define MW_FENG_RESOURCE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    MW_FENG_RESOURCE_GLOBALA = 1,
    MW_FENG_RESOURCE_GLOBALB = 2,
    MW_FENG_RESOURCE_FRONTB = 3
};

/* NFR1 original-size PICA RGBA8: ABGR bytes, Morton 8x8, row-major tiles,
 * original row order, no vertical flip or transparent-RGB replacement.
 * Borrowed immutable bytes and digest pointers must outlive the view. */
typedef struct {
    const unsigned char *data;
    const unsigned char *pixels;
    const unsigned char *source_sha256;
    const unsigned char *rgba_sha256;
    size_t bytes;
    size_t pixel_bytes;
    uint32_t texture_key;
    uint32_t width;
    uint32_t height;
    uint32_t source_alpha_test;
    uint32_t source_blend;
    uint32_t source;
} MwFengTexture;

/* No allocation, I/O, GPU access, image decoding or render-state changes.
 * expected_texture_key is mandatory/nonzero; a package request ID is not a
 * texture key. Checks format, bounds, original archive identity and CRC.
 * Does not authenticate pixels or recompute the decoded RGBA SHA256: conversion
 * tools verify those offline. CRC is not authentication. Failure preserves out.
 * Validate once at load time; this scans the entire pixel payload for CRC. */
bool mw_feng_resource_open(MwFengTexture *out, const void *data, size_t bytes,
                           uint32_t expected_texture_key);
#endif
