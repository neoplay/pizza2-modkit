#include "measures.h"

#include <stdlib.h>
#include <string.h>

#include "../level.h"
#include "surface.h"

static int count_objects(const Map* map, int first, int last) {
    int count = 0;
    for (int cell = 0; cell < map->columns * map->rows; cell++)
        count += map->tiles[cell].object >= first && map->tiles[cell].object <= last;
    return count;
}

static int count_cells(const Map* map, int kind) {
    const int cells = map->columns * map->rows;
    bool* marked = calloc((size_t)cells, sizeof *marked);
    int count = 0;
    network_mark_cells(map, kind, marked);
    for (int cell = 0; cell < cells; cell++) count += marked[cell];
    free(marked);
    return count;
}

void measure_map(const Map* map, int values[MEASURE_COUNT]) {
    for (int kind = 0; kind < KIND_COUNT; kind++) values[kind] = building_count(map, kind);
    values[MEASURE_ADVERTS] = count_objects(map, 1712, 1715) + count_objects(map, 1758, 1759); /* LITFASS, WERBETAFEL */
    values[MEASURE_DOCKS] = count_objects(map, 2344, 2351);                                    /* H_DOCK */
    values[MEASURE_LANES] = count_cells(map, CAR_LANES);
    values[MEASURE_FOOTPATHS] = count_cells(map, FOOTPATHS);
    values[MEASURE_CROSSINGS] = 0;
    for (int cell = 0; cell < map->columns * map->rows; cell++) values[MEASURE_CROSSINGS] += map->tiles[cell].crossing;
}

static int by_size(const void* a, const void* b) { return *(const int*)a - *(const int*)b; }

bool measure_cities(const Assets* assets, const wchar_t* game_dir, UsualRange* range) {
    int values[CITY_COUNT][MEASURE_COUNT];
    for (int i = 0; i < CITY_COUNT; i++) {
        wchar_t path[PATH_CAP];
        Buffer file;
        Map map;
        format_path(path, PATH_CAP, L"%ls\\Isokarten\\%hs.iso", game_dir, CITIES[i]);
        if (!read_file(path, &file)) return false;
        const bool ok = map_load(&map, &file, &assets->objects);
        buffer_free(&file);
        if (!ok) return false;
        measure_map(&map, values[i]);
        map_free(&map);
    }
    for (int m = 0; m < MEASURE_COUNT; m++) {
        int sorted[CITY_COUNT];
        for (int i = 0; i < CITY_COUNT; i++) sorted[i] = values[i][m];
        qsort(sorted, CITY_COUNT, sizeof *sorted, by_size);
        range->least[m] = sorted[0];
        range->most[m] = sorted[CITY_COUNT - 1];
        range->lowest[m] = sorted[1];
        range->highest[m] = sorted[CITY_COUNT - 2];
    }
    return true;
}
