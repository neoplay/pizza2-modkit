/* Dialog for creating a level from one of the original cities. */
#ifndef NEW_LEVEL_H
#define NEW_LEVEL_H

#include "../common.h"

/* Returns true and the id once the level was created. */
bool new_level_dialog(HWND owner, HFONT font, int dpi, const wchar_t* kit_dir, const wchar_t* game_dir, char id[4]);

#endif
