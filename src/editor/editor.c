/* Map editor: window, menus and command line. */
#include <windows.h>

#include <commctrl.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../game_dir.h"
#include "../level.h"
#include "../messages.h"
#include "../theme.h"
#include "autosave.h"
#include "backup.h"
#include "canvas.h"
#include "categories.h"
#include "check.h"
#include "composites.h"
#include "document.h"
#include "names.h"
#include "network.h"
#include "new_level.h"
#include "palette.h"
#include "people.h"
#include "people_dialog.h"
#include "preview.h"
#include "report.h"
#include "settings.h"
#include "settings_dialog.h"
#include "versions_dialog.h"
#include "scene.h"

/* What the ground tool can do. The last one copies. */
static const struct {
    Surface surface;
    const wchar_t* name;
} SURFACES[] = {{SURFACE_PAVEMENT, ED_SURFACE_PAVEMENT},
                {SURFACE_ROAD, ED_SURFACE_ROAD},
                {SURFACE_GRASS, ED_SURFACE_GRASS},
                {SURFACE_PARK_PATH, ED_SURFACE_PARK_PATH},
                {SURFACE_OTHER, ED_SURFACE_COPY}};
enum { SURFACE_BUTTONS = sizeof SURFACES / sizeof *SURFACES, COPY = SURFACE_BUTTONS - 1 };

enum {
    ID_CANVAS = 10,
    ID_OVERVIEW,
    ID_STATUS,
    ID_GROUP,
    ID_SEARCH,
    ID_LIST,
    ID_SUBGROUP,
    ID_SEARCH_LABEL,
    ID_HELP,
    ID_PROBLEM_TITLE,
    ID_PROBLEMS,
    ID_CITY,
    ID_REPORT
};
enum { TIMER_AUTOSAVE = 2, AUTOSAVE_SECONDS = 120 };
enum { TIMER_CHECK = 1, CHECK_DELAY = 300 /* ms after the last change */ };
enum {
    CMD_NEW = 100,
    CMD_SAVE,
    CMD_SETTINGS,
    CMD_VERSIONS,
    CMD_PEOPLE,
    CMD_MODKIT,
    CMD_QUIT,
    CMD_UNDO,
    CMD_REDO,
    CMD_DELETE,
    CMD_ROTATE,
    CMD_PICK,
    CMD_SELECT_NONE,
    CMD_GROUND,
    CMD_OBJECTS,
    CMD_FLAT,
    CMD_LAYER,                           /* one per layer */
    CMD_TOOL = CMD_LAYER + LAYER_COUNT,  /* one per tool */
    CMD_SURFACE = CMD_TOOL + TOOL_COUNT, /* one per kind of ground */
    CMD_PAINT_LANES = CMD_SURFACE + SURFACE_BUTTONS,
    CMD_FILL,
    CMD_REPORT,
    CMD_ZOOM_IN,
    CMD_ZOOM_OUT,
    CMD_LEVEL = 1000 /* one per level */
};
enum { MAX_LEVELS = 200, PANEL_WIDTH = 260, PANEL_LINE = 3 };
#define MODKIT_EXE L"Pizza2-Modkit.exe"

static wchar_t kit_dir[PATH_CAP], config_path[PATH_CAP], game_dir[PATH_CAP];
static Assets assets;
static Scene scene;
static Document document;
static Canvas canvas;
static Palette palette;
static char levels[MAX_LEVELS][4];
static int level_count, dpi = 96;
static HWND window, overview, status, search_label, tool_buttons[TOOL_COUNT], help, problem_title, problem_list,
    surface_buttons[SURFACE_BUTTONS], city_box, report_button;
static Problem problems[MAX_PROBLEMS];
static int problem_count;
static HMENU menu, open_menu;
static HFONT font;

static int scaled(int value) { return MulDiv(value, dpi, 96); }

static void wide_title(wchar_t* out) { MultiByteToWideChar(CP_UTF8, 0, document.title, -1, out, TITLE_SIZE); }

static const wchar_t* const TOOL_NAMES[TOOL_COUNT] = {ED_TOOL_OBJECTS, ED_TOOL_FOOTPATHS, ED_TOOL_LANES, ED_TOOL_CROSSINGS,
                                                      ED_TOOL_GROUND};
static const wchar_t* const TOOL_HELP[TOOL_COUNT] = {L"", ED_HELP_FOOTPATHS, ED_HELP_LANES, ED_HELP_CROSSINGS,
                                                     ED_HELP_GROUND};

static void show_error(void) {
    MessageBoxW(window, log_text, ED_TITLE, MB_OK | MB_ICONWARNING);
    log_clear();
}

/* ---- status and title ---- */

static void update_title(void) {
    wchar_t title[TITLE_SIZE + 60], name[TITLE_SIZE];
    if (canvas.document) {
        wide_title(name);
        format_path(title, TITLE_SIZE + 60, L"%ls%ls (%hs) - " ED_TITLE, document_changed(&document) ? L"* " : L"", name,
                    document.id);
    } else {
        wcscpy(title, ED_TITLE);
    }
    SetWindowTextW(window, title);
}

/* Moving the mouse asks for the same text again and again, and showing it takes time. */
static void set_status(int part, const wchar_t* text) {
    static wchar_t shown[3][300];
    if (wcscmp(shown[part], text) == 0) return;
    wcscpy(shown[part], text);
    SendMessageW(status, SB_SETTEXTW, (WPARAM)part, (LPARAM)text);
}

static void update_status(void) {
    wchar_t text[300], name[NAME_SIZE];
    if (canvas.brush != NO_OBJECT) {
        object_title(&assets, canvas.brush, name, NAME_SIZE);
        format_path(text, 300, ED_HINT_PLACE, name);
    } else {
        wcscpy(text, canvas.tool == TOOL_OBJECTS     ? ED_HINT_SELECT
                     : canvas.tool == TOOL_CROSSINGS ? ED_HINT_CROSSING
                     : canvas.tool != TOOL_GROUND    ? ED_HINT_PATH
                     : canvas.ground.copying         ? ED_HINT_COPY
                                                     : ED_HINT_GROUND);
    }
    set_status(0, text);
    *text = 0;
    const int cell = scene.other_ground ? -1 : canvas_cell_under_mouse(&canvas);
    if (cell >= 0) {
        const int object = document.map.tiles[cell].object;
        wchar_t both[2 * NAME_SIZE + 4] = L"", system_name[NAME_SIZE];
        object_title(&assets, object, name, NAME_SIZE);
        object_system_name(&assets, object, system_name, NAME_SIZE);
        if (object != NO_OBJECT) format_path(both, 2 * NAME_SIZE + 4, ED_STATUS_OBJECT, name, system_name);
        format_path(text, 300, ED_STATUS_CELL, cell % document.map.columns, cell / document.map.columns,
                    canvas.brush != NO_OBJECT && object != NO_OBJECT ? ED_STATUS_OCCUPIED : both);
        const int overlapped = canvas_overlapped_cell(&canvas);
        if (overlapped >= 0 && (canvas.brush == NO_OBJECT || object == NO_OBJECT)) {
            object_title(&assets, document.map.tiles[overlapped].object, name, NAME_SIZE);
            format_path(text, 300, ED_STATUS_OVERLAP, name);
        }
    }
    set_status(1, text);
    *text = 0;
    const int selected = canvas_edits_paths(&canvas) ? canvas.path.selected_count : canvas.selected_count;
    int columns, rows;
    if (selected) format_path(text, 300, ED_STATUS_SELECTED, selected);
    if (canvas.document && ground_area_size(&canvas, &columns, &rows)) format_path(text, 300, ED_STATUS_SIZE, columns, rows);
    set_status(2, text);
}

static void update_checks(void) {
    CheckMenuItem(menu, CMD_GROUND, scene.show_ground ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(menu, CMD_FLAT, scene.flat ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(menu, CMD_OBJECTS, scene.show_objects ? MF_CHECKED : MF_UNCHECKED);
    for (int i = 0; i < LAYER_COUNT; i++)
        CheckMenuItem(menu, (UINT)(CMD_LAYER + i), canvas.layers[i] ? MF_CHECKED : MF_UNCHECKED);
}

static void layout(void);

static void update_tool(void) {
    const bool objects = canvas.tool == TOOL_OBJECTS;
    for (int i = 0; i < TOOL_COUNT; i++) {
        SendMessageW(tool_buttons[i], BM_SETCHECK, i == (int)canvas.tool ? BST_CHECKED : BST_UNCHECKED, 0);
        CheckMenuItem(menu, (UINT)(CMD_TOOL + i), i == (int)canvas.tool ? MF_CHECKED : MF_UNCHECKED);
    }
    palette_show(&palette, objects);
    ShowWindow(search_label, objects ? SW_SHOW : SW_HIDE);
    ShowWindow(help, objects ? SW_HIDE : SW_SHOW);
    const bool ground = canvas.tool == TOOL_GROUND;
    SetWindowTextW(help, ground && canvas.ground.copying ? ED_HELP_COPY : TOOL_HELP[canvas.tool]);
    for (int i = 0; i < SURFACE_BUTTONS; i++) {
        const bool used =
            i == COPY ? canvas.ground.copying : !canvas.ground.copying && canvas.ground.surface == SURFACES[i].surface;
        ShowWindow(surface_buttons[i], ground ? SW_SHOW : SW_HIDE);
        SendMessageW(surface_buttons[i], BM_SETCHECK, used ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    ShowWindow(city_box, ground && canvas.ground.copying ? SW_SHOW : SW_HIDE);
    layout();
    update_checks();
    update_status();
}

/* ---- problems ---- */

/* Names of the kinds of buildings, and what finds them in the list of objects. */
static const struct {
    const wchar_t *name, *search;
} KIND_TEXTS[KIND_COUNT] = {
    [KIND_HOME] = {ED_KIND_HOME, L"W_"},
    [KIND_HOTEL] = {ED_KIND_HOTEL, L"H_HOTEL"},
    [KIND_CITY_HALL] = {ED_KIND_CITY_HALL, L"H_STADTVER"},
    [KIND_PRISON] = {ED_KIND_PRISON, L"H_KNAST"},
    [KIND_STATION] = {ED_KIND_STATION, L"H_BAHNHOF"},
    [KIND_STADIUM] = {ED_KIND_STADIUM, L"H_STADION"},
    [KIND_SHOP] = {ED_KIND_SHOP, L"H_KAUFHAUS"},
    [KIND_SCHOOL] = {ED_KIND_SCHOOL, L"H_SCHULE"},
    [KIND_UNIVERSITY] = {ED_KIND_UNIVERSITY, L"H_UNI"},
    [KIND_OFFICE] = {ED_KIND_OFFICE, L"H_BUERO"},
    [KIND_FACTORY] = {ED_KIND_FACTORY, L"H_FABRIK"},
    [KIND_BANK] = {ED_KIND_BANK, L"H_BANK"},
    [KIND_CINEMA] = {ED_KIND_CINEMA, L"H_KINO"},
    [KIND_PUB] = {ED_KIND_PUB, L"H_KNEIPE"},
    [KIND_OPERA] = {ED_KIND_OPERA, L"H_OPER"},
    [KIND_RESTAURANT] = {ED_KIND_RESTAURANT, L"H_LEERPIZZ"},
    [KIND_SUPPLIER] = {ED_KIND_SUPPLIER, L"H_LIEFERANT"},
    [KIND_STOREHOUSE] = {ED_KIND_STOREHOUSE, L"H_LAGERLE"},
    [KIND_SIGHT] = {ED_KIND_SIGHT, NULL},
    [KIND_CHURCH] = {ED_KIND_CHURCH, L"H_KIRCHE"},
    [KIND_PARK] = {ED_KIND_PARK, L"H_PAVILLON"},
    [KIND_PLAYGROUND] = {ED_KIND_PLAYGROUND, L"KLETTERHAUS"},
    [KIND_SUBWAY] = {ED_KIND_SUBWAY, L"H_UBAHN"},
};

static void describe_problem(const Problem* problem, wchar_t* text, size_t capacity) {
    wchar_t name[NAME_SIZE];
    const bool lanes = problem->network == CAR_LANES;
    switch (problem->kind) {
        case PROBLEM_FEW_LANES:
            format_path(text, capacity, ED_PROBLEM_FEW_LANES, problem->value);
            break;
        case PROBLEM_MISSING:
            format_path(text, capacity, ED_PROBLEM_MISSING, KIND_TEXTS[problem->value].name);
            break;
        case PROBLEM_TOO_FEW:
            if (building_wanted(problem->value) == 1)
                format_path(text, capacity, ED_PROBLEM_MISSING, KIND_TEXTS[problem->value].name);
            else
                format_path(text, capacity, ED_PROBLEM_TOO_FEW,
                            problem->value == KIND_HOME ? ED_KIND_HOMES : KIND_TEXTS[problem->value].name, problem->amount,
                            building_wanted(problem->value));
            break;
        case PROBLEM_NO_CROSSING:
            format_path(text, capacity, ED_PROBLEM_NO_CROSSING, problem->value);
            break;
        case PROBLEM_NO_FOOTPATH:
            object_title(&assets, problem->value, name, NAME_SIZE);
            format_path(text, capacity, ED_PROBLEM_NO_FOOTPATH, name);
            break;
        case PROBLEM_DEAD_END:
            wcscpy(text, lanes ? ED_PROBLEM_DEAD_END : ED_PROBLEM_LONELY);
            break;
        case PROBLEM_TRAP:
            wcscpy(text, ED_PROBLEM_TRAP);
            break;
        case PROBLEM_OVERLAP:
            object_title(&assets, problem->value, name, NAME_SIZE);
            format_path(text, capacity, ED_PROBLEM_OVERLAP, name);
            break;
        case PROBLEM_SEPARATE_PART:
            format_path(text, capacity, lanes ? ED_PROBLEM_SEPARATE_LANE : ED_PROBLEM_SEPARATE_PATH, problem->value);
            break;
    }
}

/* Each row of the list knows its problem. Headings have -1. */
static void add_problem_row(const wchar_t* text, int index) {
    const LRESULT row = SendMessageW(problem_list, LB_ADDSTRING, 0, (LPARAM)text);
    SendMessageW(problem_list, LB_SETITEMDATA, (WPARAM)row, index);
}

static void find_problems(void) {
    wchar_t text[120], row[130];
    int severe = 0;
    KillTimer(window, TIMER_CHECK);
    problem_count = canvas.document ? check_map(&document.map, &assets, problems) : 0;
    while (severe < problem_count && problem_is_severe(&problems[severe])) severe++;
    SendMessageW(problem_list, WM_SETREDRAW, FALSE, 0);
    SendMessageW(problem_list, LB_RESETCONTENT, 0, 0);
    for (int i = 0; i < problem_count; i++) {
        if (i == 0 && severe > 0) add_problem_row(ED_PROBLEMS_REQUIRED, -1);
        if (i == severe) add_problem_row(ED_PROBLEMS_OPTIONAL, -1);
        describe_problem(&problems[i], text, 120);
        format_path(row, 130, L"   %ls", text);
        add_problem_row(row, i);
    }
    SendMessageW(problem_list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(problem_list, NULL, TRUE);
    format_path(text, 120, problem_count ? ED_PROBLEMS : ED_PROBLEMS_NONE, severe, problem_count - severe);
    SetWindowTextW(problem_title, text);
    report_update(canvas.document ? &document.map : NULL, problems, problem_count);
}

/* Lists everything that makes the game crash or hang. Returns false if there is nothing. */
static bool describe_severe_problems(wchar_t* text, size_t capacity) {
    enum { MOST = 16 };
    wchar_t line[120];
    size_t length = 0;
    *text = 0;
    find_problems();
    for (int i = 0; i < problem_count && problem_is_severe(&problems[i]); i++) {
        describe_problem(&problems[i], line, 120);
        if (i == MOST) wcscpy(line, L"...");
        if (length + wcslen(line) + 2 > capacity) break;
        length += (size_t)swprintf(text + length, capacity - length, L"%ls\n", line);
        if (i == MOST) break;
    }
    return length > 0;
}

/* Shows buildings of this kind in the list of objects. */
static void offer_kind(int kind) {
    canvas_set_tool(&canvas, TOOL_OBJECTS);
    update_tool();
    palette_find(&palette, KIND_TEXTS[kind].search);
}

static void open_report(void) {
    static UsualRange usual;
    static bool known;
    if (!known) known = measure_cities(&assets, game_dir, &usual);
    if (!known) {
        MessageBoxW(window, ED_NO_ASSETS, ED_TITLE, MB_OK | MB_ICONWARNING);
        return;
    }
    report_open(window, font, dpi, &usual);
    report_update(canvas.document ? &document.map : NULL, problems, problem_count);
}

static void show_problem(int index) {
    if (index < 0 || index >= problem_count) return;
    if (problems[index].kind == PROBLEM_MISSING || problems[index].kind == PROBLEM_TOO_FEW) { /* offers what is missing */
        offer_kind(problems[index].value);
        return;
    }
    if (problems[index].cell < 0) return;
    const int network = problems[index].network;
    canvas_set_tool(&canvas, network == FOOTPATHS ? TOOL_FOOTPATHS : network == CAR_LANES ? TOOL_LANES : TOOL_OBJECTS);
    update_tool();
    canvas_show_cell(&canvas, problems[index].cell);
}

/* ---- levels ---- */

static void list_levels(void) {
    wchar_t pattern[PATH_CAP];
    WIN32_FIND_DATAW found;
    level_count = 0;
    while (DeleteMenu(open_menu, 0, MF_BYPOSITION)) {
    }
    format_path(pattern, PATH_CAP, L"%ls\\levels\\*.txt", kit_dir);
    HANDLE search = FindFirstFileW(pattern, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (wcslen(found.cFileName) != 7 || level_count == MAX_LEVELS) continue; /* abc.txt */
            wchar_t path[PATH_CAP], label[TITLE_SIZE + 10], name[TITLE_SIZE] = L"";
            char title[TITLE_SIZE];
            Buffer file;
            snprintf(levels[level_count], 4, "%.3ls", found.cFileName);
            _strlwr(levels[level_count]);
            format_path(path, PATH_CAP, L"%ls\\levels\\%ls", kit_dir, found.cFileName);
            if (!read_file(path, &file)) continue;
            if (level_read_field((const char*)file.data, "NAME", title, sizeof title))
                MultiByteToWideChar(CP_UTF8, 0, title, -1, name, TITLE_SIZE);
            buffer_free(&file);
            format_path(label, TITLE_SIZE + 10, L"%ls (%hs)", name, levels[level_count]);
            AppendMenuW(open_menu, MF_STRING, (UINT_PTR)(CMD_LEVEL + level_count), label);
            level_count++;
        } while (FindNextFileW(search, &found));
        FindClose(search);
    }
    if (level_count == 0) AppendMenuW(open_menu, MF_STRING | MF_GRAYED, 0, L"-");
}

/* `keep_previous`: the files as they are now stay as an earlier version. */
static bool save_level(bool keep_previous) {
    wchar_t text[80];
    if (!canvas.document) return true;
    if (!check_enough_lanes(&document.map, &document.map.networks[CAR_LANES])) {
        const Network dense = network_with_all_nodes(&document.map, &document.map.networks[CAR_LANES]);
        if (dense.count > document.map.networks[CAR_LANES].count) {
            document_apply_network(&document, CAR_LANES, dense);
            path_reset(&canvas);
            canvas_refresh(&canvas);
        } else {
            free(dense.nodes);
        }
    }
    if (keep_previous && !backup_before_saving(window, kit_dir, document.id)) return false;
    Buffer preview;
    if (!preview_encode(&scene, &document.map, &assets, &preview)) return false;
    const bool saved = document_save(&document, &assets, kit_dir, &preview);
    buffer_free(&preview);
    if (!saved) {
        show_error();
        return false;
    }
    autosave_remove(kit_dir, document.id);
    update_title();
    format_path(text, 80, ED_STATUS_SAVED, document.id);
    set_status(0, text);
    return true;
}

static void save_and_warn(void) {
    wchar_t problem[1000], text[1400];
    if (!canvas.document || !save_level(true) || !describe_severe_problems(problem, 1000)) return;
    format_path(text, 1400, ED_SAVED_SEVERE, problem);
    MessageBoxW(window, text, ED_TITLE, MB_OK | MB_ICONWARNING);
}

/* Returns false if the user wants to go on editing. */
static bool may_discard(void) {
    wchar_t text[TITLE_SIZE + 80], name[TITLE_SIZE];
    if (!canvas.document) return true;
    if (!document_changed(&document)) {
        autosave_remove(kit_dir, document.id);
        return true;
    }
    wide_title(name);
    format_path(text, TITLE_SIZE + 80, ED_ASK_SAVE, name);
    const int answer = MessageBoxW(window, text, ED_TITLE, MB_YESNOCANCEL | MB_ICONQUESTION);
    if (answer == IDNO) autosave_remove(kit_dir, document.id);
    return answer == IDNO || (answer == IDYES && save_level(true));
}

/* Offers what a crash left. */
static void recover_changes(void) {
    wchar_t text[400], name[TITLE_SIZE];
    SYSTEMTIME time;
    if (!autosave_found(kit_dir, document.id, &time)) return;
    MultiByteToWideChar(CP_UTF8, 0, document.title, -1, name, TITLE_SIZE);
    format_path(text, 400, ED_RECOVER, name, time.wDay, time.wMonth, time.wYear, time.wHour, time.wMinute);
    if (MessageBoxW(window, text, ED_TITLE, MB_YESNO | MB_ICONQUESTION) != IDYES)
        autosave_remove(kit_dir, document.id);
    else if (!autosave_recover(&document, &assets, kit_dir))
        MessageBoxW(window, ED_RECOVER_FAILED, ED_TITLE, MB_OK | MB_ICONWARNING);
}

static void protect_changes(void) {
    if (canvas.document && canvas.drag == DRAG_NONE && !autosave_write(&document, &assets, kit_dir))
        set_status(0, ED_AUTOSAVE_FAILED);
}

static void open_level(const char* id) {
    wchar_t wide_id[4];
    HCURSOR cursor = SetCursor(LoadCursor(NULL, IDC_WAIT));
    if (canvas.document) {
        ground_close(&canvas);
        document_close(&document);
    }
    canvas.document = NULL;
    log_clear();
    if (document_open(&document, &assets, kit_dir, game_dir, id, scene.ground)) {
        recover_changes();
        canvas.document = &document;
        format_path(wide_id, 4, L"%hs", id);
        WritePrivateProfileStringW(SETTINGS_SECTION, L"editor_level", wide_id, config_path);
    }
    canvas_document_opened(&canvas);
    SetCursor(cursor);
    InvalidateRect(canvas.window, NULL, FALSE);
    InvalidateRect(overview, NULL, FALSE);
    palette_select(&palette, NO_OBJECT);
    find_problems();
    update_title();
    update_status();
    if (!canvas.document) show_error();
}

static void choose_version(void) {
    char id[4];
    if (!canvas.document || !may_discard()) return;
    strcpy(id, document.id);
    const bool restored = versions_dialog(window, font, dpi, kit_dir, id);
    if (restored || document_changed(&document)) open_level(id); /* the second: the changes were given up */
    if (restored) list_levels();
}

static void edit_settings(void) {
    if (!canvas.document || !settings_dialog(window, font, dpi, kit_dir, game_dir, &document)) return;
    update_title();
    list_levels(); /* the name may be another one */
}

static void new_level(void) {
    char id[4];
    bool empty = false;
    if (!may_discard() || !new_level_dialog(window, font, dpi, kit_dir, game_dir, id, &empty)) return;
    open_level(id);
    if (empty && canvas.document) {
        document_clear(&document);
        ground_fill(&canvas, SURFACE_PAVEMENT);
    }
    save_level(false);         /* from now on the level has a map of its own */
    if (empty) open_level(id); /* nothing to take back */
    list_levels();
    edit_settings(); /* starts with those of the base city */
}

static void start_modkit(void) {
    wchar_t path[PATH_CAP], problem[1000], text[1400];
    if (!save_level(true)) return;
    if (canvas.document && describe_severe_problems(problem, 1000)) {
        format_path(text, 1400, ED_SEVERE, problem);
        if (MessageBoxW(window, text, ED_TITLE, MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES) return;
    }
    if (show_running(MODKIT_CLASS)) return;
    format_path(path, PATH_CAP, L"%ls\\" MODKIT_EXE, kit_dir);
    ShellExecuteW(window, L"open", path, NULL, kit_dir, SW_SHOWNORMAL);
}

/* ---- overview ---- */

static Scaled small_scene;

static LRESULT CALLBACK overview_proc(HWND handle, UINT message, WPARAM wparam, LPARAM lparam) {
    RECT client;
    GetClientRect(handle, &client);
    switch (message) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT paint;
            HDC dc = BeginPaint(handle, &paint);
            if (canvas.document) {
                if (client.right > 0 && client.bottom > 0 &&
                    scaled_update(&small_scene, &scene, client.right, client.bottom, NULL))
                    BitBlt(dc, 0, 0, client.right, client.bottom, small_scene.dc, 0, 0, SRCCOPY);
                const RECT visible = canvas_visible_area(&canvas);
                HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
                HPEN pen = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
                HGDIOBJ old_pen = SelectObject(dc, pen);
                Rectangle(dc, visible.left * client.right / GROUND_WIDTH, visible.top * client.bottom / GROUND_HEIGHT,
                          visible.right * client.right / GROUND_WIDTH, visible.bottom * client.bottom / GROUND_HEIGHT);
                SelectObject(dc, old_pen);
                SelectObject(dc, old_brush);
                DeleteObject(pen);
            } else {
                FillRect(dc, &client, GetSysColorBrush(COLOR_APPWORKSPACE));
            }
            EndPaint(handle, &paint);
            return 0;
        }
        case WM_LBUTTONDOWN:
        case WM_MOUSEMOVE:
            if (canvas.document && (wparam & MK_LBUTTON) && client.right > 0 && client.bottom > 0)
                canvas_center(&canvas, (double)(short)LOWORD(lparam) * GROUND_WIDTH / client.right,
                              (double)(short)HIWORD(lparam) * GROUND_HEIGHT / client.bottom);
            return 0;
    }
    return DefWindowProcW(handle, message, wparam, lparam);
}

/* ---- window ---- */

static void layout(void) {
    RECT client, bar;
    GetClientRect(window, &client);
    SendMessageW(status, WM_SIZE, 0, 0);
    GetWindowRect(status, &bar);
    const int height = client.bottom - (bar.bottom - bar.top), panel = scaled(PANEL_WIDTH), gap = scaled(6);
    const int x = client.right - panel + gap, width = panel - 2 * gap, row = scaled(26), map_height = width / 2;
    const int parts[] = {client.right - scaled(520), client.right - scaled(120), -1};
    SendMessageW(status, SB_SETPARTS, 3, (LPARAM)parts);
    MoveWindow(canvas.window, 0, 0, client.right - panel - scaled(PANEL_LINE), height, TRUE);
    InvalidateRect(window, &(RECT){client.right - panel - scaled(PANEL_LINE), 0, client.right, height}, TRUE);
    MoveWindow(overview, x, gap, width, map_height, TRUE);
    int y = map_height + 2 * gap;
    const int button_width = (width - gap) / 2;
    for (int i = 0; i < TOOL_COUNT; i++)
        MoveWindow(tool_buttons[i], x + i % 2 * (button_width + gap), y + i / 2 * (row + scaled(2)), button_width, row,
                   TRUE);
    y += (TOOL_COUNT + 1) / 2 * (row + scaled(2)) + gap;
    int help_top = y;
    if (canvas.tool == TOOL_GROUND) {
        for (int i = 0; i < SURFACE_BUTTONS; i++)
            MoveWindow(surface_buttons[i], x + i % 2 * (button_width + gap), y + i / 2 * (row + scaled(2)), button_width,
                       row, TRUE);
        MoveWindow(city_box, x + button_width + gap, y + SURFACE_BUTTONS / 2 * (row + scaled(2)), button_width, scaled(300),
                   TRUE);
        help_top += (SURFACE_BUTTONS + 1) / 2 * (row + scaled(2)) + gap;
    }
    const int problem_height = max(scaled(110), height / 4), problem_top = height - problem_height - gap;
    MoveWindow(problem_list, x, problem_top, width, problem_height, TRUE);
    const int report_width = scaled(76);
    MoveWindow(problem_title, x, problem_top - row + scaled(3), width - report_width - gap, row - scaled(4), TRUE);
    MoveWindow(report_button, x + width - report_width, problem_top - row, report_width, row - scaled(3), TRUE);
    MoveWindow(help, x, help_top, width, max(10, problem_top - row - help_top), TRUE);
    MoveWindow(palette.group, x, y, width, scaled(300), TRUE);
    y += row + scaled(2);
    MoveWindow(palette.subgroup, x, y, width, scaled(300), TRUE);
    y += row + gap;
    MoveWindow(search_label, x, y + scaled(3), scaled(56), row, TRUE);
    MoveWindow(palette.search, x + scaled(58), y, width - scaled(58), row - scaled(2), TRUE);
    y += row + gap;
    MoveWindow(palette.list, x, y, width, max(10, problem_top - row - y), TRUE);
}

static void redraw_scene(void) {
    if (canvas.document) scene_draw(&scene, &document.map, &assets, NULL);
    InvalidateRect(canvas.window, NULL, FALSE);
    InvalidateRect(overview, NULL, FALSE);
    update_checks();
}

static void on_canvas(int code) {
    if (code == CANVAS_CHANGED) {
        InvalidateRect(overview, NULL, FALSE);
        update_title();
        SetTimer(window, TIMER_CHECK, CHECK_DELAY, NULL);
    } else if (code == CANVAS_VIEW_MOVED) {
        InvalidateRect(overview, NULL, FALSE);
    } else if (code == CANVAS_BRUSH_CHANGED) {
        palette_select(&palette, canvas.brush);
    }
    update_status();
}

static void zoom_by(int steps) {
    RECT client;
    GetClientRect(canvas.window, &client);
    if (canvas.document) canvas_zoom(&canvas, steps, (POINT){client.right / 2, client.bottom / 2});
}

/* Copies from the city chosen in the list. The first entry is the level itself. */
static void start_copying(void) {
    const int city = (int)SendMessageW(city_box, CB_GETCURSEL, 0, 0) - 1;
    if (!ground_use_copying(&canvas, city < 0 ? NULL : CITIES[city]))
        MessageBoxW(window, ED_NO_GROUND, ED_TITLE, MB_ICONWARNING);
}

static void on_surface(int index) {
    if (!ground_prepare(&canvas)) {
        if (canvas.document) MessageBoxW(window, ED_NO_GROUND, ED_TITLE, MB_ICONWARNING);
    } else if (index == COPY) {
        start_copying();
    } else if (ground_has_surface(&canvas, SURFACES[index].surface)) {
        ground_use_surface(&canvas, SURFACES[index].surface);
    } else {
        MessageBoxW(window, ED_NO_SURFACE, ED_TITLE, MB_ICONINFORMATION);
    }
    update_tool();
    SetFocus(canvas.window);
}

static void on_command(int id, int code) {
    if (id >= CMD_SURFACE && id < CMD_SURFACE + SURFACE_BUTTONS) {
        on_surface(id - CMD_SURFACE);
        return;
    }
    if (id >= CMD_LEVEL && id < CMD_LEVEL + level_count) {
        if (may_discard()) open_level(levels[id - CMD_LEVEL]);
        return;
    }
    if (id >= CMD_LAYER && id < CMD_LAYER + LAYER_COUNT) {
        canvas.layers[id - CMD_LAYER] = !canvas.layers[id - CMD_LAYER];
        InvalidateRect(canvas.window, NULL, FALSE);
        update_checks();
        return;
    }
    if (id >= CMD_TOOL && id < CMD_TOOL + TOOL_COUNT) {
        canvas_set_tool(&canvas, (Tool)(id - CMD_TOOL));
        update_tool();
        SetFocus(canvas.window); /* so that keys work */
        return;
    }
    switch (id) {
        case ID_REPORT:
        case CMD_REPORT:
            open_report();
            break;
        case ID_PROBLEMS:
            if (code == LBN_SELCHANGE) {
                const LRESULT row = SendMessageW(problem_list, LB_GETCURSEL, 0, 0);
                show_problem((int)SendMessageW(problem_list, LB_GETITEMDATA, (WPARAM)row, 0));
            }
            break;
        case ID_CANVAS:
            on_canvas(code);
            break;
        case ID_GROUP:
            if (code == CBN_SELCHANGE) palette_group_chosen(&palette);
            break;
        case ID_SUBGROUP:
            if (code == CBN_SELCHANGE) palette_subgroup_chosen(&palette);
            break;
        case ID_SEARCH:
            if (code == EN_CHANGE) palette_refill(&palette);
            break;
        case ID_LIST:
            if (code == LBN_SELCHANGE && canvas.document) canvas_set_brush(&canvas, palette_selected(&palette));
            break;
        case CMD_NEW:
            new_level();
            break;
        case CMD_PEOPLE:
            if (canvas.document) people_dialog(window, font, dpi, kit_dir, game_dir, &document);
            break;
        case CMD_VERSIONS:
            choose_version();
            break;
        case CMD_SETTINGS:
            edit_settings();
            break;
        case CMD_SAVE:
            save_and_warn();
            break;
        case CMD_MODKIT:
            start_modkit();
            break;
        case CMD_QUIT:
            SendMessageW(window, WM_CLOSE, 0, 0);
            break;
        case CMD_UNDO:
            canvas_undo(&canvas);
            break;
        case CMD_REDO:
            canvas_redo(&canvas);
            break;
        case CMD_DELETE:
            canvas_delete_selection(&canvas);
            break;
        case CMD_ROTATE:
            canvas_rotate(&canvas);
            break;
        case CMD_PICK:
            if (canvas_pick(&canvas)) {
                update_tool();
                palette_reveal(&palette, canvas.brush);
                SetFocus(canvas.window);
            } else {
                MessageBeep(MB_OK);
            }
            break;
        case CMD_SELECT_NONE:
            canvas_cancel(&canvas);
            break;
        case CMD_GROUND:
            scene.show_ground = !scene.show_ground;
            redraw_scene();
            break;
        case CMD_OBJECTS:
            scene.show_objects = !scene.show_objects;
            redraw_scene();
            break;
        case ID_CITY:
            if (code == CBN_SELCHANGE) on_surface(COPY);
            break;
        case CMD_PAINT_LANES:
            if (canvas.document) ground_paint_lanes(&canvas);
            break;
        case CMD_FILL:
            if (canvas.document && MessageBoxW(window, ED_ASK_FILL, ED_TITLE, MB_YESNO | MB_ICONQUESTION) == IDYES)
                ground_fill(&canvas, SURFACE_PAVEMENT);
            break;
        case CMD_FLAT:
            canvas_toggle_flat(&canvas);
            update_checks();
            break;
        case CMD_ZOOM_IN:
            zoom_by(1);
            break;
        case CMD_ZOOM_OUT:
            zoom_by(-1);
            break;
    }
}

static LRESULT CALLBACK window_proc(HWND handle, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_COMMAND:
            on_command(LOWORD(wparam), HIWORD(wparam));
            return 0;
        case WM_SIZE:
            if (status) layout();
            return 0;
        case WM_REPORT_SHOW:
            if (!canvas.document) return 0;
            if (wparam == REPORT_KIND)
                offer_kind((int)lparam);
            else
                show_problem((int)lparam);
            return 0;
        case WM_TIMER:
            if (wparam == TIMER_CHECK) find_problems();
            if (wparam == TIMER_AUTOSAVE) protect_changes();
            return 0;
        case WM_CTLCOLORSTATIC: {
            const bool severe = problem_count > 0 && problem_is_severe(&problems[0]);
            const ThemeColour colour = (HWND)lparam != problem_title ? THEME_TEXT
                                       : severe                      ? THEME_BAD
                                       : problem_count > 0           ? THEME_TEXT
                                                                     : THEME_GOOD;
            return theme_label((HDC)wparam, colour, THEME_BACK);
        }
        case WM_PAINT: { /* a line between the map and the panel */
            PAINTSTRUCT paint;
            RECT line;
            HDC dc = BeginPaint(handle, &paint);
            GetClientRect(handle, &line);
            line.right -= scaled(PANEL_WIDTH);
            line.left = line.right - scaled(PANEL_LINE);
            FillRect(dc, &line, theme_brush(THEME_ACCENT));
            EndPaint(handle, &paint);
            return 0;
        }
        case WM_DRAWITEM:
            palette_draw_item(&palette, (const DRAWITEMSTRUCT*)lparam);
            return TRUE;
        case WM_MOUSEWHEEL: /* reaches the window when the list or nothing has the focus */
            return SendMessageW(palette.list, message, wparam, lparam);
        case WM_QUERYENDSESSION: /* Windows shuts down */
            protect_changes();
            return TRUE;
        case WM_CLOSE:
            if (may_discard()) DestroyWindow(handle);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(handle, message, wparam, lparam);
}

static void create_menu(void) {
    static const struct {
        int id;
        const wchar_t* text;
    } edit[] = {{CMD_UNDO, ED_MENU_UNDO},
                {CMD_REDO, ED_MENU_REDO},
                {0, NULL},
                {CMD_DELETE, ED_MENU_DELETE},
                {CMD_ROTATE, ED_MENU_ROTATE},
                {CMD_PICK, ED_MENU_PICK},
                {CMD_SELECT_NONE, ED_MENU_SELECT_NONE},
                {0, NULL},
                {CMD_PAINT_LANES, ED_MENU_PAINT_LANES},
                {CMD_FILL, ED_MENU_FILL}},
      view[] = {{CMD_REPORT, ED_MENU_REPORT},
                {0, NULL},
                {CMD_GROUND, ED_MENU_GROUND},
                {CMD_OBJECTS, ED_MENU_OBJECTS},
                {CMD_FLAT, ED_MENU_FLAT},
                {CMD_LAYER + LAYER_FOOTPATHS, ED_MENU_FOOTPATHS},
                {CMD_LAYER + LAYER_LANES, ED_MENU_LANES},
                {CMD_LAYER + LAYER_CROSSINGS, ED_MENU_CROSSINGS},
                {CMD_LAYER + LAYER_GRID, ED_MENU_GRID},
                {0, NULL},
                {CMD_ZOOM_IN, ED_MENU_ZOOM_IN},
                {CMD_ZOOM_OUT, ED_MENU_ZOOM_OUT}};
    menu = CreateMenu();
    HMENU tool_menu = CreatePopupMenu();
    for (int i = 0; i < TOOL_COUNT; i++) {
        wchar_t text[40];
        format_path(text, 40, L"%ls\tF%d", TOOL_NAMES[i], i + 1);
        AppendMenuW(tool_menu, MF_STRING, (UINT_PTR)(CMD_TOOL + i), text);
    }
    open_menu = CreatePopupMenu();
    HMENU file_menu = CreatePopupMenu(), edit_menu = CreatePopupMenu(), view_menu = CreatePopupMenu();
    AppendMenuW(file_menu, MF_STRING, CMD_NEW, ED_MENU_NEW);
    AppendMenuW(file_menu, MF_POPUP, (UINT_PTR)open_menu, ED_MENU_OPEN);
    AppendMenuW(file_menu, MF_STRING, CMD_SETTINGS, ED_MENU_SETTINGS);
    AppendMenuW(file_menu, MF_STRING, CMD_PEOPLE, ED_MENU_PEOPLE);
    AppendMenuW(file_menu, MF_STRING, CMD_SAVE, ED_MENU_SAVE);
    AppendMenuW(file_menu, MF_STRING, CMD_VERSIONS, ED_MENU_VERSIONS);
    AppendMenuW(file_menu, MF_STRING, CMD_MODKIT, ED_MENU_MODKIT);
    AppendMenuW(file_menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(file_menu, MF_STRING, CMD_QUIT, ED_MENU_QUIT);
    for (size_t i = 0; i < sizeof edit / sizeof *edit; i++)
        AppendMenuW(edit_menu, edit[i].text ? MF_STRING : MF_SEPARATOR, (UINT_PTR)edit[i].id, edit[i].text);
    for (size_t i = 0; i < sizeof view / sizeof *view; i++)
        AppendMenuW(view_menu, view[i].text ? MF_STRING : MF_SEPARATOR, (UINT_PTR)view[i].id, view[i].text);
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)file_menu, ED_MENU_FILE);
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)edit_menu, ED_MENU_EDIT);
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)tool_menu, ED_MENU_TOOL);
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)view_menu, ED_MENU_VIEW);
}

static void create_window(HINSTANCE instance) {
    WNDCLASSW info;
    memset(&info, 0, sizeof info);
    info.hInstance = instance;
    info.hCursor = LoadCursor(NULL, IDC_ARROW);
    info.lpfnWndProc = overview_proc;
    info.lpszClassName = L"Pizza2Overview";
    RegisterClassW(&info);
    info.lpfnWndProc = window_proc;
    info.lpszClassName = EDITOR_CLASS;
    info.hbrBackground = theme_brush(THEME_BACK);
    info.hIcon = theme_icon(GetSystemMetrics(SM_CXICON));
    RegisterClassW(&info);
    canvas_register(instance);

    HDC screen = GetDC(NULL);
    dpi = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(NULL, screen);
    font = CreateFontW(-scaled(14), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    create_menu();
    window = CreateWindowExW(0, info.lpszClassName, ED_TITLE, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT,
                             CW_USEDEFAULT, scaled(1280), scaled(800), NULL, menu, instance, NULL);
    canvas_create(&canvas, window, ID_CANVAS);
    overview = CreateWindowExW(WS_EX_CLIENTEDGE, L"Pizza2Overview", L"", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, window,
                               (HMENU)(INT_PTR)ID_OVERVIEW, instance, NULL);
    palette_create(&palette, window, font, dpi, ID_GROUP);
    search_label = CreateWindowExW(0, L"STATIC", ED_SEARCH, WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, window,
                                   (HMENU)(INT_PTR)ID_SEARCH_LABEL, instance, NULL);
    SendMessageW(search_label, WM_SETFONT, (WPARAM)font, TRUE);
    for (int i = 0; i < TOOL_COUNT; i++) {
        tool_buttons[i] = CreateWindowExW(0, L"BUTTON", TOOL_NAMES[i], WS_CHILD | WS_VISIBLE | BS_RADIOBUTTON | BS_PUSHLIKE,
                                          0, 0, 10, 10, window, (HMENU)(INT_PTR)(CMD_TOOL + i), instance, NULL);
        SendMessageW(tool_buttons[i], WM_SETFONT, (WPARAM)font, TRUE);
        theme_button(tool_buttons[i], false, THEME_BACK);
    }
    for (int i = 0; i < SURFACE_BUTTONS; i++) {
        surface_buttons[i] = CreateWindowExW(0, L"BUTTON", SURFACES[i].name, WS_CHILD | BS_RADIOBUTTON | BS_PUSHLIKE, 0, 0,
                                             10, 10, window, (HMENU)(INT_PTR)(CMD_SURFACE + i), instance, NULL);
        SendMessageW(surface_buttons[i], WM_SETFONT, (WPARAM)font, TRUE);
        theme_button(surface_buttons[i], false, THEME_BACK);
    }
    city_box = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL, 0, 0, 10, 300, window,
                               (HMENU)(INT_PTR)ID_CITY, instance, NULL);
    SendMessageW(city_box, WM_SETFONT, (WPARAM)font, TRUE);
    fill_city_box(city_box, game_dir);
    SendMessageW(city_box, CB_INSERTSTRING, 0, (LPARAM)ED_COPY_HERE);
    SendMessageW(city_box, CB_SETCURSEL, 0, 0);
    help = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | SS_NOPREFIX, 0, 0, 10, 10, window, (HMENU)(INT_PTR)ID_HELP,
                           instance, NULL);
    problem_title = CreateWindowExW(0, L"STATIC", ED_PROBLEMS_NONE, WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, window,
                                    (HMENU)(INT_PTR)ID_PROBLEM_TITLE, instance, NULL);
    problem_list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
                                   WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 0, 0, 10, 10,
                                   window, (HMENU)(INT_PTR)ID_PROBLEMS, instance, NULL);
    SendMessageW(help, WM_SETFONT, (WPARAM)font, TRUE);
    report_button = CreateWindowExW(0, L"BUTTON", ED_REPORT_BUTTON, WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, window,
                                    (HMENU)(INT_PTR)ID_REPORT, instance, NULL);
    SendMessageW(report_button, WM_SETFONT, (WPARAM)font, TRUE);
    theme_button(report_button, false, THEME_BACK);
    SendMessageW(problem_title, WM_SETFONT, (WPARAM)font, TRUE);
    SendMessageW(problem_list, WM_SETFONT, (WPARAM)font, TRUE);
    status = CreateWindowExW(0, STATUSCLASSNAMEW, L"", WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0, 0, 0, window,
                             (HMENU)(INT_PTR)ID_STATUS, instance, NULL);
    layout();
}

/* Single keys work unless the user is typing in the search field. */
static HACCEL create_accelerators(bool typing) {
    static ACCEL keys[] = {{FCONTROL | FVIRTKEY, 'N', CMD_NEW},
                           {FCONTROL | FVIRTKEY, 'S', CMD_SAVE},
                           {FVIRTKEY, VK_ESCAPE, CMD_SELECT_NONE},
                           {FVIRTKEY, VK_F1, CMD_TOOL + TOOL_OBJECTS},
                           {FVIRTKEY, VK_F2, CMD_TOOL + TOOL_FOOTPATHS},
                           {FVIRTKEY, VK_F3, CMD_TOOL + TOOL_LANES},
                           {FVIRTKEY, VK_F4, CMD_TOOL + TOOL_CROSSINGS},
                           {FVIRTKEY, VK_F5, CMD_TOOL + TOOL_GROUND},
                           {FVIRTKEY, VK_F8, CMD_REPORT},
                           {FVIRTKEY, VK_F9, CMD_SETTINGS},
                           {FCONTROL | FVIRTKEY, 'Z', CMD_UNDO},
                           {FCONTROL | FVIRTKEY, 'Y', CMD_REDO},
                           {FVIRTKEY, VK_DELETE, CMD_DELETE},
                           {FVIRTKEY, 'R', CMD_ROTATE},
                           {FVIRTKEY, 'P', CMD_PICK},
                           {FVIRTKEY, 'G', CMD_FLAT},
                           {FVIRTKEY, '1', CMD_GROUND},
                           {FVIRTKEY, '2', CMD_OBJECTS},
                           {FVIRTKEY, '3', CMD_LAYER + LAYER_FOOTPATHS},
                           {FVIRTKEY, '4', CMD_LAYER + LAYER_LANES},
                           {FVIRTKEY, '5', CMD_LAYER + LAYER_CROSSINGS},
                           {FVIRTKEY, '6', CMD_LAYER + LAYER_GRID},
                           {FVIRTKEY, VK_ADD, CMD_ZOOM_IN},
                           {FVIRTKEY, VK_OEM_PLUS, CMD_ZOOM_IN},
                           {FVIRTKEY, VK_SUBTRACT, CMD_ZOOM_OUT},
                           {FVIRTKEY, VK_OEM_MINUS, CMD_ZOOM_OUT}};
    return CreateAcceleratorTableW(keys, typing ? 10 : (int)(sizeof keys / sizeof *keys));
}

static int run_window(HINSTANCE instance, int show) {
    wchar_t last[8];
    create_window(instance);
    if (!assets_open(&assets, game_dir) || !scene_create(&scene)) {
        MessageBoxW(window, ED_NO_ASSETS, ED_TITLE, MB_OK | MB_ICONERROR);
        return 1;
    }
    palette.assets = &assets;
    canvas.assets = &assets;
    canvas.scene = &scene;
    canvas.game_dir = game_dir;
    canvas.ground.surface = SURFACE_PAVEMENT;
    canvas.ground.start = canvas.ground.end = -1;
    palette_group_chosen(&palette);
    list_levels();
    update_checks();
    update_tool();
    ShowWindow(window, show);
    GetPrivateProfileStringW(SETTINGS_SECTION, L"editor_level", L"", last, 8, config_path);
    int start = level_count > 0 ? 0 : -1;
    for (int i = 0; i < level_count; i++) {
        wchar_t id[4];
        format_path(id, 4, L"%hs", levels[i]);
        if (wcscmp(id, last) == 0) start = i;
    }
    if (start >= 0)
        open_level(levels[start]);
    else
        PostMessageW(window, WM_COMMAND, CMD_NEW, 0);

    SetTimer(window, TIMER_AUTOSAVE,
             1000 * GetPrivateProfileIntW(SETTINGS_SECTION, L"editor_autosave_seconds", AUTOSAVE_SECONDS, config_path),
             NULL);
    HACCEL all_keys = create_accelerators(false), typing_keys = create_accelerators(true);
    MSG message;
    while (GetMessageW(&message, NULL, 0, 0) > 0) {
        if (!report_is_active() &&
            TranslateAcceleratorW(window, GetFocus() == palette.search ? typing_keys : all_keys, &message))
            continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (canvas.document) {
        ground_close(&canvas);
        document_close(&document);
    }
    scene_destroy(&scene);
    assets_close(&assets);
    return 0;
}

/* ---- command line, used by the tests: --check=GAME_DIR reads, writes and reads all city maps again ---- */

static bool same_network(const Network* a, const Network* b) {
    return a->count == b->count && memcmp(a->nodes, b->nodes, (size_t)a->count * sizeof(Node)) == 0;
}

/* Changes the networks of a city step by step and takes everything back. */
static bool check_editing(Map* map) {
    Document edited;
    memset(&edited, 0, sizeof edited);
    edited.map = *map;
    bool ok = true;
    for (int kind = 0; kind < NETWORK_COUNT; kind++) {
        const Network original = network_copy(&map->networks[kind]);
        int from = 0, to = -1, middle = -1;
        for (; from < original.count && middle < 0; from++) { /* a link with cells between its ends */
            for (int k = 0; k < MAX_LINKS && middle < 0; k++) {
                to = original.nodes[from].links[k];
                if (to < 0) continue;
                const int a = original.nodes[from].cell, b = original.nodes[to].cell;
                if (a / map->columns == b / map->columns && abs(a - b) > 1) middle = (a + b) / 2;
            }
        }
        from--;
        Network network = network_copy(&original);
        const int added = network_add(map, &network, kind, middle);
        ok = ok && added == original.count && network_linked(&network, from, added) && network_linked(&network, added, to) &&
             !network_linked(&network, from, to) && network_linked(&network, to, added) == (kind == FOOTPATHS);
        document_apply_network(&edited, kind, network);
        ok = ok && check_map(&edited.map, &assets, problems) == 0;

        network = network_copy(&edited.map.networks[kind]);
        network_dissolve(map, &network, kind, added);
        ok = ok && network.count == original.count && network_linked(&network, from, to);
        document_apply_network(&edited, kind, network);

        network = network_copy(&edited.map.networks[kind]);
        network.count = 0; /* neither cars nor people have a place now */
        document_apply_network(&edited, kind, network);
        ok = ok && check_map(&edited.map, &assets, problems) > 0 && problem_is_severe(&problems[0]);
        while (document_undo(&edited)) {
        }
        ok = ok && same_network(&edited.map.networks[kind], &original);
        free(original.nodes);
    }
    /* an empty map lacks everything that is needed */
    Map bare = edited.map;
    bare.tiles = malloc((size_t)bare.columns * bare.rows * sizeof *bare.tiles);
    for (int cell = 0; cell < bare.columns * bare.rows; cell++) bare.tiles[cell] = (Tile){NO_OBJECT, false};
    ok = ok && check_map(&bare, &assets, problems) >= KIND_COUNT && problem_is_severe(&problems[REQUIRED_KINDS - 1]) &&
         !problem_is_severe(&problems[REQUIRED_KINDS]);
    /* two empty restaurants, first in each other and then apart */
    const int middle_cell = bare.rows / 2 * bare.columns + bare.columns / 2;
    int count;
    bare.tiles[middle_cell].object = bare.tiles[middle_cell + 1].object = 2124;
    count = check_map(&bare, &assets, problems);
    ok = ok && problems[count - 1].kind == PROBLEM_OVERLAP && problems[count - 2].kind != PROBLEM_OVERLAP;
    bare.tiles[middle_cell + 1].object = NO_OBJECT;
    bare.tiles[middle_cell + 3].object = 2124;
    count = check_map(&bare, &assets, problems);
    ok = ok && problems[count - 1].kind != PROBLEM_OVERLAP;
    free(bare.tiles);
    *map = edited.map; /* the networks may have moved */
    memset(&edited.map, 0, sizeof edited.map);
    document_close(&edited);
    return ok;
}

/* Lanes and paths of the original cities must not run through the footprints of buildings. */
static bool check_footprints(const Map* map) {
    enum { DIVISIONS = 4 }; /* parts of a cell in each direction */
    const int width = map->columns * DIVISIONS, height = map->rows * DIVISIONS;
    bool* covered = calloc((size_t)width * height, sizeof *covered);
    int buildings = 0, points = 0, inside = 0;
    for (int cell = 0; cell < map->columns * map->rows; cell++) {
        const int object = map->tiles[cell].object;
        const Sprite* sprite = object == NO_OBJECT ? NULL : assets_sprite(&assets, object);
        if (!sprite || assets_class(&assets, object) != CLASS_BUILDING) continue;
        buildings++;
        for (int y = 0; y < height; y++) {
            const double row = (y + 0.5) / DIVISIONS - 0.5 - cell / map->columns;
            if (row < sprite->footprint.row_min || row > sprite->footprint.row_max) continue;
            for (int x = 0; x < width; x++) {
                const double column = (x + 0.5) / DIVISIONS - 0.5 - cell % map->columns;
                if (column > sprite->footprint.column_min && column < sprite->footprint.column_max)
                    covered[y * width + x] = true;
            }
        }
    }
    for (int kind = 0; kind < NETWORK_COUNT; kind++) {
        const Network* network = &map->networks[kind];
        for (int i = 0; i < network->count; i++)
            for (int k = 0; k < MAX_LINKS; k++) {
                if (network->nodes[i].links[k] < 0) continue;
                const int from = network->nodes[i].cell, to = network->nodes[network->nodes[i].links[k]].cell;
                const int columns = to % map->columns - from % map->columns, rows = to / map->columns - from / map->columns;
                const int steps = max(1, max(abs(columns), abs(rows)));
                for (int step = 0; step < steps; step++, points++) {
                    const int x = (from % map->columns + columns * step / steps) * DIVISIONS + DIVISIONS / 2;
                    const int y = (from / map->columns + rows * step / steps) * DIVISIONS + DIVISIONS / 2;
                    inside += covered[y * width + x];
                }
            }
    }
    free(covered);
    return buildings > 50 && inside * 100 < points;
}

/* Paints ground, saves it, and takes everything back. The colours must survive exactly. */
static bool check_ground(const char* city) {
    GroundSource source;
    if (!source_open(&source, &assets, game_dir, city)) return false;
    const Map* map = &source.map;
    const size_t cells = (size_t)map->columns * map->rows, pixels = GROUND_WIDTH * GROUND_HEIGHT;
    uint32_t *picture = malloc(pixels * sizeof *picture), *decoded = malloc(pixels * sizeof *decoded);
    uint8_t* surfaces = malloc(cells);
    bool *marked = calloc(cells, sizeof *marked), *lanes = calloc(cells, sizeof *lanes);
    memcpy(picture, source.pixels, pixels * sizeof *picture);
    memcpy(surfaces, source.surfaces, cells);

    /* most lanes run on roads */
    int on_lanes = 0, on_roads = 0;
    network_mark_cells(map, CAR_LANES, lanes);
    for (int i = 0; i < source.cell_count; i++) {
        const int cell = source.cells[i];
        if (!lanes[cell] || surfaces[cell] == SURFACE_CROSSING) continue;
        on_lanes++;
        on_roads += surfaces[cell] == SURFACE_ROAD;
    }
    bool ok = on_lanes > 100 && on_roads * 10 > on_lanes * 9;

    const int middle = map->rows / 2 * map->columns + map->columns / 2;
    for (int row = -6; row <= 6; row++)
        for (int column = -6; column <= 6; column++) marked[middle + row * map->columns + column] = true;
    GroundEdit edit;
    ground_edit_begin(&edit, map, picture, surfaces);
    ground_paint(&edit, &source, marked, SURFACE_PAVEMENT);
    memset(marked, false, cells * sizeof *marked);
    for (int row = -6; row <= 6; row++) marked[middle + row * map->columns] = marked[middle + row * map->columns + 1] = true;
    ground_paint(&edit, &source, marked, SURFACE_ROAD);
    GroundChange change = ground_edit_end(&edit);
    ok = ok && surfaces[middle] == SURFACE_ROAD && surfaces[middle + 3] == SURFACE_PAVEMENT && change.count > 0;
    Buffer file;
    ok = ok && ground_encode(picture, &file);
    if (ok) {
        ok = ground_decode(&file, decoded) && memcmp(decoded, picture, pixels * sizeof *picture) == 0;
        buffer_free(&file);
    }
    ground_change_swap(&change, picture, surfaces);
    ok =
        ok && memcmp(picture, source.pixels, pixels * sizeof *picture) == 0 && memcmp(surfaces, source.surfaces, cells) == 0;
    ground_change_free(&change);
    free(picture);
    free(decoded);
    free(surfaces);
    free(marked);
    free(lanes);
    source_close(&source);
    return ok;
}

/* The small map must look like the original one. */
static bool check_preview(const char* city) {
    GroundSource source;
    Pak archive;
    Buffer original = {NULL, 0}, own = {NULL, 0};
    char name[32];
    snprintf(name, sizeof name, "sprites\\maps\\%s.spr", city);
    if (!pak_open(&archive, game_dir, L"main.pak")) return false;
    bool ok = pak_read_named(&archive, name, &original);
    pak_close(&archive);
    if (ok && (ok = source_open(&source, &assets, game_dir, city))) {
        memcpy(scene.ground, source.pixels, GROUND_WIDTH * GROUND_HEIGHT * sizeof *scene.ground);
        ok = preview_encode(&scene, &source.map, &assets, &own);
        source_close(&source);
    }
    const double difference = ok ? preview_difference(&original, &own) : -1;
    buffer_free(&original);
    buffer_free(&own);
    return difference >= 0 && difference < 20;
}

/* Every part of a building has to be found from its main object, and the other way round. */
static bool check_composites(const Map* map) {
    int loose = 0;
    for (int cell = 0; cell < map->columns * map->rows; cell++) {
        int cells[MAX_PARTS], again[MAX_PARTS];
        Part parts[MAX_PARTS];
        const int count = map->tiles[cell].object == NO_OBJECT ? 0 : composite_cells(map, cell, cells);
        for (int i = 0; i < count; i++)
            if (composite_cells(map, cells[i], again) != count || again[0] != cells[0]) return false;
        if (count > 0 && composite_is_part(map->tiles[cells[0]].object)) return false; /* its main object is missing */
        if (count > 0 && cells[0] == cell) loose += composite_parts(map->tiles[cell].object, parts) - count;
    }
    return loose <= 1; /* the prison in Rio lacks a part */
}

static bool put_text(const wchar_t* dir, const wchar_t* extension, const char* text) {
    wchar_t path[PATH_CAP];
    format_path(path, PATH_CAP, L"%ls\\levels\\z00.%ls", dir, extension);
    return write_file(path, text, (uint32_t)strlen(text));
}

static bool has_text(const wchar_t* dir, const wchar_t* extension, const char* text) {
    wchar_t path[PATH_CAP];
    Buffer file;
    format_path(path, PATH_CAP, L"%ls\\levels\\z00.%ls", dir, extension);
    if (!text) return !file_exists(path);
    if (!read_file(path, &file)) return false;
    const bool same = strcmp((const char*)file.data, text) == 0;
    buffer_free(&file);
    return same;
}

/* 20 versions of today, two of each day before. */
static bool check_kept_versions(void) {
    static wchar_t stamps[60][STAMP_SIZE];
    const SYSTEMTIME now = {.wYear = 2026, .wMonth = 3, .wDay = 5, .wHour = 23};
    int kept = 0;
    for (int i = 0; i < 20; i++) format_path(stamps[i], STAMP_SIZE, L"2026-03-05 %02d.00.00", 22 - i);
    for (int i = 0; i < 40; i++) {
        const int day = 4 - i / 2; /* of March, then of February */
        format_path(stamps[20 + i], STAMP_SIZE, L"2026-%02d-%02d %02d.00.00", day > 0 ? 3 : 2, day > 0 ? day : day + 28,
                    20 - i % 2);
    }
    for (int i = 0; i < 60; i++) kept += backup_is_kept(stamps, i, &now);
    return kept == 10 + 13 && backup_is_kept(stamps, 20, &now) && !backup_is_kept(stamps, 21, &now);
}

/* Earlier versions, in a folder of its own. */
static bool check_backups(const wchar_t* dir) {
    static wchar_t stamps[MAX_BACKUPS][STAMP_SIZE];
    bool ok = put_text(dir, L"txt", "one") && put_text(dir, L"iso", "map") && backup_create(dir, "z00") &&
              backup_create(dir, "z00") && backup_list(dir, "z00", stamps) == 1; /* nothing changed */
    ok = ok && put_text(dir, L"txt", "two") && put_text(dir, L"tga", "ground") && backup_create(dir, "z00") &&
         backup_list(dir, "z00", stamps) == 2 && put_text(dir, L"txt", "three");
    ok = ok && backup_restore(dir, "z00", stamps[1]) && has_text(dir, L"txt", "one") && has_text(dir, L"iso", "map") &&
         has_text(dir, L"tga", NULL) && backup_list(dir, "z00", stamps) == 3; /* the third is what was there before */
    ok = ok && backup_restore(dir, "z00", stamps[0]) && has_text(dir, L"txt", "three") && has_text(dir, L"tga", "ground");
    for (int i = 0; ok && i < 15; i++) {
        char text[8];
        snprintf(text, sizeof text, "%d", i);
        ok = put_text(dir, L"txt", text) && backup_create(dir, "z00");
    }
    return ok && backup_list(dir, "z00", stamps) == 10;
}

/* What is written while editing has to bring back the map and the ground. */
static bool check_autosave(const wchar_t* dir) {
    Document edited;
    Buffer before, after;
    SYSTEMTIME time;
    if (!document_create(dir, game_dir, "ber", "z01", "Test") ||
        !document_open(&edited, &assets, dir, game_dir, "z01", scene.ground))
        return false;
    bool ok = autosave_write(&edited, &assets, dir) && !autosave_found(dir, "z01", &time); /* nothing to protect */
    Change change = {.cell = 5000, .after = {2124, false}};
    document_apply(&edited, &change, 1);
    edited.own_ground = true;
    scene.ground[1234] = 0xff123456;
    ok = ok && autosave_write(&edited, &assets, dir) && autosave_found(dir, "z01", &time) &&
         map_save(&edited.map, &assets.objects, &before);
    document_close(&edited);
    ok = ok && document_open(&edited, &assets, dir, game_dir, "z01", scene.ground) && scene.ground[1234] != 0xff123456 &&
         autosave_recover(&edited, &assets, dir) && document_changed(&edited) && scene.ground[1234] == 0xff123456 &&
         map_save(&edited.map, &assets.objects, &after) && after.size == before.size &&
         memcmp(after.data, before.data, after.size) == 0;
    autosave_remove(dir, "z01");
    return ok && !autosave_found(dir, "z01", &time) && !backup_exists(dir, "z01");
}

/* Names of all cities can be used, and changed ones come back from the file. */
static bool check_people(const wchar_t* dir) {
    People city, other, read;
    int start, length;
    bool ok = true;
    for (int i = 0; ok && i < CITY_COUNT; i++) {
        ok = people_read_city(game_dir, CITIES[i], &city);
        for (int k = 0; ok && k < NAME_LISTS; k++) ok = people_check(city.lists[k], &start, &length) == NAMES_GOOD;
        if (ok) people_free(&city);
    }
    ok = ok && people_check(L"\r\n  \r\n", &start, &length) == NAMES_EMPTY &&
         people_check(L"Anna\r\n Friederike\r\n", &start, &length) == NAME_TOO_LONG && start == 7 && length == 10 &&
         people_check(L"\u017bak", &start, &length) == NAME_BAD_LETTER &&
         people_check(L"[NAME]", &start, &length) == NAME_BAD_LETTER;
    if (!ok || !people_read_city(game_dir, "ber", &city) || !people_read_city(game_dir, "rom", &other)) return false;
    wcscpy(other.lists[FAMILY_NAMES], L"\n  J\u00e4ger \n\nDe Luca");
    ok = people_save(dir, "z02", &other, &city) && people_read(dir, game_dir, "z02", "ber", &read);
    if (ok) {
        ok = wcscmp(read.lists[FAMILY_NAMES], L"J\u00e4ger\r\nDe Luca\r\n") == 0 &&
             wcscmp(read.lists[MALE_NAMES], other.lists[MALE_NAMES]) == 0 && people_count(read.lists[FAMILY_NAMES]) == 2;
        people_free(&read);
    }
    wchar_t path[PATH_CAP];
    format_path(path, PATH_CAP, L"%ls\\levels\\z02.nam", dir);
    ok = ok && file_exists(path) && people_save(dir, "z02", &city, &city) && !file_exists(path);
    people_free(&city);
    people_free(&other);
    return ok;
}

static void remove_folder(const wchar_t* path) {
    wchar_t pattern[PATH_CAP], child[PATH_CAP];
    WIN32_FIND_DATAW found;
    format_path(pattern, PATH_CAP, L"%ls\\*", path);
    HANDLE search = FindFirstFileW(pattern, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(found.cFileName, L".") == 0 || wcscmp(found.cFileName, L"..") == 0) continue;
            format_path(child, PATH_CAP, L"%ls\\%ls", path, found.cFileName);
            if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                remove_folder(child);
            else
                DeleteFileW(child);
        } while (FindNextFileW(search, &found));
        FindClose(search);
    }
    RemoveDirectoryW(path);
}

static bool check_versions(void) {
    wchar_t temp[PATH_CAP], dir[PATH_CAP], levels_dir[PATH_CAP];
    GetTempPathW(PATH_CAP, temp);
    format_path(dir, PATH_CAP, L"%lspizza2-check-%lu", temp, GetCurrentProcessId());
    format_path(levels_dir, PATH_CAP, L"%ls\\levels", dir);
    if (!CreateDirectoryW(dir, NULL) || !CreateDirectoryW(levels_dir, NULL)) return false;
    const bool ok = check_kept_versions() && check_backups(dir) && check_autosave(dir) && check_people(dir);
    remove_folder(dir); /* made just now */
    return ok;
}

static int count_matches(const wchar_t* search) {
    int count = 0;
    for (int i = 0; i < assets.objects.count; i++)
        count += assets_placeable(&assets, i) && object_matches(&assets, i, search);
    return count;
}

/* Everything on offer has a German name, and both names can be searched for. */
static bool check_names(void) {
    for (int i = 0; i < assets.objects.count; i++)
        if (assets_placeable(&assets, i) && !object_has_title(&assets, i)) return false;
    return count_matches(L"b\u00fcrohaus") == 4 && count_matches(L"H_BUERO") == 4 && count_matches(L"buero") == 4 &&
           count_matches(L"ecke  ITALIEN") == 4 && count_matches(L"") == count_matches(L" ") && count_matches(L"ofen") == 0;
}

/* Everything on offer belongs somewhere, and no part of a group is empty. */
static bool check_categories(void) {
    bool ok = true, *used = calloc((size_t)SUBGROUP_COUNT, sizeof *used);
    for (int i = 0; i < assets.objects.count; i++) {
        if (!assets_placeable(&assets, i)) continue;
        const int subgroup = subgroup_of(&assets, i);
        if (subgroup >= 0) used[subgroup] = true;
        ok = ok && (subgroup >= 0 || group_of(&assets, i) == GROUP_SIGHTS);
    }
    for (int i = 0; i < SUBGROUP_COUNT; i++) ok = ok && used[i];
    free(used);
    return ok;
}

/* Chooses every category in the window: the parts have to add up to the whole group. Then looks up some objects. */
static bool check_palette(void) {
    for (int group = 0; group < GROUP_COUNT; group++) {
        SendMessageW(palette.group, CB_SETCURSEL, (WPARAM)group, 0);
        palette_group_chosen(&palette);
        const LRESULT all = SendMessageW(palette.list, LB_GETCOUNT, 0, 0);
        const LRESULT parts = SendMessageW(palette.subgroup, CB_GETCOUNT, 0, 0);
        LRESULT sum = 0;
        for (LRESULT i = 1; i < parts; i++) {
            SendMessageW(palette.subgroup, CB_SETCURSEL, (WPARAM)i, 0);
            palette_subgroup_chosen(&palette);
            sum += SendMessageW(palette.list, LB_GETCOUNT, 0, 0);
        }
        if (all < 1 || (parts > 1 && sum != all)) return false;
    }
    for (int i = 0; i < assets.objects.count; i += 5) {
        if (!assets_placeable(&assets, i) || composite_is_part(i)) continue;
        palette_reveal(&palette, i);
        if (palette_selected(&palette) != i) return false;
    }
    return true;
}

/* Writing other settings has to change these and nothing else. */
static bool check_settings(void) {
    static Settings cities[CITY_COUNT];
    Pak archive;
    Buffer file;
    Settings read;
    char name[TITLE_SIZE];
    if (!settings_read_cities(game_dir, cities) || !pak_open(&archive, game_dir, L"main.pak")) return false;
    bool ok = pak_read_named(&archive, "daten\\ber.ini", &file);
    pak_close(&archive);
    if (!ok) return false;
    const char* original = (const char*)file.data;
    for (int i = 0; ok && i < CITY_COUNT; i++) {
        for (int k = 0; k < SETTING_COUNT; k++)
            for (int v = 0; v < SETTING_RULES[k].count; v++)
                ok = ok && cities[i].values[k][v] >= SETTING_RULES[k].lowest &&
                     cities[i].values[k][v] <= SETTING_RULES[k].highest;
        char* other = settings_write(original, &cities[i], "Test");
        ok = ok && settings_read(other, &read) && memcmp(&read, &cities[i], sizeof read) == 0 &&
             level_read_field(other, "NAME", name, sizeof name) && strcmp(name, "Test") == 0;
        char* back = settings_write(other, &cities[0], "Berlin");
        char* unchanged = settings_write(original, &cities[0], NULL);
        ok = ok && strcmp(back, unchanged) == 0;
        free(other);
        free(back);
        free(unchanged);
    }
    char* added = settings_write("NAME \"A\"", &cities[1], NULL);
    ok = ok && settings_read(added, &read) && memcmp(&read, &cities[1], sizeof read) == 0;
    free(added);
    buffer_free(&file);
    return ok;
}

/* Everything the cities are made of has to be on offer. */
static bool check_offered(const Map* map) {
    for (int cell = 0; cell < map->columns * map->rows; cell++)
        if (map->tiles[cell].object != NO_OBJECT && !assets_placeable(&assets, map->tiles[cell].object)) return false;
    return true;
}

static bool check_city(const char* city) {
    wchar_t path[PATH_CAP];
    Buffer file, first = {NULL, 0}, second = {NULL, 0};
    Map map;
    format_path(path, PATH_CAP, L"%ls\\Isokarten\\%hs.iso", game_dir, city);
    if (!read_file(path, &file)) return false;
    bool ok = map_load(&map, &file, &assets.objects);
    if (ok) {
        ok = map_save(&map, &assets.objects, &first) && first.size == file.size;
        /* the rules have to accept the original cities */
        ok = ok && check_map(&map, &assets, problems) == 0 && check_offered(&map) && check_composites(&map) &&
             check_footprints(&map) && check_editing(&map);
        map_free(&map);
    }
    if (ok && (ok = map_load(&map, &first, &assets.objects))) {
        ok = map_save(&map, &assets.objects, &second) && second.size == first.size &&
             memcmp(first.data, second.data, first.size) == 0;
        map_free(&map);
    }
    /* Only leftovers behind names may differ, which are filled with 0xcd. */
    for (uint32_t i = 0; ok && i < file.size; i++)
        if (file.data[i] != first.data[i] && first.data[i] != 0xcd) ok = false;
    buffer_free(&file);
    buffer_free(&first);
    buffer_free(&second);
    return ok;
}

/* A copy that followed the changes looks like a new one. */
static bool check_scaled(void) {
    const RECT changed[] = {{250, 250, 262, 262}, {1000, 700, 1301, 1025}, {4000, 2000, 4096, 2048}, {0, 0, 1, 1}};
    static const double zooms[] = {0.0757, 0.25, 0.35, 0.5, 0.7};
    bool ok = true;
    for (size_t z = 0; ok && z < sizeof zooms / sizeof *zooms; z++) {
        const int width = (int)(GROUND_WIDTH * zooms[z] + 0.5), height = (int)(GROUND_HEIGHT * zooms[z] + 0.5);
        Scaled kept, fresh;
        memset(&kept, 0, sizeof kept);
        memset(&fresh, 0, sizeof fresh);
        Map empty; /* only the ground is drawn */
        memset(&empty, 0, sizeof empty);
        scene.show_objects = false;
        for (int i = 0; i < GROUND_WIDTH * GROUND_HEIGHT; i++) scene.ground[i] = 0xffffffu;
        scene_draw(&scene, &empty, &assets, NULL);
        ok = scaled_update(&kept, &scene, width, height, NULL);
        for (int i = 0; ok && i < width * height; i++) ok = kept.pixels[i] == 0xffffffffu; /* the weights add up */
        for (size_t c = 0; ok && c < sizeof changed / sizeof *changed; c++) {
            for (int y = changed[c].top; y < changed[c].bottom; y++)
                for (int x = changed[c].left; x < changed[c].right; x++)
                    scene.ground[y * GROUND_WIDTH + x] = (uint32_t)(x * 2654435761u ^ y * 40503u) & 0xffffff;
            scene_draw(&scene, &empty, &assets, &changed[c]);
            ok = scaled_update(&kept, &scene, width, height, &changed[c]);
        }
        ok = ok && scaled_update(&fresh, &scene, width, height, NULL) &&
             memcmp(fresh.pixels, kept.pixels, (size_t)(width * height) * sizeof *kept.pixels) == 0;
        scaled_destroy(&kept);
        scaled_destroy(&fresh);
    }
    scene.show_objects = true;
    return ok;
}

static int check_all_cities(void) {
    create_window(GetModuleHandleW(NULL)); /* stays hidden; made before the assets are there, as in run_window */
    if (!assets_open(&assets, game_dir) || !scene_create(&scene)) return 1;
    palette.assets = &assets;
    UsualRange usual;
    int failures = !measure_cities(&assets, game_dir, &usual) + !check_settings() + !check_categories() + !check_names() +
                   !check_versions() + !check_palette() + !check_scaled();
    /* the cities themselves show that every required kind is usual, and that suppliers are five */
    for (int kind = 0; failures == 0 && kind < REQUIRED_KINDS; kind++) failures += usual.least[kind] < 1;
    if (failures == 0) failures += usual.lowest[KIND_SUPPLIER] != 5 || usual.highest[KIND_SUPPLIER] != 5;
    for (int i = 0; i < CITY_COUNT; i++)
        failures += !check_city(CITIES[i]) || !check_ground(CITIES[i]) || !check_preview(CITIES[i]);
    assets_close(&assets);
    return failures;
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command_line, int show) {
    (void)previous, (void)command_line;
    int count;
    wchar_t** arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    if (count == 2 && wcsncmp(arguments[1], L"--check=", 8) == 0) {
        format_path(game_dir, PATH_CAP, L"%ls", arguments[1] + 8);
        return check_all_cities();
    }
    InitCommonControls();
    GetModuleFileNameW(NULL, kit_dir, PATH_CAP);
    *wcsrchr(kit_dir, '\\') = 0;
    format_path(config_path, PATH_CAP, L"%ls\\" SETTINGS_FILE, kit_dir);
    GetPrivateProfileStringW(SETTINGS_SECTION, L"game_dir", L"", game_dir, PATH_CAP, config_path);
    if (!contains_game(game_dir) && !find_game(kit_dir, game_dir)) {
        MessageBoxW(NULL, ED_NO_GAME, ED_TITLE, MB_OK | MB_ICONINFORMATION);
        return 1;
    }
    return run_window(instance, show);
}
