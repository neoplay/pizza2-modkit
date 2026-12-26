#include "new_level.h"

#include <stdio.h>
#include <string.h>

#include "../level.h"
#include "../messages.h"
#include "../pak.h"
#include "document.h"

enum { ID_BASE = 10, ID_NAME, ID_EMPTY };
enum { NAME_LENGTH = 14 /* longer names are cut off in the game */ };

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
        if (!file_exists(path)) return true;
    }
    return false;
}

static bool create(void) {
    wchar_t wide_name[NAME_LENGTH + 1];
    char name[TITLE_SIZE], id[4];
    GetWindowTextW(dialog.name, wide_name, NAME_LENGTH + 1);
    WideCharToMultiByte(CP_UTF8, 0, wide_name, -1, name, sizeof name, NULL, NULL);
    if (!*name || strchr(name, '"')) return complain(ED_NEW_BAD_NAME, dialog.name);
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
            SetBkMode((HDC)wparam, TRANSPARENT);
            return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

static HWND add(const wchar_t* class_name, const wchar_t* text, DWORD style, int x, int y, int width, int height, int id,
                HFONT font, int dpi) {
    HWND control =
        CreateWindowExW(wcscmp(class_name, L"EDIT") == 0 ? WS_EX_CLIENTEDGE : 0, class_name, text,
                        WS_CHILD | WS_VISIBLE | style, MulDiv(x, dpi, 96), MulDiv(y, dpi, 96), MulDiv(width, dpi, 96),
                        MulDiv(height, dpi, 96), dialog.window, (HMENU)(INT_PTR)id, NULL, NULL);
    SendMessageW(control, WM_SETFONT, (WPARAM)font, TRUE);
    return control;
}

bool new_level_dialog(HWND owner, HFONT font, int dpi, const wchar_t* kit_dir, const wchar_t* game_dir, char id[4],
                      bool* empty) {
    static bool registered;
    if (!registered) {
        WNDCLASSW info;
        memset(&info, 0, sizeof info);
        info.lpfnWndProc = dialog_proc;
        info.lpszClassName = L"Pizza2NewLevel";
        info.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
        info.hCursor = LoadCursor(NULL, IDC_ARROW);
        registered = RegisterClassW(&info) != 0;
    }
    memset(&dialog, 0, sizeof dialog);
    dialog.kit_dir = kit_dir;
    dialog.game_dir = game_dir;
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    RECT area = {0, 0, MulDiv(380, dpi, 96), MulDiv(200, dpi, 96)}, parent;
    AdjustWindowRect(&area, style, FALSE);
    GetWindowRect(owner, &parent);
    const int width = area.right - area.left, height = area.bottom - area.top;
    dialog.window = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, L"Pizza2NewLevel", ED_NEW_TITLE, style,
                                    (parent.left + parent.right - width) / 2, (parent.top + parent.bottom - height) / 2,
                                    width, height, owner, NULL, NULL, NULL);
    add(L"STATIC", ED_NEW_BASE, 0, 16, 14, 340, 18, 0, font, dpi);
    dialog.base = add(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 16, 34, 348, 300, ID_BASE, font, dpi);
    add(L"STATIC", ED_NEW_NAME, 0, 16, 66, 340, 18, 0, font, dpi);
    dialog.name = add(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, 16, 86, 348, 24, ID_NAME, font, dpi);
    dialog.empty = add(L"BUTTON", ED_NEW_EMPTY, WS_TABSTOP | BS_AUTOCHECKBOX, 16, 122, 348, 22, ID_EMPTY, font, dpi);
    add(L"BUTTON", ED_OK, WS_TABSTOP | BS_DEFPUSHBUTTON, 138, 158, 108, 30, IDOK, font, dpi);
    add(L"BUTTON", ED_CANCEL, WS_TABSTOP, 256, 158, 108, 30, IDCANCEL, font, dpi);
    SendMessageW(dialog.name, EM_LIMITTEXT, NAME_LENGTH, 0);
    fill_city_box(dialog.base, game_dir);
    EnableWindow(owner, FALSE);
    ShowWindow(dialog.window, SW_SHOW);
    SetFocus(dialog.name);
    MSG message;
    while (!dialog.done && GetMessageW(&message, NULL, 0, 0) > 0) {
        if (IsDialogMessageW(dialog.window, &message)) continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    EnableWindow(owner, TRUE);
    DestroyWindow(dialog.window);
    SetForegroundWindow(owner);
    if (dialog.created) {
        strcpy(id, dialog.result);
        *empty = dialog.start_empty;
    }
    return dialog.created;
}
