#include "palette.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../messages.h"
#include "../theme.h"
#include "canvas.h"
#include "categories.h"
#include "composites.h"
#include "names.h"

static bool offered(const Palette* palette, int object) {
    return assets_placeable(palette->assets, object) && !composite_is_part(object);
}

static void add_subgroup(Palette* palette, const wchar_t* name, int count, int subgroup) {
    wchar_t text[80];
    format_path(text, 80, ED_SUB_COUNT, name, count);
    const LRESULT item = SendMessageW(palette->subgroup, CB_ADDSTRING, 0, (LPARAM)text);
    SendMessageW(palette->subgroup, CB_SETITEMDATA, (WPARAM)item, subgroup);
}

/* Offers the parts of the group, everything first. */
static void choose_group(Palette* palette, Group group) {
    int total = 0, *counts = calloc((size_t)SUBGROUP_COUNT, sizeof *counts);
    for (int i = 0; i < palette->assets->objects.count; i++) {
        if (!offered(palette, i) || (group != GROUP_ALL && group_of(palette->assets, i) != group)) continue;
        const int subgroup = subgroup_of(palette->assets, i);
        total++;
        if (subgroup >= 0) counts[subgroup]++;
    }
    SendMessageW(palette->group, CB_SETCURSEL, group, 0);
    SendMessageW(palette->subgroup, CB_RESETCONTENT, 0, 0);
    add_subgroup(palette, ED_SUB_ALL, total, -1);
    for (int i = 0; i < SUBGROUP_COUNT; i++)
        if (SUBGROUPS[i].group == group && counts[i] > 0) add_subgroup(palette, SUBGROUPS[i].name, counts[i], i);
    SendMessageW(palette->subgroup, CB_SETCURSEL, 0, 0);
    EnableWindow(palette->subgroup, SendMessageW(palette->subgroup, CB_GETCOUNT, 0, 0) > 1);
    free(counts);
}

void palette_group_chosen(Palette* palette) {
    choose_group(palette, (Group)SendMessageW(palette->group, CB_GETCURSEL, 0, 0));
    palette_subgroup_chosen(palette);
}

void palette_subgroup_chosen(Palette* palette) {
    SetWindowTextW(palette->search, L""); /* searching looks at everything */
    palette_refill(palette);
}

void palette_create(Palette* palette, HWND parent, HFONT font, int dpi, int first_id) {
    const DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP;
    palette->font = font;
    LOGFONTW small;
    GetObjectW(font, sizeof small, &small);
    small.lfHeight = small.lfHeight * 5 / 6;
    palette->small_font = CreateFontIndirectW(&small);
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
    for (int i = 0; i < GROUP_COUNT; i++) SendMessageW(palette->group, CB_ADDSTRING, 0, (LPARAM)GROUPS[i]);
    palette->subgroup = CreateWindowExW(0, L"COMBOBOX", L"", style | CBS_DROPDOWNLIST | WS_VSCROLL, 0, 0, 10, 300, parent,
                                        (HMENU)(INT_PTR)(first_id + 3), NULL, NULL);
    SendMessageW(palette->subgroup, WM_SETFONT, (WPARAM)font, TRUE);
    SendMessageW(palette->group, CB_SETCURSEL, 0, 0);
}

void palette_show(const Palette* palette, bool visible) {
    const int show = visible ? SW_SHOW : SW_HIDE;
    ShowWindow(palette->group, show);
    ShowWindow(palette->subgroup, show);
    ShowWindow(palette->search, show);
    ShowWindow(palette->list, show);
}

void palette_find(Palette* palette, const wchar_t* search) {
    if (!search) choose_group(palette, GROUP_SIGHTS);
    SetWindowTextW(palette->search, search ? search : L"");
    palette_refill(palette);
}

void palette_refill(Palette* palette) {
    wchar_t text[NAME_SIZE];
    int group = (int)SendMessageW(palette->group, CB_GETCURSEL, 0, 0);
    const LRESULT item = SendMessageW(palette->subgroup, CB_GETCURSEL, 0, 0);
    int subgroup = (int)SendMessageW(palette->subgroup, CB_GETITEMDATA, (WPARAM)item, 0);
    GetWindowTextW(palette->search, text, NAME_SIZE);
    if (*text) group = GROUP_ALL, subgroup = -1; /* nobody remembers which group something is in */
    SendMessageW(palette->list, WM_SETREDRAW, FALSE, 0);
    SendMessageW(palette->list, LB_RESETCONTENT, 0, 0);
    for (int i = 0; i < palette->assets->objects.count; i++) {
        const bool wanted = offered(palette, i) && (group == GROUP_ALL || (int)group_of(palette->assets, i) == group) &&
                            (subgroup < 0 || subgroup_of(palette->assets, i) == subgroup);
        if (wanted && object_matches(palette->assets, i, text)) SendMessageW(palette->list, LB_ADDSTRING, 0, i);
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

void palette_reveal(Palette* palette, int object) {
    palette_select(palette, object);
    if (palette_selected(palette) == object || !offered(palette, object)) return;
    choose_group(palette, group_of(palette->assets, object));
    palette_subgroup_chosen(palette);
    palette_select(palette, object);
}

void palette_draw_item(const Palette* palette, const DRAWITEMSTRUCT* item) {
    const bool selected = item->itemState & ODS_SELECTED;
    FillRect(item->hDC, &item->rcItem, theme_brush(selected ? THEME_CHOSEN : THEME_CARD));
    if (selected) {
        RECT mark = item->rcItem;
        mark.right = mark.left + max(3, palette->item_height / 18);
        FillRect(item->hDC, &mark, theme_brush(THEME_ACCENT));
    }
    if (item->itemID == (UINT)-1) return;
    const int object = (int)item->itemData, box = palette->item_height - 6;
    const Sprite* sprite = assets_picture(palette->assets, object);
    if (sprite) {
        const double scale = min(1.0, min((double)box * 1.4 / sprite->width, (double)box / sprite->height));
        const int width = max(1, (int)(sprite->width * scale)), height = max(1, (int)(sprite->height * scale));
        HBITMAP bitmap = canvas_object_bitmap(sprite, width, height, TINT_NONE);
        HDC source = CreateCompatibleDC(item->hDC);
        HGDIOBJ old = SelectObject(source, bitmap);
        const BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        AlphaBlend(item->hDC, item->rcItem.left + 3 + (box * 7 / 5 - width) / 2, item->rcItem.top + 3 + (box - height) / 2,
                   width, height, source, 0, 0, width, height, blend);
        SelectObject(source, old);
        DeleteDC(source);
        DeleteObject(bitmap);
    }
    /* the name in one or two lines, below it smaller the system name */
    wchar_t title[NAME_SIZE], name[NAME_SIZE];
    object_title(palette->assets, object, title, NAME_SIZE);
    object_system_name(palette->assets, object, name, NAME_SIZE);
    RECT text = item->rcItem, title_size, name_size;
    text.left += box * 7 / 5 + 10;
    title_size = name_size = text;
    SetBkMode(item->hDC, TRANSPARENT);
    HGDIOBJ old_font = SelectObject(item->hDC, palette->small_font);
    DrawTextW(item->hDC, name, -1, &name_size, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
    SelectObject(item->hDC, palette->font);
    DrawTextW(item->hDC, title, -1, &title_size, DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
    const int title_height = title_size.bottom - title_size.top, name_height = name_size.bottom - name_size.top;
    text.top += max(0, (item->rcItem.bottom - item->rcItem.top - title_height - name_height) / 2);
    SetTextColor(item->hDC, theme_colour(THEME_TEXT));
    DrawTextW(item->hDC, title, -1, &text, DT_WORDBREAK | DT_NOPREFIX);
    text.top += title_height;
    SelectObject(item->hDC, palette->small_font);
    SetTextColor(item->hDC, theme_colour(THEME_FAINT));
    DrawTextW(item->hDC, name, -1, &text, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(item->hDC, old_font);
}
