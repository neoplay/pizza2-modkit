#include "people_dialog.h"

#include <stdlib.h>
#include <string.h>

#include "../messages.h"
#include "backup.h"
#include "dialog.h"
#include "people.h"

enum { ID_RESET = 10, ID_LISTS = 20 };

static struct {
    HWND window, edits[NAME_LISTS], titles[NAME_LISTS];
    const wchar_t* kit_dir;
    const char* id;
    People city;
    bool done;
} dialog;

static const wchar_t* const TITLES[NAME_LISTS] = {ED_PEOPLE_FEMALE, ED_PEOPLE_MALE, ED_PEOPLE_FAMILY};

static wchar_t* read_list(int list) {
    const int size = GetWindowTextLengthW(dialog.edits[list]) + 1;
    wchar_t* text = calloc((size_t)size, sizeof *text);
    GetWindowTextW(dialog.edits[list], text, size);
    return text;
}

static void show_count(int list) {
    wchar_t text[80], *names = read_list(list);
    format_path(text, 80, ED_SUB_COUNT, TITLES[list], people_count(names));
    SetWindowTextW(dialog.titles[list], text);
    free(names);
}

static void show_people(const People* people) {
    for (int i = 0; i < NAME_LISTS; i++) {
        SetWindowTextW(dialog.edits[i], people->lists[i]);
        show_count(i);
    }
}

/* Marks the name that cannot be used. */
static bool check_list(int list, const wchar_t* names) {
    int start, length;
    wchar_t text[300], name[41];
    const NamesProblem problem = people_check(names, &start, &length);
    if (problem == NAMES_GOOD) return true;
    format_path(name, 41, L"%.*ls", length, names + start);
    if (problem == NAMES_EMPTY)
        format_path(text, 300, ED_PEOPLE_EMPTY, TITLES[list]);
    else
        format_path(text, 300, problem == NAME_TOO_LONG ? ED_PEOPLE_TOO_LONG : ED_PEOPLE_BAD_LETTER, name, LONGEST_NAME);
    MessageBoxW(dialog.window, text, ED_PEOPLE_TITLE, MB_OK | MB_ICONINFORMATION);
    SetFocus(dialog.edits[list]);
    SendMessageW(dialog.edits[list], EM_SETSEL, (WPARAM)start, start + length);
    SendMessageW(dialog.edits[list], EM_SCROLLCARET, 0, 0);
    return false;
}

static bool save(void) {
    People people;
    bool ok = true;
    for (int i = 0; i < NAME_LISTS; i++) people.lists[i] = read_list(i);
    for (int i = 0; ok && i < NAME_LISTS; i++) ok = check_list(i, people.lists[i]);
    ok = ok && backup_before_saving(dialog.window, dialog.kit_dir, dialog.id);
    if (ok && !people_save(dialog.kit_dir, dialog.id, &people, &dialog.city)) {
        MessageBoxW(dialog.window, ED_PEOPLE_WRITE_FAILED, ED_PEOPLE_TITLE, MB_OK | MB_ICONWARNING);
        ok = false;
    }
    people_free(&people);
    return ok;
}

/* Edits with several lines keep Tab and Escape for themselves and do not know Ctrl+A. */
static LRESULT CALLBACK edit_proc(HWND edit, UINT message, WPARAM wparam, LPARAM lparam) {
    const WNDPROC original = (WNDPROC)GetWindowLongPtrW(edit, GWLP_USERDATA);
    if (message == WM_CHAR && wparam == 1) {
        SendMessageW(edit, EM_SETSEL, 0, -1);
        return 0;
    }
    LRESULT result = CallWindowProcW(original, edit, message, wparam, lparam);
    const MSG* key = (const MSG*)lparam;
    if (message == WM_GETDLGCODE) result &= ~DLGC_HASSETSEL; /* else Tab marks the whole list, and typing replaces it */
    if (message == WM_GETDLGCODE && key && (key->wParam == VK_TAB || key->wParam == VK_ESCAPE))
        result &= ~(DLGC_WANTTAB | DLGC_WANTALLKEYS);
    return result;
}

static LRESULT CALLBACK dialog_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_COMMAND: {
            const int id = LOWORD(wparam), list = id - ID_LISTS;
            if (id == IDOK) dialog.done = save();
            if (id == IDCANCEL) dialog.done = true;
            if (id == ID_RESET) show_people(&dialog.city);
            if (list >= 0 && list < NAME_LISTS && HIWORD(wparam) == EN_CHANGE) show_count(list);
            return 0;
        }
        case WM_CLOSE:
            dialog.done = true;
            return 0;
        case WM_CTLCOLORSTATIC:
            return dialog_label_colour((HDC)wparam);
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

void people_dialog(HWND owner, HFONT font, int dpi, const wchar_t* kit_dir, const wchar_t* game_dir,
                   const Document* document) {
    enum { COLUMN = 208, LONGEST_TEXT = 1000000 };
    People people;
    memset(&dialog, 0, sizeof dialog);
    dialog.kit_dir = kit_dir;
    dialog.id = document->id;
    if (!people_read_city(game_dir, document->base, &dialog.city)) {
        MessageBoxW(owner, ED_PEOPLE_READ_FAILED, ED_PEOPLE_TITLE, MB_OK | MB_ICONWARNING);
        return;
    }
    if (!people_read(kit_dir, game_dir, document->id, document->base, &people)) {
        people_free(&dialog.city);
        return;
    }
    HWND window = dialog.window = dialog_create(owner, L"Pizza2People", ED_PEOPLE_TITLE, dialog_proc, 644, 480, dpi);
    for (int i = 0; i < NAME_LISTS; i++) {
        const int x = 16 + i * COLUMN;
        dialog.titles[i] = dialog_add(window, L"STATIC", L"", SS_NOPREFIX, (RECT){x, 14, x + 196, 32}, 0, font, dpi);
        dialog.edits[i] = dialog_add(
            window, L"EDIT", L"", WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | ES_AUTOHSCROLL,
            (RECT){x, 36, x + 196, 372}, ID_LISTS + i, font, dpi);
        SendMessageW(dialog.edits[i], EM_LIMITTEXT, LONGEST_TEXT, 0);
        SetWindowLongPtrW(dialog.edits[i], GWLP_USERDATA, GetWindowLongPtrW(dialog.edits[i], GWLP_WNDPROC));
        SetWindowLongPtrW(dialog.edits[i], GWLP_WNDPROC, (LONG_PTR)edit_proc);
    }
    dialog_add(window, L"STATIC", ED_PEOPLE_HINT, SS_NOPREFIX, (RECT){16, 382, 628, 420}, 0, font, dpi);
    dialog_add(window, L"BUTTON", ED_PEOPLE_RESET, WS_TABSTOP, (RECT){16, 434, 226, 464}, ID_RESET, font, dpi);
    dialog_add(window, L"BUTTON", ED_SET_SAVE, WS_TABSTOP, (RECT){404, 434, 512, 464}, IDOK, font, dpi);
    dialog_add(window, L"BUTTON", ED_CANCEL, WS_TABSTOP, (RECT){520, 434, 628, 464}, IDCANCEL, font, dpi);
    show_people(&people);
    dialog_run(window, owner, dialog.edits[0], &dialog.done);
    people_free(&people);
    people_free(&dialog.city);
}
