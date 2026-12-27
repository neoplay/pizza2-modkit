/* What a group of citizens would like better about a recipe. The game stores the values it rates a recipe by. Here the
   points are worked out again from them, with one thing improved at a time, to find the improvement that brings the most.
   How the game rates is explained in docs/reverse-engineering.md, "Recipes". */
#include "recipe.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../messages.h"

enum { KINDS = 6, INGREDIENTS = 86, SIZES = 4, GROUPS = 8 };
enum { CITY_LIKES_KINDS = 0x280, GAME_INGREDIENTS = 0xa8 };
enum { INGREDIENT_NAME = 0x88, INGREDIENT_KIND = 0xa8, INGREDIENT_GRAMS = 0xac, INGREDIENT_FIT = 0xc8 };
enum {
    PIECES = 0x4c,
    PIECE_COUNT = 0x5c,
    PIECE_INGREDIENT = 4,
    PIECE_SIZE = 6,
    PIECE_TAKEN_BACK = 0x11,
    AMOUNTS = 0x64,
    SHARES = 0x1c0,
    GRAMS = 0x1d8
};
enum { UNLIKE_OTHERS = 0x240, SPREAD = 0x244, SYMMETRY = 0x248, FIT = 0x24c, UNUSUAL = 0x250, FINE = 0x254, TURN = 0x258 };
enum { TURNED_PAIRS = 0x260, POINTS = 0x2c4, FEW_PIECES = 20, BEST_PAIRS = 20 };

/* The game's table of ingredients that go together or do not, ends with -1. */
typedef struct {
    int first, second, points;
} Pair;
static const Pair* const PAIRS = (const Pair*)0x56ca50;

/* Everything the points of a group depend on. */
typedef struct {
    int spread, symmetry, fit, turn; /* the look */
    int unusual, fine, grams, count;
    bool unlike_others;
    int shares[KINDS];
    bool used[INGREDIENTS];
} Values;

static const double LOOK_SPREAD[GROUPS] = {.33, .7, 0, .6, 0, 0, 0, .33},
                    LOOK_SYMMETRY[GROUPS] = {.7, .33, .5, .2, .4, .4, .33, .4},
                    LOOK_TURN[GROUPS] = {0, 0, 0, .2, 0, .3, .4, .33}, LOOK_FIT[GROUPS] = {0, 0, 50, 0, 60, 30, 30, 0};
static const int TASTE_UNUSUAL[GROUPS] = {0, 0, 5, -10, 5, 10, -10, 10}, TASTE_FINE[GROUPS] = {0, 0, 5, 0, 10, 10, 5, 0},
                 TASTE_UNLIKE_OTHERS[GROUPS] = {0, 0, 0, 0, 30, 5, 30, 30},
                 TASTE_OVER_200[GROUPS] = {10, 40, 0, 0, 0, -20, 0, 0},
                 TASTE_OVER_300[GROUPS] = {0, 0, 0, 40, -20, 0, -20, 40};
/* How much pairs count, by the kind of their ingredients: vegetables, cheese, meat, fish, fruit, spices. */
static const int PAIRS_COUNT[GROUPS][KINDS] = {{0, 3, 1, 1, 0, 3}, {0, 2, 1, 1, 0, 2}, {2, 1, 0, 0, 1, 1},
                                               {0, 0, 4, 4, 0, 0}, {4, 0, 0, 0, 2, 0}, {2, 0, 0, 0, 4, 0},
                                               {0, 0, 3, 3, 0, 0}, {1, 1, 1, 1, 1, 1}};
static const char* const KIND_NAMES[KINDS] = {RECIPE_VEGETABLES, RECIPE_CHEESE, RECIPE_MEAT,
                                              RECIPE_FISH,       RECIPE_FRUIT,  RECIPE_SPICES};

static int32_t read_int(const uint8_t* object, int offset) { return *(const int32_t*)(object + offset); }
static const uint8_t* read_pointer(const uint8_t* object, int offset) { return *(const uint8_t* const*)(object + offset); }

static const uint8_t* ingredient(const uint8_t* game, int number) {
    return read_pointer(game, GAME_INGREDIENTS + 4 * number);
}
static int kind_of(const uint8_t* game, int number) { return ingredient(game, number)[INGREDIENT_KIND] - 1; }
static int taste_for(const uint8_t* city, int kind, int group) {
    return read_int(city, CITY_LIKES_KINDS + 4 * (GROUPS * kind + group));
}

/* Ingredients taken back stay at the end of the list, so that the player can put them on again. */
static int count_pieces(const uint8_t* recipe) {
    const uint8_t* pieces = read_pointer(recipe, PIECES);
    int count = read_int(recipe, PIECE_COUNT);
    while (count > 0 && read_pointer(pieces, 4 * (count - 1))[PIECE_TAKEN_BACK]) count--;
    return count;
}

static Values read_values(const uint8_t* recipe) {
    Values v = {.spread = read_int(recipe, SPREAD),
                .symmetry = read_int(recipe, SYMMETRY),
                .fit = read_int(recipe, FIT),
                .turn = read_int(recipe, TURN),
                .unusual = read_int(recipe, UNUSUAL),
                .fine = read_int(recipe, FINE),
                .grams = read_int(recipe, GRAMS),
                .count = count_pieces(recipe),
                .unlike_others = read_int(recipe, UNLIKE_OTHERS) != 0};
    for (int i = 0; i < KINDS; i++) v.shares[i] = read_int(recipe, SHARES + 4 * i);
    for (int i = 0; i < INGREDIENTS; i++) v.used[i] = read_int(recipe, AMOUNTS + 4 * i) > 0;
    return v;
}

/* As the game, but without rounding, and below 0 as well, so that an improvement shows even for a hopeless recipe. */
static double points_of(const Values* v, const uint8_t* game, const uint8_t* city, int g) {
    double look =
        LOOK_SPREAD[g] * v->spread + LOOK_SYMMETRY[g] * v->symmetry + LOOK_TURN[g] * v->turn + LOOK_FIT[g] * v->fit;
    look = look < 0 ? 0 : look > 100 ? 100 : look;
    int taste = TASTE_UNUSUAL[g] * v->unusual + TASTE_FINE[g] * v->fine;
    if (v->unlike_others) taste += TASTE_UNLIKE_OTHERS[g];
    if (v->grams > 200) taste += TASTE_OVER_200[g];
    if (v->grams > 300) taste += TASTE_OVER_300[g];
    if (v->count < FEW_PIECES) taste -= 5 * (FEW_PIECES - v->count);
    for (int kind = 0; kind < KINDS; kind++) taste += v->shares[kind] * taste_for(city, kind, g);
    int pairs = 0;
    for (const Pair* pair = PAIRS; pair->first != -1; pair++)
        if (v->used[pair->first] && v->used[pair->second])
            pairs +=
                pair->points * (PAIRS_COUNT[g][kind_of(game, pair->first)] + PAIRS_COUNT[g][kind_of(game, pair->second)]);
    if (pairs > BEST_PAIRS) pairs = 2 * BEST_PAIRS - pairs; /* too much of a good thing */
    const double points = (look + taste) / 2 + pairs;
    return points > 100 ? 100 : points;
}

typedef struct {
    const uint8_t *game, *city;
    int group;
    double points; /* as the recipe is */
    double gain;   /* of the best improvement so far */
    char* text;
    size_t size;
} Search;

static void __attribute__((format(printf, 3, 4))) consider(Search* search, const Values* improved, const char* format, ...) {
    const double gain = points_of(improved, search->game, search->city, search->group) - search->points;
    if (gain <= search->gain) return;
    search->gain = gain;
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(search->text, search->size, format, arguments);
    va_end(arguments);
}

static void consider_size(Search* search, const Values* now, const uint8_t* recipe) {
    int best_fit = 0, direction = 0;
    const uint8_t* pieces = read_pointer(recipe, PIECES);
    for (int i = 0; i < now->count; i++) {
        const uint8_t* piece = read_pointer(pieces, 4 * i);
        const uint8_t* of = ingredient(search->game, piece[PIECE_INGREDIENT]);
        const int8_t* fit = (const int8_t*)(of + INGREDIENT_FIT);
        const int size = piece[PIECE_SIZE], grams = read_int(of, INGREDIENT_GRAMS + 4 * size);
        int best = size;
        for (int other = 0; other < SIZES; other++)
            if (fit[other] > fit[best]) best = other;
        best_fit += grams * fit[best];
        direction += grams * (best - size); /* the sizes go from large to small */
    }
    if (now->grams <= 0 || direction == 0) return;
    Values improved = *now;
    const double average = (double)best_fit / now->grams;
    improved.fit = (int)(average < 0 ? average - .5 : average + .5);
    consider(search, &improved, "%s", direction > 0 ? RECIPE_SMALLER : RECIPE_LARGER);
}

static void consider_kinds(Search* search, const Values* now) {
    enum { STEP = 20 }; /* percent of the weight, more would be another pizza */
    int liked = -1;
    for (int kind = 0; kind < KINDS; kind++)
        if (taste_for(search->city, kind, search->group) > 0 && (liked < 0 || now->shares[kind] > now->shares[liked]))
            liked = kind;
    for (int kind = 0; kind < KINDS; kind++) {
        const int taste = taste_for(search->city, kind, search->group);
        if (taste > 0 || now->shares[kind] == 0) continue;
        const int moved = now->shares[kind] < STEP ? now->shares[kind] : STEP;
        Values improved = *now;
        improved.shares[kind] -= moved;
        if (liked >= 0) improved.shares[liked] += moved;
        if (taste < 0)
            consider(search, &improved, RECIPE_LESS, KIND_NAMES[kind]);
        else if (liked >= 0)
            consider(search, &improved, RECIPE_MORE, KIND_NAMES[liked]);
    }
}

static void consider_pairs(Search* search, const Values* now) {
    for (int i = 0; i < INGREDIENTS; i++) {
        if (!now->used[i] && taste_for(search->city, kind_of(search->game, i), search->group) < 0) continue;
        Values improved = *now;
        improved.used[i] = !now->used[i];
        consider(search, &improved, now->used[i] ? RECIPE_WITHOUT : RECIPE_WITH,
                 (const char*)ingredient(search->game, i) + INGREDIENT_NAME);
    }
}

int recipe_points(const uint8_t* recipe, int group) { return read_int(recipe, POINTS + 4 * group); }

void recipe_advice(const uint8_t* game, const uint8_t* city, const uint8_t* recipe, int group, char* text, size_t size) {
    enum { CONTENT_FROM = 3 }; /* points that are not worth a word */
    const Values now = read_values(recipe);
    Search search = {game, city, group, points_of(&now, game, city, group), CONTENT_FROM, text, size};
    snprintf(text, size, "%s", RECIPE_CONTENT);

    Values improved = now;
    improved.count = FEW_PIECES;
    if (now.count < FEW_PIECES) consider(&search, &improved, RECIPE_FEW_PIECES, FEW_PIECES);
    improved = now, improved.spread = 100;
    consider(&search, &improved, RECIPE_SPREAD);
    improved = now, improved.symmetry = 100;
    consider(&search, &improved, RECIPE_SYMMETRY);
    improved = now, improved.turn = 100;
    if (read_int(recipe, TURNED_PAIRS) > 0) consider(&search, &improved, RECIPE_TURN);
    for (int limit = 200; limit <= 300; limit += 100) {
        improved = now, improved.grams = now.grams > limit ? limit : limit + 1;
        consider(&search, &improved, now.grams > limit ? RECIPE_AT_MOST : RECIPE_MORE_THAN, limit);
    }
    improved = now, improved.unlike_others = true;
    consider(&search, &improved, RECIPE_KNOWN);
    improved = now, improved.fine++;
    consider(&search, &improved, RECIPE_FINER);
    improved = now, improved.unusual++;
    consider(&search, &improved, RECIPE_UNUSUAL);
    improved = now, improved.unusual--;
    consider(&search, &improved, RECIPE_USUAL);
    consider_size(&search, &now, recipe);
    consider_kinds(&search, &now);
    consider_pairs(&search, &now);
}
