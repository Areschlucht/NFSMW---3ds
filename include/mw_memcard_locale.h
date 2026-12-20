#ifndef MW_MEMCARD_LOCALE_H
#define MW_MEMCARD_LOCALE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Borrowed immutable original USA GameCube LOCALE_ENGLISH.loc. No allocation,
 * mutation, formatting, replacement text or I/O. Open pins the original bytes
 * and validates the LOCH/LOCI/LOCL table/string extents. */
typedef struct { const unsigned char *data;size_t bytes; } MwMemcardLocale;
bool mw_memcard_locale_open(MwMemcardLocale *,const void *,size_t);
/* Original integer-ID lookup, not a language hash. Capacity includes the NUL;
 * successful length excludes it. Native UTF16 preserves all source characters,
 * including NBSP and percent placeholders. Failure preserves output/length.
 * The caller must not overlap destination/length with source or each other. */
bool mw_memcard_locale_copy(const MwMemcardLocale *,uint32_t id,
    uint16_t *output,size_t capacity,size_t *length);
#endif
