/* The settings of a city that count in free play, from levels\<id>.txt or the game's daten\<id>.ini. */
#ifndef SETTINGS_H
#define SETTINGS_H

#include "../level.h"

typedef enum {
    SETTING_RENTS,
    SETTING_PATIENCE,
    SETTING_PRICES,
    SETTING_INCOME,
    SETTING_QUALITY,
    SETTING_COMFORT,
    SETTING_CLIMATE,  /* degrees in spring, summer, autumn and winter */
    SETTING_CITIZENS, /* share of each group in percent */
    SETTING_VISITORS, /* of the stadium, by group */
    SETTING_TASTE,    /* of the country, by kind of ingredient: 1 likes, 0 neutral, -1 dislikes */
    SETTING_COUNT
} Setting;
enum { SINGLE_SETTINGS = SETTING_CLIMATE, SEASONS = 4, GROUPS_OF_CITIZENS = 8, INGREDIENTS = 6, MAX_VALUES = 8 };

typedef struct {
    int values[SETTING_COUNT][MAX_VALUES];
} Settings;

typedef struct {
    int count, lowest, highest; /* number of values, and what makes sense */
} SettingRule;
extern const SettingRule SETTING_RULES[SETTING_COUNT];

/* False if something is missing. */
bool settings_read(const char* text, Settings* settings);

/* Copy of the text with other values and, if not NULL, another name; the caller frees it. Everything else stays as it is,
   also comments. */
char* settings_write(const char* text, const Settings* settings, const char* name);

/* Settings of all original cities, in the order of CITIES. */
bool settings_read_cities(const wchar_t* game_dir, Settings cities[CITY_COUNT]);

#endif
