/* Painting the ground. New ground is put together from cells of the original city: for each cell the one is taken whose
   surroundings are made of the same surfaces and whose edges fit best. Kerbs, corners, road markings and flower borders
   come along by themselves. */
#ifndef GROUND_H
#define GROUND_H

#include "surface.h"

/* An original city to take cells from. */
typedef struct {
    char id[4];
    Map map;
    uint32_t* pixels;
    uint8_t* surfaces;
    int* cells; /* those that can be copied */
    int cell_count;
} GroundSource;

bool source_open(GroundSource* source, Assets* assets, const wchar_t* game_dir, const char* id);
void source_close(GroundSource* source);

/* Changes to a ground picture, with what is needed to take them back. */
enum { PATCH_WIDTH = 64, PATCH_HEIGHT = 32 };
typedef struct {
    int x, y;
    uint32_t pixels[PATCH_WIDTH * PATCH_HEIGHT];
} GroundPatch;

typedef struct {
    GroundPatch** patches; /* other state of the parts that changed */
    int count;
    uint8_t* surfaces; /* other state of all surfaces */
    int cells;
} GroundChange;

/* The picture and its surfaces are changed directly, `change` collects the previous state. */
typedef struct {
    const Map* map;
    uint32_t* pixels;
    uint8_t* surfaces;
    GroundChange change;
    bool* touched; /* one per patch */
} GroundEdit;

void ground_edit_begin(GroundEdit* edit, const Map* map, uint32_t* pixels, uint8_t* surfaces);
GroundChange ground_edit_end(GroundEdit* edit);

void ground_change_swap(GroundChange* change, uint32_t* pixels, uint8_t* surfaces);
void ground_change_free(GroundChange* change);
RECT ground_change_area(const GroundChange* change);

/* Paints the marked cells and adapts those around them. */
void ground_paint(GroundEdit* edit, const GroundSource* source, const bool* marked, Surface surface);

/* A piece of ground, columns * rows cells. */
typedef struct {
    int columns, rows;
    int left, top; /* of the picture, relative to the box of the first cell */
    int width, height;
    uint32_t* pixels; /* 0 = outside of the picture it was taken from */
    uint8_t* surfaces;
} Stamp;

void stamp_take(Stamp* stamp, const Map* map, const uint32_t* pixels, const uint8_t* surfaces, int cell, int columns,
                int rows);
void stamp_free(Stamp* stamp);
/* `cell` gets the stamp's first cell. */
void ground_paste(GroundEdit* edit, const Stamp* stamp, int cell);
/* How much a pixel of the stamp's picture belongs to its cells: 1 inside, falling to 0 a few pixels outside. */
double stamp_coverage(const Stamp* stamp, int x, int y);

/* 8-bit picture for the game. Without colours of other cities this loses nothing. */
bool ground_encode(const uint32_t* pixels, Buffer* out);

#endif
