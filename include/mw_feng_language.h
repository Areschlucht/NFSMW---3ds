#ifndef MW_FENG_LANGUAGE_H
#define MW_FENG_LANGUAGE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Converted original English hash/string bank, borrowed immutable storage. */
typedef struct {const unsigned char *data;size_t bytes;} MwFengLanguage;
bool mw_feng_language_open(MwFengLanguage *,const void *,size_t);
/* Missing labels and short buffers preserve output and length. Capacity counts
 * native UTF16 code units, including the terminating zero. No guessed label. */
bool mw_feng_language_copy(const MwFengLanguage *,uint32_t key,uint16_t *,size_t capacity,size_t *length);
#endif
