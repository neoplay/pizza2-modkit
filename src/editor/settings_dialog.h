/* Window for the settings of a level. */
#ifndef SETTINGS_DIALOG_H
#define SETTINGS_DIALOG_H

#include "document.h"

/* Changes levels\<id>.txt and the title of the document. Returns false if nothing was saved. */
bool settings_dialog(HWND owner, HFONT font, int dpi, const wchar_t* kit_dir, const wchar_t* game_dir, Document* document);

#endif
