/* What the objects are called in the editor: a German name, and the one the game uses. */
#ifndef NAMES_H
#define NAMES_H

#include "assets.h"

/* Without file extension; for users who know the game's files. */
void object_system_name(const Assets* assets, int object, wchar_t* out, size_t capacity);

/* The system name if there is no other. */
void object_title(const Assets* assets, int object, wchar_t* out, size_t capacity);
bool object_has_title(const Assets* assets, int object);

/* Every word has to be part of one of the names, in any case. A word such as "H_BANK", with _ at the second place, has to be
   the beginning of the system name. */
bool object_matches(const Assets* assets, int object, const wchar_t* search);

#endif
