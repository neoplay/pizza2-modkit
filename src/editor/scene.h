/* Draws ground and objects into one bitmap of the size of the ground picture. All coordinates are relative to it. */
#ifndef SCENE_H
#define SCENE_H

#include "assets.h"
#include "map.h"

typedef struct {
    uint32_t* ground; /* pixels of the ground picture */
    HDC dc;           /* the finished picture */
    HBITMAP bitmap;
    uint32_t* pixels;
    bool show_ground, show_objects;
} Scene;

bool scene_create(Scene* scene);
void scene_destroy(Scene* scene);

/* Draws the part inside `area` again, or everything if it is NULL. */
void scene_draw(Scene* scene, const Map* map, Assets* assets, const RECT* area);

/* Where the picture of an object appears when it stands in a cell. Empty if it has no picture. */
RECT scene_object_area(const Map* map, Assets* assets, int object, int cell);

/* The cell's diamond on the ground: top, right, bottom, left. */
void scene_cell_outline(const Map* map, int cell, POINT corners[4]);

/* Cell of the topmost object with a visible pixel at this point, or -1. */
int scene_object_at(const Map* map, Assets* assets, int x, int y);

#endif
