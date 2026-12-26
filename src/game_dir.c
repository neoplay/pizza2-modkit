#include "game_dir.h"

#include <shlobj.h>

bool contains_game(const wchar_t* folder) {
    wchar_t path[PATH_CAP];
    format_path(path, PATH_CAP, L"%ls\\pizza2.exe", folder);
    return file_exists(path);
}

bool find_game(const wchar_t* kit_dir, wchar_t* game_dir) {
    wchar_t programs[MAX_PATH], folder[PATH_CAP];
    if (contains_game(kit_dir)) {
        wcscpy(game_dir, kit_dir);
        return true;
    }
    /* C:\Program Files (x86) on 64-bit Windows, because this is a 32-bit program */
    if (SHGetFolderPathW(NULL, CSIDL_PROGRAM_FILES, NULL, SHGFP_TYPE_CURRENT, programs) != S_OK) return false;
    format_path(folder, PATH_CAP, L"%ls\\Software2000\\Pizza Connection 2", programs);
    if (!contains_game(folder)) return false;
    wcscpy(game_dir, folder);
    return true;
}
