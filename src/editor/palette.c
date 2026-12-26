#include "palette.h"

#include <stdio.h>
#include <string.h>

#include "../messages.h"
#include "canvas.h"

enum {
    GROUP_FUNCTION,
    GROUP_HOMES,
    GROUP_PLANTS,
    GROUP_LIGHTS,
    GROUP_SIGHTS,
    GROUP_SIGNS,
    GROUP_OTHER,
    GROUP_CITY,
    GROUP_ALL
};

static const wchar_t* const GROUPS[] = {ED_GROUP_FUNCTION, ED_GROUP_HOMES, ED_GROUP_PLANTS, ED_GROUP_LIGHTS, ED_GROUP_SIGHTS,
                                        ED_GROUP_SIGNS,    ED_GROUP_OTHER, ED_GROUP_CITY,   ED_GROUP_ALL};

static const struct {
    const char* prefix;
    int group;
} PREFIXES[] = {{"H_", GROUP_FUNCTION},    {"W_", GROUP_HOMES},     {"B_", GROUP_PLANTS},
                {"LATERNE", GROUP_LIGHTS}, {"AMPEL", GROUP_LIGHTS}, {"S_", GROUP_SIGNS}};

static int group_of(const Assets* assets, int object) {
    const char* name = assets->objects.names[object];
    if (is_sight(object)) return GROUP_SIGHTS;
    for (size_t i = 0; i < sizeof PREFIXES / sizeof *PREFIXES; i++)
        if (_strnicmp(name, PREFIXES[i].prefix, strlen(PREFIXES[i].prefix)) == 0) return PREFIXES[i].group;
    return GROUP_OTHER;
}

void object_title(const Assets* assets, int object, wchar_t* out, size_t capacity) {
    format_path(out, capacity, L"%hs", object < 0 ? "" : assets->objects.names[object]);
    wchar_t* dot = wcsrchr(out, '.');
    if (dot) *dot = 0;
}

void palette_create(Palette* palette, HWND parent, HFONT font, int dpi, int first_id) {
    const DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP;
    palette->font = font;
    palette->item_height = MulDiv(56, dpi, 96);
    palette->group = CreateWindowExW(0, L"COMBOBOX", L"", style | CBS_DROPDOWNLIST | WS_VSCROLL, 0, 0, 10, 300, parent,
                                     (HMENU)(INT_PTR)first_id, NULL, NULL);
    palette->search = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", style | ES_AUTOHSCROLL, 0, 0, 10, 10, parent,
                                      (HMENU)(INT_PTR)(first_id + 1), NULL, NULL);
    palette->list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
                                    style | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_NOINTEGRALHEIGHT, 0, 0, 10,
                                    10, parent, (HMENU)(INT_PTR)(first_id + 2), NULL, NULL);
    SendMessageW(palette->group, WM_SETFONT, (WPARAM)font, TRUE);
    SendMessageW(palette->search, WM_SETFONT, (WPARAM)font, TRUE);
    SendMessageW(palette->list, LB_SETITEMHEIGHT, 0, palette->item_height);
    for (size_t i = 0; i < sizeof GROUPS / sizeof *GROUPS; i++)
        SendMessageW(palette->group, CB_ADDSTRING, 0, (LPARAM)GROUPS[i]);
    SendMessageW(palette->group, CB_SETCURSEL, 0, 0);
}

void palette_show(const Palette* palette, bool visible) {
    const int show = visible ? SW_SHOW : SW_HIDE;
    ShowWindow(palette->group, show);
    ShowWindow(palette->search, show);
    ShowWindow(palette->list, show);
}

void palette_find(Palette* palette, const wchar_t* search) {
    if (!search) SendMessageW(palette->group, CB_SETCURSEL, GROUP_SIGHTS, 0);
    SetWindowTextW(palette->search, search ? search : L"");
    palette_refill(palette);
}

static bool matches(const char* name, const char* search) {
    char upper[NAME_SIZE];
    strcpy(upper, name);
    _strupr(upper);
    if (*search && search[1] == '_') return strncmp(upper, search, strlen(search)) == 0; /* such as "H_" */
    return strstr(upper, search) != NULL;
}

void palette_refill(Palette* palette) {
    wchar_t text[NAME_SIZE];
    char search[NAME_SIZE * 3];
    int group = (int)SendMessageW(palette->group, CB_GETCURSEL, 0, 0);
    GetWindowTextW(palette->search, text, NAME_SIZE);
    snprintf(search, sizeof search, "%ls", text);
    _strupr(search);
    if (*search && group != GROUP_ALL) group = GROUP_CITY; /* nobody remembers which group something is in */
    SendMessageW(palette->list, WM_SETREDRAW, FALSE, 0);
    SendMessageW(palette->list, LB_RESETCONTENT, 0, 0);
    for (int i = 0; i < palette->assets->objects.count; i++) {
        const char* name = palette->assets->objects.names[i];
        const bool wanted = group == GROUP_ALL    ? true
                            : group == GROUP_CITY ? palette->assets->used_in_cities[i]
                            : group == GROUP_OTHER
                                ? palette->assets->used_in_cities[i] && group_of(palette->assets, i) == GROUP_OTHER
                                : group_of(palette->assets, i) == group;
        if (wanted && matches(name, search)) SendMessageW(palette->list, LB_ADDSTRING, 0, i);
    }
    SendMessageW(palette->list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(palette->list, NULL, TRUE);
}

int palette_selected(const Palette* palette) {
    const LRESULT item = SendMessageW(palette->list, LB_GETCURSEL, 0, 0);
    return item == LB_ERR ? NO_OBJECT : (int)SendMessageW(palette->list, LB_GETITEMDATA, (WPARAM)item, 0);
}

void palette_select(Palette* palette, int object) {
    const int count = (int)SendMessageW(palette->list, LB_GETCOUNT, 0, 0);
    int item = -1;
    for (int i = 0; object != NO_OBJECT && i < count; i++)
        if (SendMessageW(palette->list, LB_GETITEMDATA, (WPARAM)i, 0) == object) item = i;
    SendMessageW(palette->list, LB_SETCURSEL, (WPARAM)item, 0);
}

void palette_draw_item(const Palette* palette, const DRAWITEMSTRUCT* item) {
    const bool selected = item->itemState & ODS_SELECTED;
    FillRect(item->hDC, &item->rcItem, GetSysColorBrush(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW));
    if (item->itemID == (UINT)-1) return;
    const int object = (int)item->itemData, box = palette->item_height - 6;
    const Sprite* sprite = assets_sprite(palette->assets, object);
    if (sprite) {
        const double scale = min(1.0, min((double)box * 1.4 / sprite->width, (double)box / sprite->height));
        const int width = max(1, (int)(sprite->width * scale)), height = max(1, (int)(sprite->height * scale));
        HBITMAP bitmap = canvas_object_bitmap(sprite, width, height, false);
        HDC source = CreateCompatibleDC(item->hDC);
        HGDIOBJ old = SelectObject(source, bitmap);
        const BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        AlphaBlend(item->hDC, item->rcItem.left + 3 + (box * 7 / 5 - width) / 2, item->rcItem.top + 3 + (box - height) / 2,
                   width, height, source, 0, 0, width, height, blend);
        SelectObject(source, old);
        DeleteDC(source);
        DeleteObject(bitmap);
    }
    wchar_t title[NAME_SIZE];
    object_title(palette->assets, object, title, NAME_SIZE);
    RECT text = item->rcItem;
    text.left += box * 7 / 5 + 10;
    SetBkMode(item->hDC, TRANSPARENT);
    SetTextColor(item->hDC, GetSysColor(selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    HGDIOBJ old_font = SelectObject(item->hDC, palette->font);
    DrawTextW(item->hDC, title, -1, &text, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(item->hDC, old_font);
}
