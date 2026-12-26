#include "overlap.h"

#include <stdlib.h>

static double area(const Footprint* ground) {
    return (ground->column_max - ground->column_min) * (ground->row_max - ground->row_min);
}

bool overlap_between(const Map* map, Assets* assets, int object, int cell, int other_object, int other_cell,
                     Footprint* common) {
    const double touching = 0.05, usual_share = 0.5;
    const Sprite *sprite = assets_sprite(assets, object), *other_sprite = assets_sprite(assets, other_object);
    if (!sprite || !other_sprite) return false;
    const Footprint *a = &sprite->footprint, *b = &other_sprite->footprint;
    const int columns = other_cell % map->columns - cell % map->columns,
              rows = other_cell / map->columns - cell / map->columns;
    const Footprint shared = {max(a->column_min, b->column_min + columns), max(a->row_min, b->row_min + rows),
                              min(a->column_max, b->column_max + columns), min(a->row_max, b->row_max + rows)};
    if (shared.column_max <= shared.column_min || shared.row_max <= shared.row_min) return false;
    if (common) *common = shared;
    if (assets_class(assets, object) == CLASS_BUILDING && assets_class(assets, other_object) == CLASS_BUILDING)
        return shared.column_max - shared.column_min > touching && shared.row_max - shared.row_min > touching;
    return area(&shared) > usual_share * min(area(a), area(b));
}

int overlap_next(const Map* map, Assets* assets, int object, int cell, const bool* ignored, int after) {
    enum { REACH = 3 }; /* no footprint reaches further than 1.5 cells */
    const int column = cell % map->columns, row = cell / map->columns;
    for (int y = max(0, row - REACH); y <= min(map->rows - 1, row + REACH); y++) {
        for (int x = max(0, column - REACH); x <= min(map->columns - 1, column + REACH); x++) {
            const int other = y * map->columns + x;
            if (other <= after || other == cell || map->tiles[other].object == NO_OBJECT || (ignored && ignored[other]))
                continue;
            if (overlap_between(map, assets, object, cell, map->tiles[other].object, other, NULL)) return other;
        }
    }
    return -1;
}
