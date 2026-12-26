/* Counts what matters for playing on a map, and what is usual in the original cities. */
#ifndef MEASURES_H
#define MEASURES_H

#include "assets.h"
#include "check.h"

/* The kinds of buildings come first. */
typedef enum {
    MEASURE_ADVERTS = KIND_COUNT, /* places for posters */
    MEASURE_DOCKS,
    MEASURE_LANES, /* cells */
    MEASURE_FOOTPATHS,
    MEASURE_CROSSINGS,
    MEASURE_COUNT
} Measure;

typedef struct {
    int least[MEASURE_COUNT], most[MEASURE_COUNT];     /* of all original cities */
    int lowest[MEASURE_COUNT], highest[MEASURE_COUNT]; /* without the two cities that are furthest out */
} UsualRange;

void measure_map(const Map* map, int values[MEASURE_COUNT]);

bool measure_cities(const Assets* assets, const wchar_t* game_dir, UsualRange* range);

#endif
