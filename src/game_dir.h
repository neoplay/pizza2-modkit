/* What the mod-kit and the map editor share: finding the game, the settings file, and switching to each other. */
#ifndef GAME_DIR_H
#define GAME_DIR_H

#include "common.h"

#define SETTINGS_FILE L"modkit.ini"
#define SETTINGS_SECTION L"modkit"
#define MODKIT_CLASS L"Pizza2Modkit" /* window classes */
#define EDITOR_CLASS L"Pizza2Mapeditor"

bool contains_game(const wchar_t* folder);

/* Looks next to the mod-kit and in the default folder of the game's setup. `game_dir` holds PATH_CAP characters. */
bool find_game(const wchar_t* kit_dir, wchar_t* game_dir);

/* Brings the window of a running program to the front. False if there is none. */
bool show_running(const wchar_t* window_class);

#endif
