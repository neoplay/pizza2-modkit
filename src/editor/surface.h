/* What the ground of each cell is made of. The game only has a painted picture; the surfaces are recognised in it with the
   help of the car lanes, footpaths and zebra crossings. */
#ifndef SURFACE_H
#define SURFACE_H

#include "assets.h"
#include "map.h"

typedef enum {
    SURFACE_OTHER, /* water, bridges, shadows, markings, outside the picture */
    SURFACE_PAVEMENT,
    SURFACE_ROAD,
    SURFACE_GRASS,
    SURFACE_CROSSING,
    SURFACE_PARK_PATH,
    SURFACE_COUNT
} Surface;

/* `pixels` is a ground picture of GROUND_WIDTH * GROUND_HEIGHT, `surfaces` gets one Surface per cell. */
void surfaces_find(const Map* map, const uint32_t* pixels, uint8_t* surfaces);

/* Marks the cells that the links of a network run through. */
void network_mark_cells(const Map* map, int kind, bool* marked);

/* Top left corner of the box around a cell's diamond in the ground picture. */
POINT ground_cell_corner(const Map* map, int cell);

#endif
