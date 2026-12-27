#include "versions_dialog.h"

#include <stdlib.h>
#include <string.h>

#include "../level.h"
#include "../messages.h"
#include "../theme.h"
#include "dialog.h"
#include "document.h"
#include "preview.h"

enum { ID_VERSIONS = 10 };

static struct {
    HWND window, list;
    const wchar_t* kit_dir;
    const char* id;
    wchar_t (*stamps)[STAMP_SIZE];
    uint32_t pixels[PREVIEW_SIDE * PREVIEW_SIDE];
    RECT picture;
    bool has_picture, done, restored;
} dialog;

static int selected(void) { return (int)SendMessageW(dialog.list, LB_GETCURSEL, 0, 0); }

static void load_picture(void) {
    wchar_t path[PATH_CAP];
    Buffer file;
    dialog.has_picture = false;
    if (selected() >= 0) {
        backup_path(path, dialog.kit_dir, dialog.id, dialog.stamps[selected()], L"spr");
        if (file_exists(path) && read_file(path, &file)) {
            dialog.has_picture = preview_decode(&file, dialog.pixels);
            buffer_free(&file);
        }
    }
    InvalidateRect(dialog.window, &dialog.picture, TRUE);
}

static void draw_picture(HDC dc) {
    RECT place = dialog.picture;
    if (!dialog.has_picture) {
        FillRect(dc, &place, theme_brush(THEME_CARD));
        HGDIOBJ old = SelectObject(dc, (HFONT)SendMessageW(dialog.list, WM_GETFONT, 0, 0));
        SetBkMode(dc, TRANSPARENT);
        DrawTextW(dc, ED_VERSION_NO_PICTURE, -1, &place, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
        SelectObject(dc, old);
        return;
    }
    BITMAPINFO info;
    memset(&info, 0, sizeof info);
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = PREVIEW_SIDE;
    info.bmiHeader.biHeight = -PREVIEW_SIDE;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    SetStretchBltMode(dc, HALFTONE);
    SetBrushOrgEx(dc, 0, 0, NULL);
    StretchDIBits(dc, place.left, place.top, place.right - place.left, place.bottom - place.top, 0, 0, PREVIEW_SIDE,
                  PREVIEW_SIDE, dialog.pixels, &info, DIB_RGB_COLORS, SRCCOPY);
}

static void restore(void) {
    if (selected() < 0) return;
    if (!backup_restore(dialog.kit_dir, dialog.id, dialog.stamps[selected()])) {
        MessageBoxW(dialog.window, ED_VERSION_FAILED, ED_VERSIONS_TITLE, MB_OK | MB_ICONWARNING);
        return;
    }
    dialog.restored = dialog.done = true;
}

static LRESULT CALLBACK dialog_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_COMMAND:
            if (LOWORD(wparam) == IDOK) restore();
            if (LOWORD(wparam) == IDCANCEL) dialog.done = true;
            if (LOWORD(wparam) == ID_VERSIONS && HIWORD(wparam) == LBN_SELCHANGE) load_picture();
            if (LOWORD(wparam) == ID_VERSIONS && HIWORD(wparam) == LBN_DBLCLK) restore();
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT paint;
            draw_picture(BeginPaint(window, &paint));
            EndPaint(window, &paint);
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

/* Date, time and the name that the level had. */
static void add_version(const wchar_t* stamp) {
    wchar_t path[PATH_CAP], name[TITLE_SIZE] = L"", text[TITLE_SIZE + 60];
    char title[TITLE_SIZE];
    Buffer file;
    backup_path(path, dialog.kit_dir, dialog.id, stamp, L"txt");
    if (file_exists(path) && read_file(path, &file)) {
        if (level_read_field((const char*)file.data, "NAME", title, sizeof title))
            MultiByteToWideChar(CP_UTF8, 0, title, -1, name, TITLE_SIZE);
        buffer_free(&file);
    }
    /* "2026-12-26 21.40.15" */
    format_path(text, TITLE_SIZE + 60, ED_VERSION_ENTRY, stamp + 8, stamp + 5, stamp, stamp + 11, stamp + 14, name);
    SendMessageW(dialog.list, LB_ADDSTRING, 0, (LPARAM)text);
}

bool versions_dialog(HWND owner, HFONT font, int dpi, const wchar_t* kit_dir, const char* id) {
    memset(&dialog, 0, sizeof dialog);
    dialog.kit_dir = kit_dir;
    dialog.id = id;
    dialog.stamps = malloc(MAX_BACKUPS * sizeof *dialog.stamps);
    const int count = backup_list(kit_dir, id, dialog.stamps);
    if (count == 0) {
        MessageBoxW(owner, ED_VERSIONS_NONE, ED_VERSIONS_TITLE, MB_OK | MB_ICONINFORMATION);
        free(dialog.stamps);
        return false;
    }
    HWND window = dialog.window = dialog_create(owner, L"Pizza2Versions", ED_VERSIONS_TITLE, dialog_proc, 640, 320, dpi);
    dialog.list =
        dialog_add(window, L"LISTBOX", L"", WS_TABSTOP | WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                   (RECT){16, 16, 316, 260}, ID_VERSIONS, font, dpi);
    dialog_add(window, L"STATIC", ED_VERSIONS_HINT, SS_NOPREFIX, (RECT){332, 172, 624, 260}, 0, font, dpi);
    dialog_add(window, L"BUTTON", ED_VERSION_RESTORE, WS_TABSTOP | BS_DEFPUSHBUTTON, (RECT){378, 276, 506, 306}, IDOK, font,
               dpi);
    dialog_add(window, L"BUTTON", ED_CANCEL, WS_TABSTOP, (RECT){516, 276, 624, 306}, IDCANCEL, font, dpi);
    dialog.picture = (RECT){MulDiv(332, dpi, 96), MulDiv(16, dpi, 96), MulDiv(624, dpi, 96), MulDiv(162, dpi, 96)};
    for (int i = 0; i < count; i++) add_version(dialog.stamps[i]);
    SendMessageW(dialog.list, LB_SETCURSEL, 0, 0);
    load_picture();
    dialog_run(window, owner, dialog.list, &dialog.done);
    free(dialog.stamps);
    return dialog.restored;
}
