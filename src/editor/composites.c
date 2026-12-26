#include "composites.h"

#include <stddef.h>

static const struct {
    int object, count;
    Part parts[MAX_PARTS - 1];
} COMPOSITES[] = {
    {2318, 3, {{2319, 0, -3}, {2320, 0, 3}, {2321, -3, 3}}},              /* H_BAHNHOFA0 */
    {2322, 4, {{2323, 3, 3}, {2324, 0, 3}, {2325, 3, 0}, {2326, -3, 3}}}, /* H_BAHNHOFA1 */
    {2327, 4, {{2328, 3, 3}, {2329, 3, 0}, {2330, 0, 3}, {2331, 3, -3}}}, /* H_BAHNHOFA2 */
    {2332, 3, {{2333, -3, 0}, {2334, 3, 0}, {2335, 3, -3}}},              /* H_BAHNHOFA3 */
    {2360, 2, {{2361, -3, 0}, {2362, 0, -3}}},                            /* H_KNASTA0 */
    {2363, 2, {{2364, 0, 3}, {2365, -3, 3}}},                             /* H_KNASTA1 */
    {2366, 3, {{2367, 3, 3}, {2368, 0, 3}, {2369, 3, 0}}},                /* H_KNASTA2 */
    {2370, 2, {{2371, 3, 0}, {2372, 3, -3}}},                             /* H_KNASTA3 */
    {2433, 2, {{2434, 0, -3}, {2435, -4, 0}}},                            /* H_STADION0 */
    {2436, 2, {{2437, 0, 4}, {2438, -3, 4}}},                             /* H_STADION1 */
    {2439, 2, {{2440, 4, 0}, {2441, 4, -3}}},                             /* H_STADION2 */
    {2442, 2, {{2443, -3, 0}, {2444, 0, -4}}},                            /* H_STADION3 */
    {2445, 2, {{2446, 0, 2}, {2447, 0, -2}}},                             /* H_STADTVERA0 */
    {2448, 2, {{2449, -2, 0}, {2450, 2, 0}}},                             /* H_STADTVERA1 */
    {2451, 2, {{2452, 0, 2}, {2453, 0, -2}}},                             /* H_STADTVERA2 */
    {2454, 2, {{2455, 2, 0}, {2456, -2, 0}}},                             /* H_STADTVERA3 */
    {2152, 3, {{2153, -2, 0}, {2154, 3, 0}, {2155, 6, 0}}},               /* S_BERLIN */
    {2157, 1, {{2158, -4, 0}}},                                           /* S_MADRID */
    {2159, 1, {{2160, -2, 3}}},                                           /* S_MOSKAU */
    {2162, 2, {{2163, -3, 0}, {2164, 0, -3}}},                            /* S_PARISA */
    {2166, 1, {{2167, 1, -1}}},                                           /* S_ROM */
    {2168, 2, {{2169, 3, 0}, {2170, 3, -3}}},                             /* S_SYDNEY */
    {2171, 2, {{2172, -3, 1}, {2173, 1, -3}}},                            /* S_TOKIO */
};
enum { COMPOSITE_COUNT = sizeof COMPOSITES / sizeof *COMPOSITES };

int composite_parts(int object, Part parts[MAX_PARTS]) {
    int count = 1;
    parts[0] = (Part){object, 0, 0};
    for (int i = 0; i < COMPOSITE_COUNT; i++)
        for (int k = 0; COMPOSITES[i].object == object && k < COMPOSITES[i].count; k++)
            parts[count++] = COMPOSITES[i].parts[k];
    return count;
}

/* Finds the building that the object is a part of. */
static bool find_part(int object, int* composite, int* part) {
    for (int i = 0; i < COMPOSITE_COUNT; i++) {
        for (int k = 0; k < COMPOSITES[i].count; k++) {
            if (COMPOSITES[i].parts[k].object != object) continue;
            *composite = i;
            *part = k;
            return true;
        }
    }
    return false;
}

bool composite_is_part(int object) {
    int composite, part;
    return find_part(object, &composite, &part);
}

int composite_cell(const Map* map, int cell, const Part* part) {
    const int column = cell % map->columns + part->columns, row = cell / map->columns + part->rows;
    return column < 0 || row < 0 || column >= map->columns || row >= map->rows ? -1 : row * map->columns + column;
}

int composite_cells(const Map* map, int cell, int cells[MAX_PARTS]) {
    const int object = map->tiles[cell].object;
    int composite, k, main = cell, count = 0;
    if (object == NO_OBJECT) return 0;
    if (find_part(object, &composite, &k)) {
        const Part* part = &COMPOSITES[composite].parts[k];
        const Part back = {0, -part->columns, -part->rows};
        main = composite_cell(map, cell, &back);
        if (main < 0 || map->tiles[main].object != COMPOSITES[composite].object) main = cell;
    }
    Part parts[MAX_PARTS];
    const int part_count = composite_parts(map->tiles[main].object, parts);
    for (int i = 0; i < part_count; i++) {
        const int place = composite_cell(map, main, &parts[i]);
        if (place >= 0 && map->tiles[place].object == parts[i].object) cells[count++] = place;
    }
    return count;
}
