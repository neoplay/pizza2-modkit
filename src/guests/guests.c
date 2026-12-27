/* modkit_guests.dll: loaded by the patched game. In an own restaurant, G shows for each group of citizens what it thinks of
   the restaurant, from 0 to 100, and what costs the most points. In the pizza designer it shows the same for the recipe, see
   recipe.c.

   The points are those of the game. What costs them is worked out here from the values the game has stored for the
   restaurant. How it rates is explained in docs/reverse-engineering.md, "What guests think of a restaurant".

   The dials of the designer follow each ingredient, not only when the player saves the recipe. */
#include <windows.h>

#include <stdbool.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../messages.h"
#include "recipe.h"

#define THISCALL __attribute__((thiscall))

/* Addresses in pizza2.exe, see docs/reverse-engineering.md. */
#define GAME (*(uint8_t**)0x580f08)
#define DESIGNED_RECIPE 0x587b3cu
#define DIAL_TEXT 0x5827d0u
#define HANDLER_ARGUMENT 0x43f0c0u /* push 43e150h, the handler of the main window */

enum {
    GAME_CITIES = 4,
    GAME_RECIPE = 0x98,
    GAME_BRANCH = 0x9c,
    GAME_PAGE = 0x264,
    GAME_QUESTION = 0x268,
    GAME_VIEW = 0x290,
    GAME_CITY = 0x2f4,
    VIEW_BRANCH = 4,
    VIEW_RECIPE = 5
};
enum { BRANCH_OWNER = 0x30, BRANCH_CITY = 0x34, BRANCH_STAFF = 0x1500, BRANCH_STAFF_COUNT = 0x1514, BRANCH_PLACE = 0x16f0 };
enum { BRANCH_MUSIC = 0x14d8, BRANCH_OWN_RECIPE = 0x14dc, BRANCH_HOURS = 0x1a08, BRANCH_ATTACKS = 0x187c };
enum { PRICE_POINTS = 0x179c, STYLE_POINTS = 0x17dc, ARRANGEMENT_POINTS = 0x17fc, MUSIC_POINTS = 0x181c };
enum { MATCHING = 0x1850, ONE_STYLE = 0x1854, FULL = 0x1858, EVEN = 0x185c, SPACE = 0x1860, CHAIRS = 0x1864 };
enum { DECORATION = 0x1868, EXTRAS = 0x186c };
enum { CITY_STYLES = 0x200, NO_MUSIC = -1, STYLES = 4 };
enum { PERSON_SKILL = 4, PERSON_MOTIVATION = 0xc, PERSON_AGE = 0x38, COMPANY_GUARD_LEVEL = 0x64 };
enum { PUNK = 0x16, GUARD = 0x17, VERMIN = 0x1a, VERMIN_KINDS = 3, SHIFTS = 8 };
/* Of a recipe: all that rating it writes, and in there how much lies on each of the 24 fields of the pizza. */
enum { RATING = 0x64, RATING_SIZE = 0x2e4 - RATING, RECIPE_FIELDS = 0x1e0, RECIPE_FIELDS_SIZE = 24 * 4, DIALS = 0x4df };
enum { EVENT_KEY = 0xe, GROUPS = 8, MESSAGE_IGNORED = -99921 };

typedef void(__cdecl* Handler)(uint8_t* window, int id, int event, int value);
typedef void* THISCALL (*Lookup)(const void* map, int key, int* found);
typedef int THISCALL (*Rate)(uint8_t* branch, int group);
typedef int THISCALL (*RateAll)(uint8_t* branch, int group, int with_advertising);
typedef int THISCALL (*OfPerson)(const uint8_t* person);
typedef int THISCALL (*Works)(uint8_t* branch, const uint8_t* person, int shift);
typedef int THISCALL (*Count)(const void* object);
typedef int THISCALL (*Condition)(const uint8_t* branch);
typedef int THISCALL (*CountPersons)(const uint8_t* place, int kind);
typedef int THISCALL (*OwnNumber)(const uint8_t* game);
typedef int THISCALL (*Enable)(uint8_t* page, int gadget);
typedef void(__cdecl* TurnDial)(uint8_t* page, int first_gadget, int number, int points, const char* text);
typedef void THISCALL (*Weigh)(uint8_t* recipe);
typedef void THISCALL (*RateRecipe)(uint8_t* recipe, int company);
typedef uint8_t* THISCALL (*CompanyOf)(const uint8_t* game, int number);
typedef void THISCALL (*Notify)(uint8_t* game, int id, const char* title, const char* text, int);

static const Handler main_handler = (Handler)0x43e150;
static const Lookup lookup = (Lookup)0x401570;
static const RateAll rate_all = (RateAll)0x407f30;
static const Rate rate_staff = (Rate)0x406370, rate_furniture = (Rate)0x406760, rate_menu = (Rate)0x405ea0;
static const OfPerson speed_of = (OfPerson)0x411030, health_of = (OfPerson)0x411050;
static const Works works = (Works)0x404ca0;
static const Count count_guards = (Count)0x40dbf0, count_recipes = (Count)0x41ae50;
static const Condition condition_of = (Condition)0x407930, quality_of = (Condition)0x40a420;
static const CountPersons count_persons = (CountPersons)0x40fb50;
static const OwnNumber own_number = (OwnNumber)0x4229e0;
static const Enable enable = (Enable)0x4812f0;
static const TurnDial turn_dial = (TurnDial)0x4ce8a0;
static const Weigh weigh = (Weigh)0x4541c0;
static const RateRecipe rate_recipe = (RateRecipe)0x456920;
static const CompanyOf company_of = (CompanyOf)0x428db0;
static const Notify notify = (Notify)0x422d30;

/* What the groups want, as in the tables of the game from 0x564820 on. */
static const int WANTED_SKILL[GROUPS] = {65, 75, 85, 70, 95, 100, 90, 80},
                 WANTED_SPEED[GROUPS] = {80, 85, 95, 90, 100, 70, 65, 75},
                 WANTED_MOTIVATION[GROUPS] = {85, 75, 80, 65, 95, 100, 90, 70},
                 WANTED_HEALTH[GROUPS] = {70, 75, 65, 85, 90, 95, 80, 100},
                 BEST_AGE[GROUPS] = {20, 23, 26, 32, 29, 38, 41, 35}, GUARDS_ACCEPTED[GROUPS] = {3, 1, 0, 2, 8, 10, 6, 4},
                 WANTED_PEOPLE[GROUPS] = {6, 7, 8, 5, 11, 12, 9, 10};
static const int WANTED_MATCHING[GROUPS] = {0, 10, 20, 30, 90, 80, 40, 50},
                 WANTED_ONE_STYLE[GROUPS] = {0, 40, 30, 20, 80, 90, 50, 60},
                 WANTED_EVEN[GROUPS] = {30, 50, 70, 40, 90, 100, 80, 60},
                 WANTED_DECORATION[GROUPS] = {25, 20, 35, 15, 45, 50, 40, 30},
                 BEST_FULL[GROUPS] = {15, 30, 50, 35, 20, 25, 40, 45}, WANTED_SPACE[GROUPS] = {7, 5, 5, 6, 8, 8, 7, 6},
                 MOST_CHAIRS[GROUPS] = {6, 8, 7, 5, 3, 1, 2, 4};
static const int WANTED_QUALITY[GROUPS] = {0, 60, 0, 40, 90, 100, 80, 20},
                 WANTED_CONDITION[GROUPS] = {30, 60, 70, 40, 90, 100, 80, 50};
static const int WANTED_RECIPES[GROUPS] = {4, 7, 9, 5, 10, 3, 6, 8};
static const int PUNK_COST[GROUPS] = {7, 0, 5, 3, 17, 20, 15, 11};
static const int VERMIN_COST[VERMIN_KINDS][GROUPS] = {
    {1, 2, 2, 3, 6, 7, 5, 4}, {1, 3, 2, 4, 7, 8, 6, 5}, {1, 1, 1, 1, 2, 3, 2, 2}};

static const char* const GROUP_NAMES[GROUPS] = {GUESTS_KIDS,    GUESTS_TEENS, GUESTS_STUDENTS, GUESTS_WORKERS,
                                                GUESTS_YUPPIES, GUESTS_RICH,  GUESTS_SENIORS,  GUESTS_TOURISTS};
/* In the order of the city's table. */
static const char* const STYLE_NAMES[STYLES] = {GUESTS_PLAIN, GUESTS_MODERN, GUESTS_RUSTIC, GUESTS_NOBLE};

static int32_t read_int(const uint8_t* object, int offset) { return *(const int32_t*)(object + offset); }
static int limited(int value) { return value < 0 ? 0 : value > 100 ? 100 : value; }

/* The reason that costs the most points so far. */
typedef struct {
    double cost;
    char text[60];
} Reason;

static void __attribute__((format(printf, 3, 4))) consider(Reason* worst, double cost, const char* format, ...) {
    if (cost <= worst->cost) return;
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(worst->text, sizeof worst->text, format, arguments);
    va_end(arguments);
    worst->cost = cost;
}

typedef struct {
    int count, skill, speed, motivation, health, age; /* averages */
    int on_duty;                                      /* while the restaurant is open */
    int guards;                                       /* times their level */
} Staff;

static Staff look_at_staff(uint8_t* branch) {
    Staff staff = {0};
    int open = 0, present = 0;
    staff.count = read_int(branch, BRANCH_STAFF_COUNT);
    for (int i = 0; i < staff.count; i++) {
        uint8_t** entry = lookup(branch + BRANCH_STAFF, i, NULL);
        if (!entry || !*entry) return (Staff){0};
        staff.skill += read_int(*entry, PERSON_SKILL);
        staff.speed += speed_of(*entry);
        staff.motivation += read_int(*entry, PERSON_MOTIVATION);
        staff.health += health_of(*entry);
        staff.age += read_int(*entry, PERSON_AGE);
        for (int shift = 0; shift < SHIFTS; shift++)
            if (branch[BRANCH_HOURS + 3 * shift] && works(branch, *entry, shift)) present++;
    }
    for (int shift = 0; shift < SHIFTS; shift++) open += branch[BRANCH_HOURS + 3 * shift] != 0;
    if (!staff.count) return staff;
    staff.skill /= staff.count, staff.speed /= staff.count, staff.motivation /= staff.count;
    staff.health /= staff.count, staff.age /= staff.count;
    staff.on_duty = open ? present / open : 0;
    const uint8_t* company = company_of(GAME, read_int(branch, BRANCH_OWNER));
    staff.guards = company ? count_guards(branch) * read_int(company, COMPANY_GUARD_LEVEL) : 0;
    return staff;
}

/* Staff, furniture and menu are a third of the rating each, so what they lose counts as much. */
static void judge_staff(Reason* worst, const Staff* staff, int g) {
    if (!staff->count) {
        consider(worst, 100, GUESTS_NO_STAFF);
        return;
    }
    consider(worst, (WANTED_SKILL[g] - staff->skill) / 4.0 / 3, GUESTS_SKILL, staff->skill, WANTED_SKILL[g]);
    consider(worst, (WANTED_SPEED[g] - staff->speed) / 4.0 / 3, GUESTS_SPEED, staff->speed, WANTED_SPEED[g]);
    consider(worst, (WANTED_MOTIVATION[g] - staff->motivation) / 4.0 / 3, GUESTS_MOTIVATION, staff->motivation);
    consider(worst, (WANTED_HEALTH[g] - staff->health) / 4.0 / 3, GUESTS_HEALTH, staff->health);
    consider(worst, abs(staff->age - BEST_AGE[g]) / 3.0, GUESTS_AGE, staff->age, BEST_AGE[g]);
    consider(worst, WANTED_PEOPLE[g] - staff->on_duty, GUESTS_PEOPLE, staff->on_duty, WANTED_PEOPLE[g]);
    consider(worst, staff->guards - GUARDS_ACCEPTED[g], GUESTS_GUARDS);
}

static int best_style(const uint8_t* city, int g) {
    int best = 0;
    for (int i = 1; i < STYLES; i++)
        if (read_int(city, CITY_STYLES + 4 * (GROUPS * i + g)) > read_int(city, CITY_STYLES + 4 * (GROUPS * best + g)))
            best = i;
    return best;
}

static bool likes_calm(int g) { return g >= 4 && g <= 6; } /* yuppies, rich and seniors */

static void judge_furniture(Reason* worst, const uint8_t* branch, const uint8_t* city, int g) {
    const int worn = max(0, WANTED_CONDITION[g] - condition_of(branch)) / 2;
    const int care = ((quality_of(branch) & 0xff) - WANTED_QUALITY[g]) / 8 - worn;
    const int style = limited(read_int(branch, STYLE_POINTS + 4 * g)),
              arrangement = limited(read_int(branch, ARRANGEMENT_POINTS + 4 * g) + care);
    const double part = 0.75 / 3; /* of the rating: style or arrangement, whichever is worse */
    enum { CLOSE = 10 };          /* then both have to get better */
    consider(worst, read_int(branch, BRANCH_ATTACKS) * 10 / 3.0, GUESTS_ATTACKS);
    if (style < arrangement + CLOSE) consider(worst, (100 - style) * part, GUESTS_STYLE, STYLE_NAMES[best_style(city, g)]);
    if (arrangement < style + CLOSE) {
        const double half = part / 2;
        consider(worst, worn * part, GUESTS_WORN);
        consider(worst, min(100, 3 * (WANTED_MATCHING[g] - read_int(branch, MATCHING))) * half / 4, GUESTS_MATCHING);
        consider(worst, min(100, 3 * (WANTED_ONE_STYLE[g] - read_int(branch, ONE_STYLE))) * half / 4, GUESTS_ONE_STYLE);
        consider(worst, min(100, 3 * (WANTED_EVEN[g] - read_int(branch, EVEN))) * half / 4, GUESTS_EVEN);
        consider(worst, min(100, 3 * (WANTED_DECORATION[g] - read_int(branch, DECORATION))) * half / 4, GUESTS_DECORATION);
        const int full = read_int(branch, FULL) - BEST_FULL[g];
        consider(worst, min(100, 6 * abs(full)) * half / 3, "%s", full < 0 ? GUESTS_EMPTY : GUESTS_FULL);
        consider(worst, read_int(branch, SPACE) < WANTED_SPACE[g] ? 100 * half / 3 : 0, GUESTS_SPACE);
        const int chairs = read_int(branch, CHAIRS) - MOST_CHAIRS[g];
        consider(worst, (chairs > 1 ? 100 : chairs == 1 ? 50 : 0) * half / 3, GUESTS_CHAIRS, MOST_CHAIRS[g]);
    }
    /* Half of the points for music come from the extras. */
    const int extras = read_int(branch, EXTRAS);
    const int for_extras = likes_calm(g) ? (extras < 2    ? 100
                                            : extras == 2 ? 70
                                            : extras == 3 ? 30
                                                          : 0)
                                         : (extras > 1    ? 100
                                            : extras == 1 ? 70
                                                          : 30);
    const int for_music = 2 * limited(read_int(branch, MUSIC_POINTS + 4 * g)) - for_extras;
    consider(worst, (100 - for_music) / 2.0 / 4 / 3, "%s",
             read_int(branch, BRANCH_MUSIC) == NO_MUSIC ? GUESTS_NO_MUSIC : GUESTS_MUSIC);
    consider(worst, (100 - for_extras) / 2.0 / 4 / 3, "%s", likes_calm(g) ? GUESTS_FEWER_EXTRAS : GUESTS_MORE_EXTRAS);
}

static void judge_menu(Reason* worst, uint8_t* branch, const uint8_t* company, int points, int g) {
    const int price = limited(read_int(branch, PRICE_POINTS + 4 * g));
    const int recipes = count_recipes(company) + (read_int(branch, BRANCH_OWN_RECIPE) != 0);
    const int missing = max(0, WANTED_RECIPES[g] - recipes);
    const int variety = limited(100 - missing * missing * missing * missing);
    if (points >= price) { /* the price is the limit */
        consider(worst, (100 - price) / 3.0, GUESTS_PRICE, (100 - price + 9) / 10);
        return;
    }
    consider(worst, (100 - variety) / 2.0 / 3, GUESTS_RECIPES, recipes, WANTED_RECIPES[g]);
    consider(worst, (100 - limited(2 * points - variety)) / 2.0 / 3, GUESTS_TASTE);
}

static void judge_surroundings(Reason* worst, const uint8_t* place, int g) {
    consider(worst, count_persons(place, PUNK) * PUNK_COST[g], GUESTS_PUNKS);
    int cost = 0;
    for (int kind = 0; kind < VERMIN_KINDS; kind++) {
        const int count = count_persons(place, VERMIN + kind);
        if (count > 0) cost += VERMIN_COST[kind][g] * min(4, count / 5 + 1);
    }
    consider(worst, cost, GUESTS_VERMIN);
}

static void show_opinions(uint8_t* branch) {
    enum { CONTENT_FROM = 3 }; /* points that are not worth a word */
    const uint8_t *city = lookup(GAME + GAME_CITIES, read_int(branch, BRANCH_CITY), NULL),
                  *company = company_of(GAME, read_int(branch, BRANCH_OWNER)),
                  *place = *(const uint8_t* const*)(branch + BRANCH_PLACE);
    if (!city || !company || !place) return;
    char text[1000];
    int length = 0;
    const Staff staff = look_at_staff(branch);
    for (int g = 0; g < GROUPS; g++) {
        const int points = rate_all(branch, g, 0);
        rate_staff(branch, g), rate_furniture(branch, g); /* bring the stored values up to date */
        Reason worst = {CONTENT_FROM, GUESTS_CONTENT};
        judge_staff(&worst, &staff, g);
        judge_furniture(&worst, branch, city, g);
        judge_menu(&worst, branch, company, rate_menu(branch, g), g);
        judge_surroundings(&worst, place, g);
        length += snprintf(text + length, sizeof text - (size_t)length, "%s%s: %d\n%s", g ? "\n" : "", GROUP_NAMES[g],
                           points, worst.text);
    }
    notify(GAME, MESSAGE_IGNORED, GUESTS_TITLE, text, 0);
}

/* Rates a recipe as the game will do when the player saves or leaves it, and keeps the rating it has in `rating`. Until then
   it only counts how much there is of each ingredient. A recipe that has not changed keeps its rating, also when an opponent
   has the same by now. */
static void rate_unsaved(uint8_t* recipe, uint8_t rating[RATING_SIZE]) {
    memcpy(rating, recipe + RATING, RATING_SIZE);
    weigh(recipe);
    rate_recipe(recipe, own_number(GAME));
    if (memcmp(recipe + RECIPE_FIELDS, rating + RECIPE_FIELDS - RATING, RECIPE_FIELDS_SIZE) == 0)
        memcpy(recipe + RATING, rating, RATING_SIZE);
}

/* Only looking must not change the game. */
static void restore_rating(uint8_t* recipe, const uint8_t rating[RATING_SIZE]) {
    memcpy(recipe + RATING, rating, RATING_SIZE);
}

static void show_advice(uint8_t* recipe) {
    const uint8_t* city = lookup(GAME + GAME_CITIES, read_int(GAME, GAME_CITY), NULL);
    if (!city) return;
    uint8_t rating[RATING_SIZE];
    rate_unsaved(recipe, rating);
    char text[1000];
    int length = 0;
    for (int g = 0; g < GROUPS; g++) {
        char advice[60];
        recipe_advice(GAME, city, recipe, g, advice, sizeof advice);
        length += snprintf(text + length, sizeof text - (size_t)length, "%s%s: %d\n%s", g ? "\n" : "", GROUP_NAMES[g],
                           recipe_points(recipe, g), advice);
    }
    restore_rating(recipe, rating);
    notify(GAME, MESSAGE_IGNORED, RECIPE_TITLE, text, 0);
}

/* Whether the page of a view is on the screen and nothing covers it. */
static bool shows(int view) {
    const uint8_t* game = GAME;
    return game && read_int(game, GAME_VIEW) == view && read_int(game, GAME_PAGE) && !read_int(game, GAME_QUESTION);
}

/* The restaurant on the screen if it is one of the player's own, or null. */
static uint8_t* shown_branch(void) {
    if (!shows(VIEW_BRANCH)) return NULL;
    uint8_t* branch = *(uint8_t* const*)(GAME + GAME_BRANCH);
    return branch && read_int(branch, BRANCH_OWNER) == own_number(GAME) ? branch : NULL;
}

static uint8_t* shown_recipe(void) { return shows(VIEW_RECIPE) ? *(uint8_t* const*)(GAME + GAME_RECIPE) : NULL; }

/* Gets the events of the main window instead of its own function. Keys in text fields do not get here. */
static void __cdecl handle_window(uint8_t* window, int id, int event, int value) {
    const bool asked = event == EVENT_KEY && (value | 0x20) == 'g';
    uint8_t* branch = asked ? shown_branch() : NULL;
    uint8_t* recipe = asked ? shown_recipe() : NULL;
    if (branch)
        show_opinions(branch);
    else if (recipe)
        show_advice(recipe);
    else
        main_handler(window, id, event, value);
}

/* The points for the dials of the page where the player puts on ingredients, instead of the stored ones. */
static int THISCALL points_for_dial(uint8_t* recipe, int group) {
    static int points[GROUPS];
    if (group == 0) { /* the game asks for one after the other */
        uint8_t rating[RATING_SIZE];
        rate_unsaved(recipe, rating);
        for (int g = 0; g < GROUPS; g++) points[g] = recipe_points(recipe, g);
        restore_rating(recipe, rating);
    }
    return points[group];
}

/* Called instead of sub_4812f0 when the player has put on an ingredient, taken it back or put it on again. */
static int THISCALL recipe_changed(uint8_t* page, int save_button) {
    uint8_t* recipe = *(uint8_t**)DESIGNED_RECIPE;
    if (recipe)
        for (int g = 0; g < GROUPS; g++)
            turn_dial(page, DIALS, g, points_for_dial(recipe, g), *(const char* const*)DIAL_TEXT);
    return enable(page, save_button);
}

static bool write_code(uint32_t address, const char* expected, uint32_t value) {
    enum { SIZE = 5 }; /* one byte for the instruction, then a number */
    DWORD protection;
    if (memcmp((const void*)address, expected, SIZE) != 0 ||
        !VirtualProtect((void*)address, SIZE, PAGE_EXECUTE_READWRITE, &protection))
        return false;
    memcpy((void*)(address + 1), &value, sizeof value);
    VirtualProtect((void*)address, SIZE, protection, &protection);
    FlushInstructionCache(GetCurrentProcess(), (void*)address, SIZE);
    return true;
}

static void install(void) {
    static const struct {
        uint32_t address;
        const char* expected;
        const void* target;
    } calls[] = {
        {0x4b763f, "\xe8\xac\x9c\xfc\xff", recipe_changed}, /* taken back */
        {0x4b7689, "\xe8\x62\x9c\xfc\xff", recipe_changed}, /* put on again */
        {0x4b76fb, "\xe8\xf0\x9b\xfc\xff", recipe_changed}, /* put on */
        {0x4b6a45, "\xe8\x86\xdd\xf9\xff", points_for_dial},
    };
    if (IsBadReadPtr((const void*)0x401000, 0x15b000)) return;
    write_code(HANDLER_ARGUMENT, "\x68\x50\xe1\x43\x00", (uint32_t)handle_window); /* push 43e150h */
    for (size_t i = 0; i < sizeof calls / sizeof *calls; i++)
        write_code(calls[i].address, calls[i].expected, (uint32_t)calls[i].target - (calls[i].address + 5));
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        install();
    }
    return TRUE;
}
