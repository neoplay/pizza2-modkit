/* Dialog for creating a level from one of the original cities. */
#ifndef NEW_LEVEL_H
#define NEW_LEVEL_H

#include "../common.h"

/* Returns true and the id once the level was created. `empty`: the user wants to start without the city's contents. */
bool new_level_dialog(HWND owner, HFONT font, int dpi, const wchar_t* kit_dir, const wchar_t* game_dir, char id[4],
                      bool* empty);

/* Fills a combo box with the names of the original cities, in the order of CITIES, and selects the first. */
void fill_city_box(HWND box, const wchar_t* game_dir);

#endif
