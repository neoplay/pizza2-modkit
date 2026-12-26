#include "surface.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { CELL_WIDTH = 64, CELL_HEIGHT = 32 };

POINT ground_cell_corner(const Map* map, int cell) {
    POINT corner = map_cell_position(map, cell);
    corner.x -= map->ground_x;
    corner.y += map->cell_height - map->ground_y;
    return corner;
}

void network_mark_cells(const Map* map, int kind, bool* marked) {
    const Network* network = &map->networks[kind];
    for (int i = 0; i < network->count; i++) {
        for (int k = 0; k < MAX_LINKS; k++) {
            if (network->nodes[i].links[k] < 0) continue;
            const int from = network->nodes[i].cell, to = network->nodes[network->nodes[i].links[k]].cell;
            const int columns = to % map->columns - from % map->columns, rows = to / map->columns - from / map->columns;
            const int steps = max(1, max(abs(columns), abs(rows)));
            for (int step = 0; step <= steps; step++) {
                const int column = from % map->columns + (int)lround((double)columns * step / steps);
                const int row = from / map->columns + (int)lround((double)rows * step / steps);
                marked[row * map->columns + column] = true;
            }
        }
    }
}

/* ---- what a cell looks like ---- */

/* Average red, green and blue without the darkest and brightest fifth, and the roughness. The averages matter because the
   pictures mix their 256 colours in dot patterns. */
enum { RED, GREEN, BLUE, ROUGHNESS, FEATURES };
#define ROUGHNESS_WEIGHT 1.5 /* compared to the colours */

typedef struct {
    double values[FEATURES];
    bool visible;
} Look;

static int by_brightness(const void* a, const void* b) {
    const uint32_t x = *(const uint32_t*)a, y = *(const uint32_t*)b;
    const int left = (int)((x >> 16 & 0xff) + (x >> 8 & 0xff) + (x & 0xff));
    return left - (int)((y >> 16 & 0xff) + (y >> 8 & 0xff) + (y & 0xff));
}

static Look look_at(const Map* map, const uint32_t* pixels, int cell) {
    Look look;
    uint32_t inside[CELL_WIDTH * CELL_HEIGHT];
    const POINT corner = ground_cell_corner(map, cell);
    int count = 0;
    memset(&look, 0, sizeof look);
    if (corner.x <= -CELL_WIDTH || corner.y <= -CELL_HEIGHT || corner.x >= GROUND_WIDTH || corner.y >= GROUND_HEIGHT)
        return look;
    for (int y = 0; y < CELL_HEIGHT; y++) {
        for (int x = 0; x < CELL_WIDTH; x++) {
            if (fabs(x - 31.5) / 32 + fabs(y - 15.5) / 16 > 0.72) continue; /* not the kerb */
            const int u = corner.x + x, v = corner.y + y;
            if (u >= 0 && v >= 0 && u < GROUND_WIDTH && v < GROUND_HEIGHT) inside[count++] = pixels[v * GROUND_WIDTH + u];
        }
    }
    if (count < 200) return look;
    qsort(inside, (size_t)count, sizeof *inside, by_brightness);
    double sum = 0, squares = 0;
    int used = 0;
    for (int i = 0; i < count; i++) {
        const double red = inside[i] >> 16 & 0xff, green = inside[i] >> 8 & 0xff, blue = inside[i] & 0xff;
        const double brightness = (red + green + blue) / 3;
        sum += brightness;
        squares += brightness * brightness;
        if (i < count / 5 || i >= count - count / 5) continue;
        look.values[RED] += red;
        look.values[GREEN] += green;
        look.values[BLUE] += blue;
        used++;
    }
    for (int i = RED; i <= BLUE; i++) look.values[i] /= used;
    look.values[ROUGHNESS] = sqrt(max(0.0, squares / count - sum / count * (sum / count))) * ROUGHNESS_WEIGHT;
    look.visible = true;
    return look;
}

/* ---- typical looks ---- */

typedef struct {
    double mean[FEATURES], covariance[FEATURES][FEATURES];
    int count;
} Type;

static int by_value(const void* a, const void* b) {
    const double x = *(const double*)a, y = *(const double*)b;
    return (x > y) - (x < y);
}

static double median(double* values, int count) {
    qsort(values, (size_t)count, sizeof *values, by_value);
    return count ? values[count / 2] : 0;
}

/* Mean and covariance of the samples, without those that are far from most others. */
static Type find_type(const Look* looks, const bool* sample, int cells) {
    Type type;
    double centre[FEATURES], spread[FEATURES], *values = malloc((size_t)cells * sizeof *values);
    bool* kept = malloc((size_t)cells * sizeof *kept);
    memset(&type, 0, sizeof type);
    for (int i = 0; i < cells; i++) kept[i] = sample[i] && looks[i].visible;
    for (int pass = 0; pass < 8; pass++) {
        for (int f = 0; f < FEATURES; f++) {
            int count = 0;
            for (int i = 0; i < cells; i++)
                if (kept[i]) values[count++] = looks[i].values[f];
            centre[f] = median(values, count);
            for (int i = 0; i < count; i++) values[i] = fabs(values[i] - centre[f]);
            spread[f] = median(values, count) * 1.5 + 1;
        }
        for (int i = 0; i < cells; i++) {
            kept[i] = sample[i] && looks[i].visible;
            for (int f = 0; f < FEATURES; f++) kept[i] = kept[i] && fabs(looks[i].values[f] - centre[f]) < 3 * spread[f];
        }
    }
    for (int i = 0; i < cells; i++) {
        if (!kept[i]) continue;
        type.count++;
        for (int f = 0; f < FEATURES; f++) type.mean[f] += looks[i].values[f];
    }
    for (int f = 0; f < FEATURES; f++) type.mean[f] /= max(1, type.count);
    for (int i = 0; i < cells; i++) {
        if (!kept[i]) continue;
        for (int f = 0; f < FEATURES; f++)
            for (int g = 0; g < FEATURES; g++)
                type.covariance[f][g] +=
                    (looks[i].values[f] - type.mean[f]) * (looks[i].values[g] - type.mean[g]) / type.count;
    }
    for (int f = 0; f < FEATURES; f++) type.covariance[f][f] += 1.5;
    free(values);
    free(kept);
    return type;
}

/* Solves matrix * result = vector by elimination. The matrix is positive definite. */
static void solve(double matrix[FEATURES][FEATURES], double vector[FEATURES]) {
    for (int i = 0; i < FEATURES; i++) {
        for (int k = 0; k < FEATURES; k++) {
            if (k == i) continue;
            const double factor = matrix[k][i] / matrix[i][i];
            for (int j = 0; j < FEATURES; j++) matrix[k][j] -= factor * matrix[i][j];
            vector[k] -= factor * vector[i];
        }
    }
    for (int i = 0; i < FEATURES; i++) vector[i] /= matrix[i][i];
}

static double colour_distance(const double* a, const double* b) {
    return max(fabs(a[RED] - b[RED]), max(fabs(a[GREEN] - b[GREEN]), fabs(a[BLUE] - b[BLUE])));
}

static double greenness(const double* look) { return 2 * look[GREEN] - look[RED] - look[BLUE]; }

/* ---- recognition ---- */

static const int NEIGHBOURS[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};

static int neighbour(const Map* map, int cell, int column, int row) {
    column += cell % map->columns;
    row += cell / map->columns;
    return column < 0 || row < 0 || column >= map->columns || row >= map->rows ? -1 : row * map->columns + column;
}

static int count_neighbours(const Map* map, const uint8_t* surfaces, int cell, int surface) {
    int count = 0;
    for (int i = 0; i < 4; i++) {
        const int next = neighbour(map, cell, NEIGHBOURS[i][0], NEIGHBOURS[i][1]);
        count += next >= 0 && surfaces[next] == surface;
    }
    return count;
}

/* Single cells of pavement in a road, or the other way round, are mistakes. */
static void remove_noise(const Map* map, const Look* looks, const bool* lanes, uint8_t* surfaces, int cells) {
    uint8_t* before = malloc((size_t)cells);
    for (int pass = 0; pass < 2; pass++) {
        memcpy(before, surfaces, (size_t)cells);
        for (int i = 0; i < cells; i++) {
            if ((before[i] != SURFACE_PAVEMENT && before[i] != SURFACE_ROAD) || lanes[i] || !looks[i].visible) continue;
            const int other = before[i] == SURFACE_ROAD ? SURFACE_PAVEMENT : SURFACE_ROAD;
            if (count_neighbours(map, before, i, other) >= 3 && count_neighbours(map, before, i, before[i]) == 0)
                surfaces[i] = (uint8_t)other;
        }
    }
    free(before);
}

/* What lies between lawns, is used by people and is none of the other surfaces. */
static void find_park_paths(const Map* map, const Look* looks, const bool* paths, uint8_t* surfaces, int cells) {
    bool* sample = calloc((size_t)cells, sizeof *sample);
    int count = 0;
    for (int i = 0; i < cells; i++) {
        sample[i] = looks[i].visible && surfaces[i] == SURFACE_OTHER && paths[i] &&
                    count_neighbours(map, surfaces, i, SURFACE_GRASS) > 0;
        count += sample[i];
    }
    if (count > 8) {
        const Type path = find_type(looks, sample, cells);
        for (int i = 0; i < cells; i++)
            if (looks[i].visible && surfaces[i] == SURFACE_OTHER && colour_distance(looks[i].values, path.mean) < 14 &&
                fabs(looks[i].values[ROUGHNESS] - path.mean[ROUGHNESS]) < 14 * ROUGHNESS_WEIGHT)
                surfaces[i] = SURFACE_PARK_PATH;
    }
    free(sample);
}

void surfaces_find(const Map* map, const uint32_t* pixels, uint8_t* surfaces) {
    const int cells = map->columns * map->rows;
    Look* looks = malloc((size_t)cells * sizeof *looks);
    bool *lanes = calloc((size_t)cells, sizeof *lanes), *paths = calloc((size_t)cells, sizeof *paths);
    bool *roads = calloc((size_t)cells, sizeof *roads), *pavements = calloc((size_t)cells, sizeof *pavements);
    network_mark_cells(map, CAR_LANES, lanes);
    network_mark_cells(map, FOOTPATHS, paths);
    memset(surfaces, SURFACE_OTHER, (size_t)cells);

    /* Lanes run on roads. Footpaths next to a road run on pavement. */
    for (int i = 0; i < cells; i++) {
        looks[i] = look_at(map, pixels, i);
        const bool crossing = map->tiles[i].crossing;
        roads[i] = lanes[i] && !crossing;
        if (!paths[i] || lanes[i] || crossing) continue;
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++) {
                const int next = neighbour(map, i, x, y);
                if (next >= 0 && (lanes[next] || map->tiles[next].crossing)) pavements[i] = true;
            }
    }
    const Type pavement = find_type(looks, pavements, cells), road = find_type(looks, roads, cells);
    double matrix[FEATURES][FEATURES], weights[FEATURES], scale = 0;
    for (int f = 0; f < FEATURES; f++) {
        weights[f] = pavement.mean[f] - road.mean[f];
        for (int g = 0; g < FEATURES; g++) matrix[f][g] = pavement.covariance[f][g] + road.covariance[f][g];
    }
    solve(matrix, weights);
    for (int f = 0; f < FEATURES; f++) scale += weights[f] * (pavement.mean[f] - road.mean[f]);
    const double plain_green = max(greenness(pavement.mean), greenness(road.mean));
    for (int i = 0; i < cells; i++) {
        const double* look = looks[i].values;
        if (!looks[i].visible) continue;
        double side = 0; /* 0.5 = typical pavement, -0.5 = typical road */
        for (int f = 0; f < FEATURES; f++) side += weights[f] * (look[f] - (pavement.mean[f] + road.mean[f]) / 2);
        side /= scale > 0 ? scale : 1;
        const double to_pavement = colour_distance(look, pavement.mean), to_road = colour_distance(look, road.mean);
        const double blue = look[BLUE] - look[RED] - (road.mean[BLUE] - road.mean[RED]); /* water */
        if (side > 0 && to_pavement < 28 && fabs(look[ROUGHNESS] - pavement.mean[ROUGHNESS]) < 14 * ROUGHNESS_WEIGHT)
            surfaces[i] = SURFACE_PAVEMENT;
        if (side < -0.25 && to_road < 22 && blue < 9 && fabs(look[ROUGHNESS] - road.mean[ROUGHNESS]) < 7 * ROUGHNESS_WEIGHT)
            surfaces[i] = SURFACE_ROAD;
        if (roads[i] && to_road < 30) surfaces[i] = SURFACE_ROAD;
        if (greenness(look) - plain_green > 20) surfaces[i] = SURFACE_GRASS;
    }
    remove_noise(map, looks, lanes, surfaces, cells);
    find_park_paths(map, looks, paths, surfaces, cells);
    for (int i = 0; i < cells; i++)
        if (map->tiles[i].crossing) surfaces[i] = SURFACE_CROSSING;
    free(looks);
    free(lanes);
    free(paths);
    free(roads);
    free(pavements);
}
