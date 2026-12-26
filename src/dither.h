/* Reduces true-colour images to the palette of a sprite. */
#ifndef DITHER_H
#define DITHER_H

#include "common.h"

/* Floyd-Steinberg dithering. `image` holds width * height * 3 values in the channel order of the palette. The indices go
   to `out`, whose rows are `out_width` apart. `key` is an
   index that must not be used, or NO_KEY. */
#define NO_KEY (-1)
bool dither(const float* image, int width, int height, const uint8_t* palette, int key, int16_t* out, int out_width);

#endif
