/* Finds what the game cannot cope with. The rules are explained in docs/reverse-engineering.md. */
#ifndef CHECK_H
#define CHECK_H

#include "assets.h"
#include "map.h"

typedef enum {
    PROBLEM_FEW_LANES,     /* value: number of cars that find a place; the game hangs */
    PROBLEM_MISSING,       /* value: BuildingKind; the game crashes or hangs, for some kinds only after days */
    PROBLEM_NO_FOOTPATH,   /* building that cannot be reached; the game hangs */
    PROBLEM_TOO_FEW,       /* value: BuildingKind, amount: how many there are; something of the game is lacking */
    PROBLEM_NO_CROSSING,   /* value: number of cells where people cross a lane without a zebra crossing */
    PROBLEM_DEAD_END,      /* cars get stuck, or a point of a footpath without any link */
    PROBLEM_TRAP,          /* cars find in, but not out */
    PROBLEM_SEPARATE_PART, /* value: number of nodes */
    PROBLEM_OVERLAP        /* value: main object of the other building; only looks wrong */
} ProblemKind;

/* Kinds of buildings with a meaning in the game. The game cannot do without the first ones. */
typedef enum {
    KIND_HOME,
    KIND_HOTEL,
    KIND_CITY_HALL,
    KIND_PRISON,
    KIND_STATION,
    KIND_STADIUM,
    KIND_SHOP,
    KIND_SCHOOL,
    KIND_UNIVERSITY,
    KIND_OFFICE,
    KIND_FACTORY,
    KIND_BANK,
    KIND_CINEMA,
    KIND_PUB,
    KIND_OPERA,
    REQUIRED_KINDS,
    KIND_RESTAURANT = REQUIRED_KINDS,
    KIND_SUPPLIER,
    KIND_STOREHOUSE,
    KIND_SIGHT,
    KIND_CHURCH,
    KIND_PARK,
    KIND_PLAYGROUND,
    KIND_SUBWAY,
    KIND_COUNT
} BuildingKind;

int building_wanted(BuildingKind kind); /* how many a city should have at least */
int building_count(const Map* map, BuildingKind kind);

typedef struct {
    ProblemKind kind;
    int network; /* NETWORK_COUNT for buildings */
    int cell;    /* where to look, or -1 */
    int value, amount;
} Problem;

enum { MAX_PROBLEMS = 200, CARS_WANTED = 100 };

/* Can all cars start on these lanes? */
bool check_enough_lanes(const Map* map, const Network* lanes);

/* Returns the number of problems, the most serious ones first. */
int check_map(const Map* map, Assets* assets, Problem problems[MAX_PROBLEMS]);

bool problem_is_severe(const Problem* problem); /* the game crashes or hangs */

#endif
