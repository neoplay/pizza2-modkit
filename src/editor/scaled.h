/* A smaller copy of the scene. It is kept, so that moving the view only has to copy it to the window. */
#ifndef SCALED_H
#define SCALED_H

#include "scene.h"

typedef struct {
    int width, height; /* 0 before the first use */
    HDC dc;            /* the picture */
    HBITMAP bitmap;
    uint32_t* pixels;
    struct Weights* columns; /* which pixels of the scene make up one of the copy */
    struct Weights* rows;
    uint32_t seen[SCENE_TILES_Y][SCENE_TILES_X]; /* changes of the scene that the copy contains */
} Scaled;

/* Brings the copy up to date where it shows `part` of the scene, or everywhere if it is NULL. False without memory. */
bool scaled_update(Scaled* scaled, const Scene* scene, int width, int height, const RECT* part);
void scaled_destroy(Scaled* scaled);

#endif
