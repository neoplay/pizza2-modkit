/* Installs and removes the payload without ever losing a file the user owns. */
#ifndef INSTALL_H
#define INSTALL_H

#include "payload.h"

bool install_mod(const wchar_t* game_dir, const wchar_t* kit_dir, const Options* options);
bool remove_mod(const wchar_t* game_dir);

/* Is there a list of files that this or an earlier release created? */
bool is_mod_installed(const wchar_t* game_dir);

#endif
