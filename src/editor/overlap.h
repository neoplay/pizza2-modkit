/* Finds objects that stand in each other. */
#ifndef OVERLAP_H
#define OVERLAP_H

#include "assets.h"

/* Do the footprints overlap more than usual in the original cities? There no two buildings share any ground, while small
   things such as fences often touch others. `common` receives the shared ground, relative to `cell`, and may be NULL. */
bool overlap_between(const Map* map, Assets* assets, int object, int cell, int other_object, int other_cell,
                     Footprint* common);

/* Next cell after `after` (-1 for the first) whose object overlaps with `object` in `cell`, or -1. Cells marked in `ignored`
   are left out; it may be NULL. */
int overlap_next(const Map* map, Assets* assets, int object, int cell, const bool* ignored, int after);

#endif
