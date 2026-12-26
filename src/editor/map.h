/* A city map: what stands on the ground picture and where people and cars move. The file format is described in
   docs/reverse-engineering.md. */
#ifndef MAP_H
#define MAP_H

#include "../common.h"

#define NO_OBJECT (-1)
#define NAME_SIZE 50 /* of an object, including the terminating zero */

typedef struct {
    char (*names)[NAME_SIZE]; /* an object's number is its position */
    int count;
} ObjectNames;

typedef struct {
    int16_t object;
    bool crossing; /* zebra crossing, where cars and people wait for each other */
} Tile;

enum { MAX_LINKS = 8 };
typedef struct {
    int32_t cell, x, y;       /* x and y are the middle of the cell on the ground */
    int16_t links[MAX_LINKS]; /* indices in the same network, -1 = unused */
    int16_t number;           /* unique in both networks */
    uint8_t unknown[4];
} Node;

typedef struct {
    Node* nodes;
    int count;
} Network;

enum { FOOTPATHS, CAR_LANES, NETWORK_COUNT }; /* car lanes are linked in driving direction only */

typedef struct {
    int columns, rows, cell_width, cell_height;
    int ground_x, ground_y; /* position of the ground picture */
    Tile* tiles;            /* columns * rows, row by row */
    Network networks[NETWORK_COUNT];
    uint8_t header[116]; /* everything before the networks, kept as it is */
} Map;

/* Fails for restaurants, damaged files, and files whose object numbers do not match `names`. */
bool map_load(Map* map, const Buffer* file, const ObjectNames* names);
bool map_save(const Map* map, const ObjectNames* names, Buffer* out);
void map_free(Map* map);

/* Top left corner of the cell's diamond. Objects stand on the ground one cell height below. */
POINT map_cell_position(const Map* map, int cell);

/* Cell whose ground contains the point, or -1. */
int map_cell_at(const Map* map, int x, int y);

#endif
