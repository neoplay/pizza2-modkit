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
#include "canvas.h"
#include "document.h"
#include "new_level.h"
#include "palette.h"
#include "scene.h"

enum { ID_CANVAS = 10, ID_OVERVIEW, ID_STATUS, ID_GROUP, ID_SEARCH, ID_LIST, ID_SEARCH_LABEL };
enum {
    CMD_NEW = 100,
    CMD_SAVE,
    CMD_MODKIT,
    CMD_QUIT,
    CMD_UNDO,
    CMD_REDO,
    CMD_DELETE,
    CMD_ROTATE,
    CMD_SELECT_NONE,
    CMD_GROUND,
    CMD_OBJECTS,
    CMD_LAYER, /* one per layer */
    CMD_ZOOM_IN = CMD_LAYER + LAYER_COUNT,
    CMD_ZOOM_OUT,
    CMD_LEVEL = 1000 /* one per level */
};
enum { MAX_LEVELS = 200, PANEL_WIDTH = 260 };
#define MODKIT_EXE L"Pizza2-Modkit.exe"

static wchar_t kit_dir[PATH_CAP], config_path[PATH_CAP], game_dir[PATH_CAP];
static Assets assets;
static Scene scene;
static Document document;
static Canvas canvas;
static Palette palette;
static char levels[MAX_LEVELS][4];
static int level_count, dpi = 96;
static HWND window, overview, status, search_label;
static HMENU menu, open_menu;
static HFONT font;

static int scaled(int value) { return MulDiv(value, dpi, 96); }

static void wide_title(wchar_t* out) { MultiByteToWideChar(CP_UTF8, 0, document.title, -1, out, TITLE_SIZE); }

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

static void update_status(void) {
    wchar_t text[300], name[NAME_SIZE];
    if (canvas.brush != NO_OBJECT) {
        object_title(&assets, canvas.brush, name, NAME_SIZE);
        format_path(text, 300, ED_HINT_PLACE, name);
    } else {
        wcscpy(text, ED_HINT_SELECT);
    }
    SendMessageW(status, SB_SETTEXTW, 0, (LPARAM)text);
    *text = 0;
    const int cell = canvas_cell_under_mouse(&canvas);
    if (cell >= 0) {
        const int object = document.map.tiles[cell].object;
        object_title(&assets, object, name, NAME_SIZE);
        format_path(text, 300, ED_STATUS_CELL, cell % document.map.columns, cell / document.map.columns,
                    canvas.brush != NO_OBJECT && object != NO_OBJECT ? ED_STATUS_OCCUPIED : name);
    }
    SendMessageW(status, SB_SETTEXTW, 1, (LPARAM)text);
    *text = 0;
    if (canvas.selected_count) format_path(text, 300, ED_STATUS_SELECTED, canvas.selected_count);
    SendMessageW(status, SB_SETTEXTW, 2, (LPARAM)text);
}

static void update_checks(void) {
    CheckMenuItem(menu, CMD_GROUND, scene.show_ground ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(menu, CMD_OBJECTS, scene.show_objects ? MF_CHECKED : MF_UNCHECKED);
    for (int i = 0; i < LAYER_COUNT; i++)
        CheckMenuItem(menu, (UINT)(CMD_LAYER + i), canvas.layers[i] ? MF_CHECKED : MF_UNCHECKED);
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

static bool save_level(void) {
    wchar_t text[80];
    if (!canvas.document) return true;
    if (!document_save(&document, &assets, kit_dir)) {
        show_error();
        return false;
    }
    update_title();
    format_path(text, 80, ED_STATUS_SAVED, document.id);
    SendMessageW(status, SB_SETTEXTW, 0, (LPARAM)text);
    return true;
}

/* Returns false if the user wants to go on editing. */
static bool may_discard(void) {
    wchar_t text[TITLE_SIZE + 80], name[TITLE_SIZE];
    if (!canvas.document || !document_changed(&document)) return true;
    wide_title(name);
    format_path(text, TITLE_SIZE + 80, ED_ASK_SAVE, name);
    const int answer = MessageBoxW(window, text, ED_TITLE, MB_YESNOCANCEL | MB_ICONQUESTION);
    return answer == IDNO || (answer == IDYES && save_level());
}

static void open_level(const char* id) {
    wchar_t wide_id[4];
    HCURSOR cursor = SetCursor(LoadCursor(NULL, IDC_WAIT));
    if (canvas.document) document_close(&document);
    canvas.document = NULL;
    log_clear();
    if (document_open(&document, &assets, kit_dir, game_dir, id, scene.ground)) {
        canvas.document = &document;
        format_path(wide_id, 4, L"%hs", id);
        WritePrivateProfileStringW(SETTINGS_SECTION, L"editor_level", wide_id, config_path);
    }
    canvas_document_opened(&canvas);
    SetCursor(cursor);
    InvalidateRect(canvas.window, NULL, FALSE);
    InvalidateRect(overview, NULL, FALSE);
    palette_select(&palette, NO_OBJECT);
    update_title();
    update_status();
    if (!canvas.document) show_error();
}

static void new_level(void) {
    char id[4];
    if (!may_discard() || !new_level_dialog(window, font, dpi, kit_dir, game_dir, id)) return;
    open_level(id);
    save_level(); /* from now on the level has a map of its own */
    list_levels();
}

static void start_modkit(void) {
    wchar_t path[PATH_CAP];
    if (!save_level()) return;
    format_path(path, PATH_CAP, L"%ls\\" MODKIT_EXE, kit_dir);
    ShellExecuteW(window, L"open", path, NULL, kit_dir, SW_SHOWNORMAL);
}

/* ---- overview ---- */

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
                SetStretchBltMode(dc, HALFTONE);
                SetBrushOrgEx(dc, 0, 0, NULL);
                StretchBlt(dc, 0, 0, client.right, client.bottom, scene.dc, 0, 0, GROUND_WIDTH, GROUND_HEIGHT, SRCCOPY);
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
    const int parts[] = {client.right - scaled(420), client.right - scaled(120), -1};
    SendMessageW(status, SB_SETPARTS, 3, (LPARAM)parts);
    MoveWindow(canvas.window, 0, 0, client.right - panel, height, TRUE);
    MoveWindow(overview, x, gap, width, map_height, TRUE);
    int y = map_height + 2 * gap;
    MoveWindow(palette.group, x, y, width, scaled(300), TRUE);
    y += row + gap;
    MoveWindow(search_label, x, y + scaled(3), scaled(56), row, TRUE);
    MoveWindow(palette.search, x + scaled(58), y, width - scaled(58), row - scaled(2), TRUE);
    y += row + gap;
    MoveWindow(palette.list, x, y, width, max(10, height - y - gap), TRUE);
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

static void on_command(int id, int code) {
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
    switch (id) {
        case ID_CANVAS:
            on_canvas(code);
            break;
        case ID_GROUP:
            if (code == CBN_SELCHANGE) palette_refill(&palette);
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
        case CMD_SAVE:
            save_level();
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
        case CMD_SELECT_NONE:
            canvas_select_none(&canvas);
            canvas_set_brush(&canvas, NO_OBJECT);
            break;
        case CMD_GROUND:
            scene.show_ground = !scene.show_ground;
            redraw_scene();
            break;
        case CMD_OBJECTS:
            scene.show_objects = !scene.show_objects;
            redraw_scene();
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
        case WM_DRAWITEM:
            palette_draw_item(&palette, (const DRAWITEMSTRUCT*)lparam);
            return TRUE;
        case WM_MOUSEWHEEL: /* reaches the window when the list or nothing has the focus */
            return SendMessageW(palette.list, message, wparam, lparam);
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
    } edit[] = {{CMD_UNDO, ED_MENU_UNDO},     {CMD_REDO, ED_MENU_REDO},     {0, NULL},
                {CMD_DELETE, ED_MENU_DELETE}, {CMD_ROTATE, ED_MENU_ROTATE}, {CMD_SELECT_NONE, ED_MENU_SELECT_NONE}},
      view[] = {{CMD_GROUND, ED_MENU_GROUND},
                {CMD_OBJECTS, ED_MENU_OBJECTS},
                {CMD_LAYER + LAYER_FOOTPATHS, ED_MENU_FOOTPATHS},
                {CMD_LAYER + LAYER_LANES, ED_MENU_LANES},
                {CMD_LAYER + LAYER_CROSSINGS, ED_MENU_CROSSINGS},
                {CMD_LAYER + LAYER_GRID, ED_MENU_GRID},
                {0, NULL},
                {CMD_ZOOM_IN, ED_MENU_ZOOM_IN},
                {CMD_ZOOM_OUT, ED_MENU_ZOOM_OUT}};
    menu = CreateMenu();
    open_menu = CreatePopupMenu();
    HMENU file_menu = CreatePopupMenu(), edit_menu = CreatePopupMenu(), view_menu = CreatePopupMenu();
    AppendMenuW(file_menu, MF_STRING, CMD_NEW, ED_MENU_NEW);
    AppendMenuW(file_menu, MF_POPUP, (UINT_PTR)open_menu, ED_MENU_OPEN);
    AppendMenuW(file_menu, MF_STRING, CMD_SAVE, ED_MENU_SAVE);
    AppendMenuW(file_menu, MF_STRING, CMD_MODKIT, ED_MENU_MODKIT);
    AppendMenuW(file_menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(file_menu, MF_STRING, CMD_QUIT, ED_MENU_QUIT);
    for (size_t i = 0; i < sizeof edit / sizeof *edit; i++)
        AppendMenuW(edit_menu, edit[i].text ? MF_STRING : MF_SEPARATOR, (UINT_PTR)edit[i].id, edit[i].text);
    for (size_t i = 0; i < sizeof view / sizeof *view; i++)
        AppendMenuW(view_menu, view[i].text ? MF_STRING : MF_SEPARATOR, (UINT_PTR)view[i].id, view[i].text);
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)file_menu, ED_MENU_FILE);
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)edit_menu, ED_MENU_EDIT);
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
    info.lpszClassName = L"Pizza2Mapeditor";
    info.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    info.hIcon = LoadIcon(NULL, IDI_APPLICATION);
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
    status = CreateWindowExW(0, STATUSCLASSNAMEW, L"", WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0, 0, 0, window,
                             (HMENU)(INT_PTR)ID_STATUS, instance, NULL);
    layout();
}

/* Single keys work unless the user is typing in the search field. */
static HACCEL create_accelerators(bool typing) {
    static ACCEL keys[] = {{FCONTROL | FVIRTKEY, 'N', CMD_NEW},
                           {FCONTROL | FVIRTKEY, 'S', CMD_SAVE},
                           {FVIRTKEY, VK_ESCAPE, CMD_SELECT_NONE},
                           {FCONTROL | FVIRTKEY, 'Z', CMD_UNDO},
                           {FCONTROL | FVIRTKEY, 'Y', CMD_REDO},
                           {FVIRTKEY, VK_DELETE, CMD_DELETE},
                           {FVIRTKEY, 'R', CMD_ROTATE},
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
    return CreateAcceleratorTableW(keys, typing ? 3 : (int)(sizeof keys / sizeof *keys));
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
    palette_refill(&palette);
    list_levels();
    update_checks();
    update_status();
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

    HACCEL all_keys = create_accelerators(false), typing_keys = create_accelerators(true);
    MSG message;
    while (GetMessageW(&message, NULL, 0, 0) > 0) {
        if (TranslateAcceleratorW(window, GetFocus() == palette.search ? typing_keys : all_keys, &message)) continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (canvas.document) document_close(&document);
    scene_destroy(&scene);
    assets_close(&assets);
    return 0;
}

/* ---- command line, used by the tests: --check=GAME_DIR reads, writes and reads all city maps again ---- */

static bool check_city(const char* city) {
    wchar_t path[PATH_CAP];
    Buffer file, first = {NULL, 0}, second = {NULL, 0};
    Map map;
    format_path(path, PATH_CAP, L"%ls\\Isokarten\\%hs.iso", game_dir, city);
    if (!read_file(path, &file)) return false;
    bool ok = map_load(&map, &file, &assets.objects);
    if (ok) {
        ok = map_save(&map, &assets.objects, &first) && first.size == file.size;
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

static int check_all_cities(void) {
    if (!assets_open(&assets, game_dir)) return 1;
    int failures = 0;
    for (int i = 0; i < CITY_COUNT; i++) failures += !check_city(CITIES[i]);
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
