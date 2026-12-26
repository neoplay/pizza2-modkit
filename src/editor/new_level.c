#include "new_level.h"

#include <stdio.h>
#include <string.h>

#include "../level.h"
#include "../messages.h"
#include "../pak.h"
#include "backup.h"
#include "dialog.h"
#include "document.h"

enum { ID_BASE = 10, ID_NAME, ID_EMPTY };

static struct {
    const wchar_t *kit_dir, *game_dir;
    HWND window, base, name, empty;
    char result[4];
    bool done, created, start_empty;
} dialog;

void fill_city_box(HWND box, const wchar_t* game_dir) {
    Pak archive;
    const bool opened = pak_open(&archive, game_dir, L"main.pak");
    for (int i = 0; i < CITY_COUNT; i++) {
        char path[32], title[TITLE_SIZE];
        wchar_t wide[TITLE_SIZE];
        Buffer file;
        snprintf(path, sizeof path, "daten\\%s.ini", CITIES[i]);
        strcpy(title, CITIES[i]);
        if (opened && pak_read_named(&archive, path, &file)) {
            if (!level_read_field((const char*)file.data, "NAME", title, sizeof title)) strcpy(title, CITIES[i]);
            buffer_free(&file);
        }
        MultiByteToWideChar(CODEPAGE_GAME, 0, title, -1, wide, TITLE_SIZE);
        SendMessageW(box, CB_ADDSTRING, 0, (LPARAM)wide);
    }
    if (opened) pak_close(&archive);
    SendMessageW(box, CB_SETCURSEL, 0, 0);
}

static bool complain(const wchar_t* text, HWND control) {
    MessageBoxW(dialog.window, text, ED_NEW_TITLE, MB_OK | MB_ICONINFORMATION);
    SetFocus(control);
    return false;
}

/* The game sorts its cities by file name and picks sounds by the position in that list, so ids of levels must come after
   those of the original cities. Takes the first free one from z00 to zzz. */
static bool find_free_id(char id[4]) {
    static const char digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    for (int i = 0; i < 36 * 36; i++) {
        wchar_t path[PATH_CAP];
        snprintf(id, 4, "z%c%c", digits[i / 36], digits[i % 36]);
        format_path(path, PATH_CAP, L"%ls\\levels\\%hs.txt", dialog.kit_dir, id);
        if (!file_exists(path) && !backup_exists(dialog.kit_dir, id)) return true; /* no versions of another level */
    }
    return false;
}

bool level_name_read(HWND edit, char name[TITLE_SIZE]) {
    wchar_t wide_name[LEVEL_NAME_LENGTH + 1];
    GetWindowTextW(edit, wide_name, LEVEL_NAME_LENGTH + 1);
    WideCharToMultiByte(CP_UTF8, 0, wide_name, -1, name, TITLE_SIZE, NULL, NULL);
    return *name && !strchr(name, '"');
}

static bool create(void) {
    char name[TITLE_SIZE], id[4];
    if (!level_name_read(dialog.name, name)) return complain(ED_NEW_BAD_NAME, dialog.name);
    if (!find_free_id(id)) return false;
    const LRESULT city = SendMessageW(dialog.base, CB_GETCURSEL, 0, 0);
    if (city < 0 || city >= CITY_COUNT) return false;
    log_clear();
    if (!document_create(dialog.kit_dir, dialog.game_dir, CITIES[city], id, name)) return complain(log_text, dialog.name);
    strcpy(dialog.result, id);
    dialog.start_empty = SendMessageW(dialog.empty, BM_GETCHECK, 0, 0) == BST_CHECKED;
    return true;
}

static LRESULT CALLBACK dialog_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_COMMAND:
            if (LOWORD(wparam) == IDOK) dialog.created = dialog.done = create();
            if (LOWORD(wparam) == IDCANCEL) dialog.done = true;
            return 0;
        case WM_CLOSE:
            dialog.done = true;
            return 0;
        case WM_CTLCOLORSTATIC:
            return dialog_label_colour((HDC)wparam);
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

bool new_level_dialog(HWND owner, HFONT font, int dpi, const wchar_t* kit_dir, const wchar_t* game_dir, char id[4],
                      bool* empty) {
    memset(&dialog, 0, sizeof dialog);
    dialog.kit_dir = kit_dir;
    dialog.game_dir = game_dir;
    HWND window = dialog.window = dialog_create(owner, L"Pizza2NewLevel", ED_NEW_TITLE, dialog_proc, 380, 200, dpi);
    dialog_add(window, L"STATIC", ED_NEW_BASE, 0, (RECT){16, 14, 356, 32}, 0, font, dpi);
    dialog.base = dialog_add(window, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, (RECT){16, 34, 364, 334},
                             ID_BASE, font, dpi);
    dialog_add(window, L"STATIC", ED_NEW_NAME, 0, (RECT){16, 66, 356, 84}, 0, font, dpi);
    dialog.name =
        dialog_add(window, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, (RECT){16, 86, 364, 110}, ID_NAME, font, dpi);
    dialog.empty = dialog_add(window, L"BUTTON", ED_NEW_EMPTY, WS_TABSTOP | BS_AUTOCHECKBOX, (RECT){16, 122, 364, 144},
                              ID_EMPTY, font, dpi);
    dialog_add(window, L"BUTTON", ED_OK, WS_TABSTOP | BS_DEFPUSHBUTTON, (RECT){138, 158, 246, 188}, IDOK, font, dpi);
    dialog_add(window, L"BUTTON", ED_CANCEL, WS_TABSTOP, (RECT){256, 158, 364, 188}, IDCANCEL, font, dpi);
    SendMessageW(dialog.name, EM_LIMITTEXT, LEVEL_NAME_LENGTH, 0);
    fill_city_box(dialog.base, game_dir);
    dialog_run(window, owner, dialog.name, &dialog.done);
    if (dialog.created) {
        strcpy(id, dialog.result);
        *empty = dialog.start_empty;
    }
    return dialog.created;
}
