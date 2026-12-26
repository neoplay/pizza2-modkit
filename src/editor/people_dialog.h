/* Window for the names of the citizens. */
#ifndef PEOPLE_DIALOG_H
#define PEOPLE_DIALOG_H

#include "document.h"

void people_dialog(HWND owner, HFONT font, int dpi, const wchar_t* kit_dir, const wchar_t* game_dir,
                   const Document* document);

#endif
