/* The TGA variants used by the game's pictures. */
#ifndef TGA_H
#define TGA_H

#include "common.h"

/* Reads an 8-bit picture with palette, optionally run-length encoded, into rows from top to bottom. Returns width * height
   palette indices, or NULL if it is damaged or of another kind. Free with free(). */
int16_t* tga_decode(const Buffer* file, int* width, int* height);
const uint8_t* tga_palette(const Buffer* file); /* 256 colours of 3 bytes, valid after tga_decode succeeded */

/* Creates a black 24-bit picture. */
bool tga_create(int width, int height, Buffer* out);
uint8_t* tga_row(const Buffer* file, int y); /* of a picture made by tga_create, y counts from the top */

/* Creates an 8-bit picture. The loading picture and the building sites are drawn by sub_4670f0, which silently ignores
   pictures with more than 16 bits. */
bool tga_create_indexed(int width, int height, const uint8_t* palette, const int16_t* pixels, Buffer* out);

#endif
