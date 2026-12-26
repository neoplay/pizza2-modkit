/* Buildings made of several objects. The game knows only the objects; how they belong together was measured in the original
   cities, which all put them together in the same way. */
#ifndef COMPOSITES_H
#define COMPOSITES_H

#include "map.h"

enum { MAX_PARTS = 5 }; /* including the main one */

typedef struct {
    int object, columns, rows; /* offset from the main object */
} Part;

/* All parts of a building with this main object, the main one first. Any other object is a building of one part. */
int composite_parts(int object, Part parts[MAX_PARTS]);

/* Is it a part that belongs to a main object? */
bool composite_is_part(int object);

/* Cell at an offset, or -1 outside the map. */
int composite_cell(const Map* map, int cell, const Part* part);

/* Cells of the building that the object in this cell belongs to, the main one first. Parts that are not in their place are
   left out, and a part without its main object is on its own. Returns 0 for an empty cell. */
int composite_cells(const Map* map, int cell, int cells[MAX_PARTS]);

#endif
