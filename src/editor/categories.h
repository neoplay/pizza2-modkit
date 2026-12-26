/* Sorts the objects by the beginning of their names, for the list of the editor. */
#ifndef CATEGORIES_H
#define CATEGORIES_H

#include "assets.h"

typedef enum {
    GROUP_FUNCTION,
    GROUP_HOMES,
    GROUP_PLANTS,
    GROUP_LIGHTS,
    GROUP_SIGHTS,
    GROUP_SIGNS,
    GROUP_OTHER,
    GROUP_ALL,
    GROUP_COUNT
} Group;

extern const wchar_t* const GROUPS[GROUP_COUNT];

typedef struct {
    Group group;
    const wchar_t* name;
    const char* prefixes; /* separated by blanks */
} Subgroup;

/* Those of one group are next to each other, in the order of the list. Not every group has some. */
extern const Subgroup SUBGROUPS[];
extern const int SUBGROUP_COUNT;

Group group_of(const Assets* assets, int object);
int subgroup_of(const Assets* assets, int object); /* index in SUBGROUPS, or -1 */

#endif
