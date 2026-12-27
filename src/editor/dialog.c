#include "dialog.h"

#include <string.h>

#include "../theme.h"

HWND dialog_create(HWND owner, const wchar_t* class_name, const wchar_t* title, WNDPROC proc, int width, int height,
                   int dpi) {
    WNDCLASSW info;
    memset(&info, 0, sizeof info);
    if (!GetClassInfoW(NULL, class_name, &info)) {
        memset(&info, 0, sizeof info);
        info.lpfnWndProc = proc;
        info.lpszClassName = class_name;
        info.hbrBackground = theme_brush(THEME_BACK);
        info.hCursor = LoadCursor(NULL, IDC_ARROW);
        RegisterClassW(&info); /* fails harmlessly if it exists */
    }
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    RECT area = {0, 0, MulDiv(width, dpi, 96), MulDiv(height, dpi, 96)}, parent;
    AdjustWindowRect(&area, style, FALSE);
    GetWindowRect(owner, &parent);
    width = area.right - area.left;
    height = area.bottom - area.top;
    return CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, class_name, title, style,
                           (parent.left + parent.right - width) / 2, max(0, (parent.top + parent.bottom - height) / 2),
                           width, height, owner, NULL, NULL, NULL);
}

HWND dialog_add(HWND window, const wchar_t* class_name, const wchar_t* text, DWORD style, RECT place, int id, HFONT font,
                int dpi) {
    HWND control = CreateWindowExW(wcscmp(class_name, L"EDIT") == 0 ? WS_EX_CLIENTEDGE : 0, class_name, text,
                                   WS_CHILD | WS_VISIBLE | style, MulDiv(place.left, dpi, 96), MulDiv(place.top, dpi, 96),
                                   MulDiv(place.right - place.left, dpi, 96), MulDiv(place.bottom - place.top, dpi, 96),
                                   window, (HMENU)(INT_PTR)id, NULL, NULL);
    SendMessageW(control, WM_SETFONT, (WPARAM)font, TRUE);
    if (wcscmp(class_name, L"BUTTON") == 0) theme_button(control, id == IDOK, THEME_BACK);
    return control;
}

void dialog_run(HWND window, HWND owner, HWND focus, const bool* done) {
    MSG message;
    EnableWindow(owner, FALSE);
    ShowWindow(window, SW_SHOW);
    SetFocus(focus);
    while (!*done && GetMessageW(&message, NULL, 0, 0) > 0) {
        if (IsDialogMessageW(window, &message)) continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    EnableWindow(owner, TRUE);
    DestroyWindow(window);
    SetForegroundWindow(owner);
}

LRESULT dialog_label_colour(HDC dc) { return theme_label(dc, THEME_TEXT, THEME_BACK); }
