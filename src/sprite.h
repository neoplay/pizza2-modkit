/* The game's 8-bit sprites: 33-byte header, run-length data, palette. */
#ifndef SPRITE_H
#define SPRITE_H

#include "common.h"

#define CLEAR_PIXEL (-1)

/* Returns width * height pixels, palette indices or CLEAR_PIXEL, or NULL if the sprite is damaged. Free with free(). */
int16_t* sprite_decode(const Buffer* sprite, int* width, int* height);

/* Colour that marks transparent runs and must not be used for pixels. */
uint8_t sprite_key(const Buffer* sprite);

/* 256 colours of 3 bytes, or NULL if missing. */
const uint8_t* sprite_palette(const Buffer* sprite);

/* Builds a sprite with new pixels; everything else is taken from `original`. The height stays the same. */
bool sprite_encode(const Buffer* original, const int16_t* pixels, int width, Buffer* out);

/* Position of the picture in its canvas, and the size of the canvas. */
void sprite_placement(const Buffer* sprite, int* x, int* y, int* canvas_width, int* canvas_height);

/* Changes the horizontal offset at which the game draws the sprite. */
void sprite_move(Buffer* sprite, int columns);

#endif
