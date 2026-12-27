#include "settings_dialog.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../messages.h"
#include "backup.h"
#include "dialog.h"
#include "new_level.h"
#include "settings.h"

enum { ID_NAME = 10, ID_CITY, ID_TAKE, ID_VALUES = 100 /* + setting * MAX_VALUES + index */ };
enum { ROW = 26, EDIT_WIDTH = 46, SHARES_LOWEST = 95, SHARES_HIGHEST = 105 /* the originals have 100 to 102 */ };

static struct {
    HWND window, name, city, sum;
    HWND controls[SETTING_COUNT][MAX_VALUES];
    HFONT font;
    int dpi;
    Settings cities[CITY_COUNT];
    Document* document;
    const wchar_t* kit_dir;
    wchar_t path[PATH_CAP];
    char* text; /* of the file */
    bool done, saved;
} dialog;

static const wchar_t* const SINGLE_NAMES[SINGLE_SETTINGS] = {ED_SET_RENTS,  ED_SET_PATIENCE, ED_SET_PRICES,
                                                             ED_SET_INCOME, ED_SET_QUALITY,  ED_SET_COMFORT};
static const wchar_t* const SEASON_NAMES[SEASONS] = {ED_SPRING, ED_SUMMER, ED_AUTUMN, ED_WINTER};
static const wchar_t* const GROUP_NAMES[GROUPS_OF_CITIZENS] = {ED_KIDS,    ED_TEENS, ED_STUDENTS, ED_WORKERS,
                                                               ED_YUPPIES, ED_RICH,  ED_SENIORS,  ED_TOURISTS};
/* In the order of the icons in the city information. The comment in the files of the cities is wrong. */
static const wchar_t* const INGREDIENT_NAMES[INGREDIENTS] = {ED_VEGETABLES, ED_CHEESE, ED_MEAT,
                                                             ED_FISH,       ED_FRUIT,  ED_SPICES};

static HWND add(const wchar_t* class_name, const wchar_t* text, DWORD style, int x, int y, int width, int height, int id) {
    return dialog_add(dialog.window, class_name, text, style, (RECT){x, y, x + width, y + height}, id, dialog.font,
                      dialog.dpi);
}

static void add_label(const wchar_t* text, int x, int y, int width) { add(L"STATIC", text, 0, x, y + 4, width, 18, 0); }

/* A number and the range of the original cities. */
static void add_number(int setting, int index, int x, int y) {
    int lowest = dialog.cities[0].values[setting][index], highest = lowest;
    for (int i = 1; i < CITY_COUNT; i++) {
        lowest = min(lowest, dialog.cities[i].values[setting][index]);
        highest = max(highest, dialog.cities[i].values[setting][index]);
    }
    wchar_t range[40];
    format_path(range, 40, ED_REPORT_RANGE, lowest, highest);
    dialog.controls[setting][index] = add(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL | ES_RIGHT, x, y, EDIT_WIDTH, 22,
                                          ID_VALUES + setting * MAX_VALUES + index);
    SendMessageW(dialog.controls[setting][index], EM_LIMITTEXT, 3, 0);
    add_label(range, x + EDIT_WIDTH + 8, y, 74);
}

static void show_settings(const Settings* settings) {
    for (int i = 0; i < SETTING_COUNT; i++) {
        for (int k = 0; k < SETTING_RULES[i].count; k++) {
            wchar_t text[16];
            format_path(text, 16, L"%d", settings->values[i][k]);
            if (i == SETTING_TASTE)
                SendMessageW(dialog.controls[i][k], CB_SETCURSEL, (WPARAM)(1 - settings->values[i][k]), 0); /* likes first */
            else
                SetWindowTextW(dialog.controls[i][k], text);
        }
    }
}

static bool read_number(HWND control, int* value) {
    wchar_t text[16], *end;
    GetWindowTextW(control, text, 16);
    *value = (int)wcstol(text, &end, 10);
    return end != text && end[wcsspn(end, L" ")] == 0;
}

static int sum_of_shares(void) {
    int sum = 0, value;
    for (int i = 0; i < GROUPS_OF_CITIZENS; i++)
        if (dialog.controls[SETTING_CITIZENS][i] && read_number(dialog.controls[SETTING_CITIZENS][i], &value)) sum += value;
    return sum;
}

static bool complain(const wchar_t* text, HWND control) {
    MessageBoxW(dialog.window, text, ED_SETTINGS_TITLE, MB_OK | MB_ICONINFORMATION);
    SetFocus(control);
    SendMessageW(control, EM_SETSEL, 0, -1);
    return false;
}

static bool save(void) {
    Settings settings;
    wchar_t text[200];
    char name[TITLE_SIZE];
    memset(&settings, 0, sizeof settings);
    if (!level_name_read(dialog.name, name)) return complain(ED_NEW_BAD_NAME, dialog.name);
    for (int i = 0; i < SETTING_COUNT; i++) {
        const SettingRule* rule = &SETTING_RULES[i];
        for (int k = 0; k < rule->count; k++) {
            int* value = &settings.values[i][k];
            if (i == SETTING_TASTE) {
                *value = 1 - (int)SendMessageW(dialog.controls[i][k], CB_GETCURSEL, 0, 0);
            } else if (!read_number(dialog.controls[i][k], value) || *value < rule->lowest || *value > rule->highest) {
                format_path(text, 200, ED_SET_BAD_NUMBER, rule->lowest, rule->highest);
                return complain(text, dialog.controls[i][k]);
            }
        }
    }
    const int sum = sum_of_shares();
    if (sum < SHARES_LOWEST || sum > SHARES_HIGHEST) {
        format_path(text, 200, ED_SET_BAD_SUM, sum);
        return complain(text, dialog.controls[SETTING_CITIZENS][0]);
    }
    if (!backup_before_saving(dialog.window, dialog.kit_dir, dialog.document->id)) return false;
    char* changed = settings_write(dialog.text, &settings, name);
    const bool ok = write_file(dialog.path, changed, (uint32_t)strlen(changed));
    free(changed);
    if (!ok) return complain(ED_SET_WRITE_FAILED, dialog.name);
    strcpy(dialog.document->title, name);
    return true;
}

static LRESULT CALLBACK dialog_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_COMMAND: {
            const int id = LOWORD(wparam);
            if (id == IDOK) dialog.done = dialog.saved = save();
            if (id == IDCANCEL) dialog.done = true;
            if (id == ID_TAKE) {
                const LRESULT city = SendMessageW(dialog.city, CB_GETCURSEL, 0, 0);
                if (city >= 0 && city < CITY_COUNT) show_settings(&dialog.cities[city]);
            }
            if (HIWORD(wparam) == EN_CHANGE && dialog.sum) {
                wchar_t text[40];
                format_path(text, 40, ED_SET_SUM, sum_of_shares());
                SetWindowTextW(dialog.sum, text);
            }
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

static void add_controls(void) {
    const int first = 16, second = 312, third = 744, top = 88;
    add_label(ED_NEW_NAME, first, 14, 110);
    dialog.name = add(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, first + 116, 14, 150, 22, ID_NAME);
    SendMessageW(dialog.name, EM_LIMITTEXT, LEVEL_NAME_LENGTH, 0);
    add_label(ED_SET_TAKE_FROM, second, 14, 160);
    dialog.city = add(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, second + 164, 14, 150, 300, ID_CITY);
    add(L"BUTTON", ED_SET_TAKE, WS_TABSTOP, second + 324, 13, 96, 25, ID_TAKE);

    add_label(ED_SET_ECONOMY, first, top - 34, 280);
    add_label(ED_SET_ORIGINALS, first + 170, top - 34, 90);
    for (int i = 0; i < SINGLE_SETTINGS; i++) {
        add_label(SINGLE_NAMES[i], first, top + i * ROW, 112);
        add_number(i, 0, first + 116, top + i * ROW);
    }
    const int climate = top + (SINGLE_SETTINGS + 1) * ROW + 8;
    add_label(ED_SET_CLIMATE, first, climate - ROW, 280);
    for (int i = 0; i < SEASONS; i++) {
        add_label(SEASON_NAMES[i], first, climate + i * ROW, 112);
        add_number(SETTING_CLIMATE, i, first + 116, climate + i * ROW);
    }

    add_label(ED_SET_CITIZENS, second, top - 34, 114);
    add_label(ED_SET_SHARE, second + 118, top - 34, 130);
    add_label(ED_SET_VISITORS, second + 262, top - 34, 160);
    for (int i = 0; i < GROUPS_OF_CITIZENS; i++) {
        add_label(GROUP_NAMES[i], second, top + i * ROW, 100);
        add_number(SETTING_CITIZENS, i, second + 118, top + i * ROW);
    }
    for (int i = 0; i < GROUPS_OF_CITIZENS; i++) add_number(SETTING_VISITORS, i, second + 262, top + i * ROW);
    dialog.sum = add(L"STATIC", L"", 0, second + 118, top + GROUPS_OF_CITIZENS * ROW + 4, 130, 18, 0);

    add_label(ED_SET_TASTE, third, top - 34, 200);
    for (int i = 0; i < INGREDIENTS; i++) {
        add_label(INGREDIENT_NAMES[i], third, top + i * ROW, 66);
        HWND box = add(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST, third + 70, top + i * ROW, 118, 200,
                       ID_VALUES + SETTING_TASTE * MAX_VALUES + i);
        SendMessageW(box, CB_ADDSTRING, 0, (LPARAM)ED_SET_LIKES);
        SendMessageW(box, CB_ADDSTRING, 0, (LPARAM)ED_SET_NEUTRAL);
        SendMessageW(box, CB_ADDSTRING, 0, (LPARAM)ED_SET_DISLIKES);
        dialog.controls[SETTING_TASTE][i] = box;
    }
    add(L"STATIC", ED_SET_HINT, SS_NOPREFIX, second, top + 9 * ROW + 10, 376, 76, 0);
    add(L"BUTTON", ED_SET_SAVE, WS_TABSTOP | BS_DEFPUSHBUTTON, third - 36, 366, 108, 30, IDOK);
    add(L"BUTTON", ED_CANCEL, WS_TABSTOP, third + 80, 366, 108, 30, IDCANCEL);
}

static int city_index(const char* id) {
    for (int i = 0; i < CITY_COUNT; i++)
        if (strcmp(CITIES[i], id) == 0) return i;
    return 0;
}

bool settings_dialog(HWND owner, HFONT font, int dpi, const wchar_t* kit_dir, const wchar_t* game_dir, Document* document) {
    Buffer file;
    Settings settings;
    wchar_t name[TITLE_SIZE];
    memset(&dialog, 0, sizeof dialog);
    dialog.document = document;
    dialog.kit_dir = kit_dir;
    dialog.font = font;
    dialog.dpi = dpi;
    format_path(dialog.path, PATH_CAP, L"%ls\\levels\\%hs.txt", kit_dir, document->id);
    if (!settings_read_cities(game_dir, dialog.cities) || !read_file(dialog.path, &file)) {
        MessageBoxW(owner, ED_SET_READ_FAILED, ED_SETTINGS_TITLE, MB_OK | MB_ICONWARNING);
        return false;
    }
    dialog.text = (char*)file.data;
    const int base = city_index(document->base);
    if (!settings_read(dialog.text, &settings)) settings = dialog.cities[base];
    dialog.window = dialog_create(owner, L"Pizza2Settings", ED_SETTINGS_TITLE, dialog_proc, 950, 412, dpi);
    add_controls();
    fill_city_box(dialog.city, game_dir);
    SendMessageW(dialog.city, CB_SETCURSEL, (WPARAM)base, 0);
    MultiByteToWideChar(CP_UTF8, 0, document->title, -1, name, TITLE_SIZE);
    SetWindowTextW(dialog.name, name);
    show_settings(&settings);
    dialog_run(dialog.window, owner, dialog.name, &dialog.done);
    buffer_free(&file);
    return dialog.saved;
}
