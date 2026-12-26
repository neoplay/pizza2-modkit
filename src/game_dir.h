/* Finding the game. The mod-kit and the map editor share their settings file. */
#ifndef GAME_DIR_H
#define GAME_DIR_H

#include "common.h"

#define SETTINGS_FILE L"modkit.ini"
#define SETTINGS_SECTION L"modkit"

bool contains_game(const wchar_t* folder);

/* Looks next to the mod-kit and in the default folder of the game's setup. `game_dir` holds PATH_CAP characters. */
bool find_game(const wchar_t* kit_dir, wchar_t* game_dir);

#endif
