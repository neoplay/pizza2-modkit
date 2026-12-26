/* The small map that the game shows when choosing a city and in the corner of the screen. */
#ifndef PREVIEW_H
#define PREVIEW_H

#include "scene.h"

/* Draws the map with all objects into a sprite for the game. The scene shows what it did before afterwards. */
bool preview_encode(Scene* scene, const Map* map, Assets* assets, Buffer* out);

/* Pixels of the small map, 0x00RRGGBB. False if the file is something else. */
enum { PREVIEW_SIDE = 128 };
bool preview_decode(const Buffer* file, uint32_t pixels[PREVIEW_SIDE * PREVIEW_SIDE]);

/* Average difference of two previews in brightness steps, for the tests. -1 if one is no preview. */
double preview_difference(const Buffer* a, const Buffer* b);

#endif
