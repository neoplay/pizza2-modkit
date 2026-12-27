/* Draws ground and objects into one bitmap of the size of the ground picture. All coordinates are relative to it. */
#ifndef SCENE_H
#define SCENE_H

#include "assets.h"
#include "map.h"

/* Changes are counted for each tile, so that copies know what is out of date. */
enum { SCENE_TILE = 256, SCENE_TILES_X = GROUND_WIDTH / SCENE_TILE, SCENE_TILES_Y = GROUND_HEIGHT / SCENE_TILE };

typedef struct {
    uint32_t* ground; /* pixels of the ground picture */
    HDC dc;           /* the finished picture */
    HBITMAP bitmap;
    uint32_t* pixels;
    bool show_ground, show_objects;
    const uint32_t* other_ground; /* shown instead of ground and objects, or NULL */
    bool flat;                    /* footprints instead of the objects */
    uint32_t changes[SCENE_TILES_Y][SCENE_TILES_X];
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
int scene_object_at(const Scene* scene, const Map* map, Assets* assets, int x, int y);

/* Corners of the ground that an object covers, clockwise from the back, in the ground picture. */
/* Corners of a piece of ground, given relative to a cell. */
void scene_ground(const Map* map, const Footprint* ground, int cell, POINT corners[4]);
void scene_footprint(const Map* map, Assets* assets, int object, int cell, POINT corners[4]);

/* Everything that has to be drawn again when the object changes. */
RECT scene_touched_area(const Map* map, Assets* assets, int object, int cell);

#endif
