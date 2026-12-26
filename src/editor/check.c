#include "check.h"

#include "composites.h"
#include "network.h"
#include "overlap.h"
#include "surface.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---- list of problems ---- */

typedef struct {
    Problem* items;
    int count;
} List;

static void report(List* list, ProblemKind kind, int network, int cell, int value) {
    if (list->count < MAX_PROBLEMS) list->items[list->count++] = (Problem){kind, network, cell, value, 0};
}

bool problem_is_severe(const Problem* problem) { return problem->kind <= PROBLEM_NO_FOOTPATH; }

static int sign(int value) { return (value > 0) - (value < 0); }

/* ---- places for cars ---- */

/* When a level starts, the game puts up to 100 cars on random nodes with exactly one successor, if their cell and the next
   one are free. It tries forever, so there have to be enough even if the cars are spread badly. */
enum { ATTEMPTS = 20, CARS_REQUIRED = 130 };

static int count_car_places(const Map* map, const Network* lanes) {
    typedef struct {
        int cell, next;
    } Place;
    Place* places = malloc(((size_t)lanes->count + 1) * sizeof *places);
    bool* taken = malloc((size_t)map->columns * map->rows);
    int count = 0, worst = INT_MAX;
    for (int i = 0; i < lanes->count; i++) {
        const Node* node = &lanes->nodes[i];
        int successors = 0, cell = 0;
        for (int k = 0; k < MAX_LINKS; k++)
            if (node->links[k] >= 0) successors++, cell = lanes->nodes[node->links[k]].cell;
        if (successors != 1) continue;
        const int column = sign(cell % map->columns - node->cell % map->columns);
        const int row = sign(cell / map->columns - node->cell / map->columns);
        places[count++] = (Place){node->cell, node->cell + column + row * map->columns};
    }
    uint32_t random = 1;
    for (int attempt = 0; attempt < ATTEMPTS; attempt++) {
        int cars = 0;
        memset(taken, 0, (size_t)map->columns * map->rows);
        for (int i = count - 1; i >= 0; i--) {
            random = random * 1664525u + 1013904223u;
            const int k = (int)((random >> 8) % (uint32_t)(i + 1));
            const Place place = places[k];
            places[k] = places[i];
            places[i] = place;
            if (taken[place.cell] || taken[place.next]) continue;
            taken[place.cell] = taken[place.next] = true;
            cars++;
        }
        worst = min(worst, cars);
    }
    free(places);
    free(taken);
    return worst;
}

bool check_enough_lanes(const Map* map, const Network* lanes) { return count_car_places(map, lanes) >= CARS_REQUIRED; }

/* The editor adds nodes to long links when it saves, so only the length of the lanes matters. */
static void check_car_places(const Map* map, List* list) {
    if (check_enough_lanes(map, &map->networks[CAR_LANES])) return;
    const Network dense = network_with_all_nodes(map, &map->networks[CAR_LANES]);
    const int places = count_car_places(map, &dense);
    if (places < CARS_REQUIRED) report(list, PROBLEM_FEW_LANES, CAR_LANES, -1, places * CARS_WANTED / CARS_REQUIRED);
    free(dense.nodes);
}

/* ---- buildings ---- */

/* Objects the game treats as buildings, from its table at 0x566698. */
static const struct {
    int first, last;
} BUILDINGS[] = {{1712, 1715}, {1758, 1759}, {1789, 1792}, {2076, 2147}, {2152, 2466}};

static bool is_building(int object) {
    for (size_t i = 0; i < sizeof BUILDINGS / sizeof *BUILDINGS; i++)
        if (object >= BUILDINGS[i].first && object <= BUILDINGS[i].last) return true;
    return false;
}

/* Objects of each kind. Large buildings consist of several objects, only the one listed in the game's table at 0x564fb4
   counts, for example H_STADTVERA. */
enum { MAX_RANGES = 8 };
static const struct {
    int wanted;
    struct {
        int first, last;
    } ranges[MAX_RANGES];
} KINDS[KIND_COUNT] = {
    [KIND_HOME] = {20, {{2174, 2297}, {2302, 2317}}},
    [KIND_HOTEL] = {1, {{2373, 2376}}},
    [KIND_CITY_HALL] = {1, {{2445, 2445}, {2448, 2448}, {2451, 2451}, {2454, 2454}}},
    [KIND_PRISON] = {1, {{2360, 2360}, {2363, 2363}, {2366, 2366}, {2370, 2370}}},
    [KIND_STATION] = {1, {{2318, 2318}, {2322, 2322}, {2327, 2327}, {2332, 2332}}},
    [KIND_STADIUM] = {1, {{2433, 2433}, {2436, 2436}, {2439, 2439}, {2442, 2442}}},
    [KIND_SHOP] = {1, {{2377, 2380}}},
    [KIND_SCHOOL] = {1, {{2429, 2432}}},
    [KIND_UNIVERSITY] = {1, {{2463, 2466}}},
    [KIND_OFFICE] = {1, {{2340, 2343}}},
    [KIND_FACTORY] = {1, {{2356, 2359}}},
    [KIND_BANK] = {1, {{2336, 2339}}},
    [KIND_CINEMA] = {1, {{2381, 2384}}},
    [KIND_PUB] = {1, {{2389, 2392}}},
    [KIND_OPERA] = {1, {{2413, 2416}}},
    [KIND_RESTAURANT] = {1, {{2124, 2135}}},
    [KIND_SUPPLIER] = {5, {{2393, 2412}}},
    [KIND_STOREHOUSE] = {1, {{2112, 2123}}},
    [KIND_SIGHT] = {1, {{2152, 2152}, {2156, 2157}, {2159, 2159}, {2161, 2162}, {2165, 2166}, {2168, 2168}, {2171, 2171}}},
    [KIND_CHURCH] = {1, {{2385, 2388}}},
    [KIND_PARK] = {1, {{2417, 2420}}},
    [KIND_PLAYGROUND] = {1, {{1789, 1792}}},
    [KIND_SUBWAY] = {2, {{2457, 2460}}},
};

int building_wanted(BuildingKind kind) { return KINDS[kind].wanted; }

int building_count(const Map* map, BuildingKind kind) {
    int count = 0;
    for (int cell = 0; cell < map->columns * map->rows; cell++) {
        const int object = map->tiles[cell].object;
        for (int i = 0; object > 0 && i < MAX_RANGES; i++)
            count += object >= KINDS[kind].ranges[i].first && object <= KINDS[kind].ranges[i].last;
    }
    return count;
}

/* People start in homes, hotels, the city hall and the prison, and leave the city at the station; events take place in the
   stadium. Every few days the game rebuilds something and copies an existing building of the kind that it wants. It never
   checks whether there is one. */
static void check_kinds(const Map* map, List* list) {
    for (int kind = 0; kind < KIND_COUNT; kind++) {
        const int count = building_count(map, kind);
        if (kind < REQUIRED_KINDS && count == 0)
            report(list, PROBLEM_MISSING, NETWORK_COUNT, -1, kind);
        else if (count < KINDS[kind].wanted && (kind == KIND_HOME || kind >= REQUIRED_KINDS)) {
            report(list, PROBLEM_TOO_FEW, NETWORK_COUNT, -1, kind);
            if (list->count > 0) list->items[list->count - 1].amount = count;
        }
    }
}

/* People ignore the traffic where a footpath meets a lane without a zebra crossing. One of the cities has such a cell. */
enum { CROSSINGS_TOLERATED = 2 };

static void check_crossings(const Map* map, List* list) {
    const size_t cells = (size_t)map->columns * map->rows;
    bool *paths = calloc(cells, sizeof *paths), *lanes = calloc(cells, sizeof *lanes);
    int count = 0, first = -1;
    network_mark_cells(map, FOOTPATHS, paths);
    network_mark_cells(map, CAR_LANES, lanes);
    for (int cell = 0; cell < (int)cells; cell++) {
        if (!paths[cell] || !lanes[cell] || map->tiles[cell].crossing) continue;
        if (count++ == 0) first = cell;
    }
    if (count > CROSSINGS_TOLERATED) report(list, PROBLEM_NO_CROSSING, FOOTPATHS, first, count);
    free(paths);
    free(lanes);
}

/* The game looks up to 800 pixels far, but not from exactly the same point. The cities need 320 at most. */
enum { REACH = 600 };

/* Does a line from the building along the grid, in any of the four directions, meet a footpath? */
static bool reaches_footpath(const Map* map, int cell) {
    const Network* paths = &map->networks[FOOTPATHS];
    const POINT corner = map_cell_position(map, cell);
    const double x = corner.x + map->cell_width / 2, y = corner.y + map->cell_height * 1.5;
    for (int i = 0; i < paths->count; i++) {
        const Node* from = &paths->nodes[i];
        for (int k = 0; k < MAX_LINKS; k++) {
            if (from->links[k] <= i) continue; /* every link exists twice */
            const Node* to = &paths->nodes[from->links[k]];
            const double width = to->x - from->x, height = to->y - from->y;
            for (int slope = -1; slope <= 1; slope += 2) {
                /* point (x + 2t, y + slope * t) = from + u * (width, height) */
                const double divisor = 2 * height - slope * width;
                if (fabs(divisor) < 0.5) continue;
                const double t = ((from->x - x) * height - (from->y - y) * width) / divisor;
                const double u = ((from->x - x) * slope - (from->y - y) * 2) / divisor;
                if (fabs(2 * t) <= REACH && u > -0.01 && u < 1.01) return true;
            }
        }
    }
    return false;
}

static void check_buildings(const Map* map, List* list) {
    for (int cell = 0; cell < map->columns * map->rows; cell++)
        if (is_building(map->tiles[cell].object) && !reaches_footpath(map, cell))
            report(list, PROBLEM_NO_FOOTPATH, NETWORK_COUNT, cell, map->tiles[cell].object);
}

/* ---- ways ---- */

/* Returns how many nodes can be reached from one, including itself. */
static int count_reachable(const Network* network, int start, int* queue, bool* seen) {
    int count = 1;
    memset(seen, 0, (size_t)network->count);
    queue[0] = start;
    seen[start] = true;
    for (int i = 0; i < count; i++) {
        for (int k = 0; k < MAX_LINKS; k++) {
            const int to = network->nodes[queue[i]].links[k];
            if (to < 0 || seen[to]) continue;
            seen[to] = true;
            queue[count++] = to;
        }
    }
    return count;
}

static int find_root(int* parents, int node) {
    while (parents[node] != node) node = parents[node] = parents[parents[node]];
    return node;
}

/* Everything but the largest connected part is reported. */
static void check_parts(const Network* network, int kind, List* list) {
    int* parents = malloc(((size_t)network->count + 1) * sizeof *parents);
    int* sizes = calloc((size_t)network->count + 1, sizeof *sizes);
    int largest = 0;
    for (int i = 0; i < network->count; i++) parents[i] = i;
    for (int i = 0; i < network->count; i++)
        for (int k = 0; k < MAX_LINKS; k++)
            if (network->nodes[i].links[k] >= 0)
                parents[find_root(parents, i)] = find_root(parents, network->nodes[i].links[k]);
    for (int i = 0; i < network->count; i++) sizes[find_root(parents, i)]++;
    for (int i = 0; i < network->count; i++)
        if (sizes[i] > sizes[largest]) largest = i;
    for (int i = 0; i < network->count; i++)
        if (i != largest && sizes[i] > 1) report(list, PROBLEM_SEPARATE_PART, kind, network->nodes[i].cell, sizes[i]);
    free(parents);
    free(sizes);
}

static void check_ways(const Network* network, int kind, List* list) {
    const size_t size = ((size_t)network->count + 1) * sizeof(int);
    int *queue = malloc(size), *reached = malloc(size);
    bool* seen = malloc((size_t)network->count + 1);
    int most = 0, dead_ends = 0;
    for (int i = 0; i < network->count; i++) {
        reached[i] = count_reachable(network, i, queue, seen);
        most = max(most, reached[i]);
    }
    for (int i = 0; i < network->count; i++) {
        if (reached[i] != 1) continue; /* only itself */
        report(list, PROBLEM_DEAD_END, kind, network->nodes[i].cell, 0);
        dead_ends++;
    }
    /* Lanes that lead into a part without a way back. Behind dead ends this is no news. */
    for (int i = 0; kind == CAR_LANES && dead_ends == 0 && i < network->count; i++)
        for (int k = 0; k < MAX_LINKS; k++) {
            const int to = network->nodes[i].links[k];
            if (to >= 0 && reached[i] > most / 2 && reached[to] <= most / 2)
                report(list, PROBLEM_TRAP, kind, network->nodes[to].cell, reached[to]);
        }
    check_parts(network, kind, list);
    free(queue);
    free(reached);
    free(seen);
}

static int by_severity(const void* a, const void* b) {
    const Problem *x = a, *y = b;
    if (x->kind != y->kind) return (int)x->kind - (int)y->kind;
    return x->value != y->value && x->network == NETWORK_COUNT && x->cell < 0 ? x->value - y->value : x->cell - y->cell;
}

/* Each pair of buildings is reported once, however many parts they have. */
static void check_overlaps(const Map* map, Assets* assets, List* list) {
    enum { MAX_OTHERS = 16 };
    for (int cell = 0; cell < map->columns * map->rows; cell++) {
        int cells[MAX_PARTS], others[MAX_OTHERS], other_count = 0;
        const int count = map->tiles[cell].object == NO_OBJECT ? 0 : composite_cells(map, cell, cells);
        if (count == 0 || cells[0] != cell || assets_class(assets, map->tiles[cell].object) != CLASS_BUILDING) continue;
        for (int i = 0; i < count; i++) {
            const int object = map->tiles[cells[i]].object;
            int other = -1;
            while ((other = overlap_next(map, assets, object, cells[i], NULL, other)) >= 0) {
                int other_cells[MAX_PARTS], k = 0;
                if (assets_class(assets, map->tiles[other].object) != CLASS_BUILDING) continue;
                composite_cells(map, other, other_cells);
                while (k < other_count && others[k] != other_cells[0]) k++;
                if (other_cells[0] <= cell || k < other_count || other_count == MAX_OTHERS) continue;
                others[other_count++] = other_cells[0];
                report(list, PROBLEM_OVERLAP, NETWORK_COUNT, cell, map->tiles[other_cells[0]].object);
            }
        }
    }
}

int check_map(const Map* map, Assets* assets, Problem problems[MAX_PROBLEMS]) {
    List list = {problems, 0};
    check_car_places(map, &list);
    check_kinds(map, &list);
    check_crossings(map, &list);
    check_buildings(map, &list);
    check_ways(&map->networks[CAR_LANES], CAR_LANES, &list);
    check_ways(&map->networks[FOOTPATHS], FOOTPATHS, &list);
    check_overlaps(map, assets, &list);
    qsort(problems, (size_t)list.count, sizeof *problems, by_severity);
    return list.count;
}
