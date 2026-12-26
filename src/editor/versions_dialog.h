/* Window with the earlier versions of a level. */
#ifndef VERSIONS_DIALOG_H
#define VERSIONS_DIALOG_H

#include "backup.h"

/* Returns true if the files of the level were replaced by an earlier version. */
bool versions_dialog(HWND owner, HFONT font, int dpi, const wchar_t* kit_dir, const char* id);

#endif
