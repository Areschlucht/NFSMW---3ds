#ifndef MW_ORIGINAL_STRIP_COLOUR_H
#define MW_ORIGINAL_STRIP_COLOUR_H
#include <stdint.h>
/* Input is the original word passed to eAddColour/exAddColour. Output words
 * use explicit RRGGBBAA ordering, independent of host integer byte order. */
uint32_t mw_original_strip_fifo_rgba(uint32_t source_word);
/* The actual psModulate first TEV stage doubles and clamps the FIFO raster
 * RGBA before the second stage multiplies it by the sampled texture. This is
 * the primary RGBA for a native single-stage texture*primary specialization.
 * It does not evaluate texture filtering or final framebuffer blending. */
uint32_t mw_original_strip_modulate_rgba(uint32_t source_word);
#endif
