#ifndef RECIPE_H
#define RECIPE_H

#include <stddef.h>
#include <stdint.h>

/* The points of a recipe for a group, 0 to 100, as the dials of the pizza designer show them. */
int recipe_points(const uint8_t* recipe, int group);

/* Writes what would bring the recipe the most points with a group. */
void recipe_advice(const uint8_t* game, const uint8_t* city, const uint8_t* recipe, int group, char* text, size_t size);

#endif
