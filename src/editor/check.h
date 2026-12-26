/* Finds what the game cannot cope with. The rules are explained in docs/reverse-engineering.md. */
#ifndef CHECK_H
#define CHECK_H

#include "map.h"

typedef enum {
    PROBLEM_FEW_LANES,    /* value: number of cars that find a place; the game hangs */
    PROBLEM_MISSING,      /* value: a Needed building; the game crashes */
    PROBLEM_NO_FOOTPATH,  /* building that cannot be reached; the game hangs */
    PROBLEM_DEAD_END,     /* cars get stuck, or a point of a footpath without any link */
    PROBLEM_TRAP,         /* cars find in, but not out */
    PROBLEM_SEPARATE_PART /* value: number of nodes */
} ProblemKind;

/* Some people have their place in these buildings from the start. */
typedef enum { NEEDED_HOME, NEEDED_HOTEL, NEEDED_CITY_HALL, NEEDED_PRISON, NEEDED_COUNT } Needed;

typedef struct {
    ProblemKind kind;
    int network; /* NETWORK_COUNT for buildings */
    int cell;    /* where to look, or -1 */
    int value;
} Problem;

enum { MAX_PROBLEMS = 200, CARS_WANTED = 100 };

/* Can all cars start on these lanes? */
bool check_enough_lanes(const Map* map, const Network* lanes);

/* Returns the number of problems, the most serious ones first. */
int check_map(const Map* map, Problem problems[MAX_PROBLEMS]);

bool problem_is_severe(const Problem* problem); /* the game does not start */

#endif
