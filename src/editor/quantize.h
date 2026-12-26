/* Reduces true-colour pictures to 256 colours. */
#ifndef QUANTIZE_H
#define QUANTIZE_H

#include "../common.h"

enum { PALETTE_COLOURS = 256 };

/* Pixels are 0xRRGGBB. The palette has blue, green, red for each colour. Pictures with few colours keep them exactly. */
void quantize(const uint32_t* pixels, int width, int height, uint8_t palette[PALETTE_COLOURS * 3], int16_t* indices);

#endif
