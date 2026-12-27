/* User interface and command line of the mod-kit. */
#include <windows.h>

#include <commctrl.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game_dir.h"
#include "install.h"
#include "messages.h"
#include "status.h"
#include "theme.h"

enum { /* in the order of the Tab key */
       FEATURE_WIDESCREEN,
       FEATURE_WINDOWED,
       FEATURE_SMOOTH,
       FEATURE_SPEED_KEYS,
       FEATURE_TRAINING,
       FEATURE_GUESTS,
       FEATURE_LEVELS,
       FEATURE_TEXTS,
       FEATURE_FIXED_RATINGS,
       FEATURE_CRASH_LOG,
       FEATURE_COUNT
};
enum { ID_GAME_DIR = 9, ID_BROWSE, ID_PLAY, ID_REMOVE, ID_EDITOR, ID_FEATURE = 20 };
enum {
    WINDOW_WIDTH = 598,
    HEADER = 46,
    SMALL_HEIGHT = 92 + HEADER,
    FULL_HEIGHT = 362 + HEADER
}; /* without and with a usable game */

/* Where an option stands: in one of the groups, from top to bottom, or at the lower edge of the window. */
enum { GROUP_PICTURE, GROUP_KEYS, GROUP_CONTENT, GROUP_COUNT, LOWER_EDGE = GROUP_COUNT };
static const struct {
    const wchar_t *key, *old_key, *label, *tip;
    int group, row;
} FEATURES[FEATURE_COUNT] = {
    [FEATURE_WIDESCREEN] = {L"widescreen", L"breitbild", UI_WIDESCREEN, TIP_WIDESCREEN, GROUP_PICTURE, 0},
    [FEATURE_WINDOWED] = {L"windowed", L"windowed", UI_WINDOWED, TIP_WINDOWED, GROUP_PICTURE, 1},
    [FEATURE_SMOOTH] = {L"smooth", L"smooth", UI_SMOOTH, TIP_SMOOTH, GROUP_PICTURE, 2},
    [FEATURE_LEVELS] = {L"levels", L"level", UI_LEVELS, TIP_LEVELS, GROUP_CONTENT, 0},
    [FEATURE_TEXTS] = {L"texts", L"texte", UI_TEXTS, TIP_TEXTS, GROUP_CONTENT, 1},
    [FEATURE_SPEED_KEYS] = {L"speed_keys", L"speed_keys", UI_SPEED_KEYS, TIP_SPEED_KEYS, GROUP_KEYS, 0},
    [FEATURE_TRAINING] = {L"training", L"training", UI_TRAINING, TIP_TRAINING, GROUP_KEYS, 1},
    [FEATURE_GUESTS] = {L"guests", L"guests", UI_GUESTS, TIP_GUESTS, GROUP_KEYS, 2},
    [FEATURE_FIXED_RATINGS] = {L"fixed_ratings", L"fixed_ratings", UI_FIXED_RATINGS, TIP_FIXED_RATINGS, GROUP_CONTENT, 2},
    [FEATURE_CRASH_LOG] = {L"crash_log", L"crash_log", UI_CRASH_LOG, TIP_CRASH_LOG, LOWER_EDGE, 0},
};

static wchar_t kit_dir[PATH_CAP], config_path[PATH_CAP], game_dir[PATH_CAP];
static HWND window, game_dir_edit, log_edit, status_text, feature_box[FEATURE_COUNT];
static HWND play_button, editor_button, remove_button;
static HWND game_controls[24]; /* only shown with a usable game */
static int game_control_count;
static GameStatus status;
static bool running; /* the game */
enum { CHECK_GAME_MS = 1000 };
static HFONT font, bold_font, title_font;
static RECT cards[GROUP_COUNT]; /* white boxes around the groups of options */
static HWND card_titles[GROUP_COUNT];
static int dpi = 96;

static int scaled(int value) { return MulDiv(value, dpi, 96); }

static bool parse_resolution(const wchar_t* text, int* width, int* height) {
    return swscanf(text, L"%dx%d", width, height) == 2 && *width >= 640 && *height >= 480 && *width <= 16384 &&
           *height <= 16384;
}

/* Strips quotes, spaces and trailing backslashes. */
static void trim_path(wchar_t* path) {
    size_t length = wcslen(path), start = 0;
    while (length && wcschr(L"\\\" ", path[length - 1])) path[--length] = 0;
    while (path[start] == '"' || path[start] == ' ') start++;
    memmove(path, path + start, (wcslen(path + start) + 1) * sizeof *path);
}

/* The game derives its folder from argv[0], so it needs the full path. */
static bool launch_game(void) {
    wchar_t exe[PATH_CAP], command[PATH_CAP + 2];
    STARTUPINFOW startup;
    PROCESS_INFORMATION process;
    memset(&startup, 0, sizeof startup);
    startup.cb = sizeof startup;
    format_path(exe, PATH_CAP, L"%ls\\" MOD_EXE, game_dir);
    format_path(command, PATH_CAP + 2, L"\"%ls\"", exe);
    if (!CreateProcessW(exe, command, NULL, NULL, FALSE, 0, NULL, game_dir, &startup, &process)) {
        log_line(MSG_LAUNCH_FAILED, GetLastError());
        return false;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

/* ---- settings ---- */

/* Falls back to the key names of the first release. */
static void read_setting(const wchar_t* key, const wchar_t* old_key, const wchar_t* fallback, wchar_t* out, DWORD size) {
    wchar_t old_value[PATH_CAP];
    GetPrivateProfileStringW(SETTINGS_SECTION, old_key, fallback, old_value, PATH_CAP, config_path);
    GetPrivateProfileStringW(SETTINGS_SECTION, key, old_value, out, size, config_path);
}

static bool feature_checked(int feature) { return SendMessageW(feature_box[feature], BM_GETCHECK, 0, 0) == BST_CHECKED; }

static void save_settings(void) {
    GetWindowTextW(game_dir_edit, game_dir, PATH_CAP);
    trim_path(game_dir);
    WritePrivateProfileStringW(SETTINGS_SECTION, L"game_dir", game_dir, config_path);
    for (int i = 0; i < FEATURE_COUNT; i++)
        WritePrivateProfileStringW(SETTINGS_SECTION, FEATURES[i].key, feature_checked(i) ? L"1" : L"0", config_path);
}

/* ---- window ---- */

static void show_log(void) {
    SetWindowTextW(log_edit, log_text);
    SendMessageW(log_edit, EM_LINESCROLL, 0, 999);
}

static void read_options(Options* options) {
    options->texts = feature_checked(FEATURE_TEXTS);
    options->levels = feature_checked(FEATURE_LEVELS);
    options->widescreen = feature_checked(FEATURE_WIDESCREEN);
    options->windowed = feature_checked(FEATURE_WINDOWED);
    options->crash_log = feature_checked(FEATURE_CRASH_LOG);
    options->smooth = feature_checked(FEATURE_SMOOTH);
    options->speed_keys = feature_checked(FEATURE_SPEED_KEYS);
    options->training = feature_checked(FEATURE_TRAINING);
    options->guests = feature_checked(FEATURE_GUESTS);
    options->fixed_ratings = feature_checked(FEATURE_FIXED_RATINGS);
    options->screen_width = GetSystemMetrics(SM_CXSCREEN);
    options->screen_height = GetSystemMetrics(SM_CYSCREEN);
}

/* What was installed, and where, is remembered to tell when it has to be done again. */
static void describe_setup(wchar_t* out, size_t capacity) {
    Options options;
    read_options(&options);
    format_path(out, capacity, L"%016llx %ls", (unsigned long long)setup_fingerprint(kit_dir, &options), game_dir);
}

static bool is_outdated(void) {
    wchar_t installed[PATH_CAP + 20], wanted[PATH_CAP + 20];
    GetPrivateProfileStringW(SETTINGS_SECTION, L"installed", L"", installed, PATH_CAP + 20, config_path);
    describe_setup(wanted, PATH_CAP + 20);
    return wcscmp(installed, wanted) != 0;
}

static const wchar_t* status_message(GameStatus current) {
    static const wchar_t* const texts[] = {
        [GAME_NOT_CHOSEN] = UI_NOT_CHOSEN,       [GAME_NOT_FOUND] = UI_NOT_FOUND,    [GAME_INCOMPLETE] = UI_INCOMPLETE,
        [GAME_OTHER_VERSION] = UI_OTHER_VERSION, [GAME_ORIGINAL] = UI_NOT_INSTALLED, [GAME_MODDED] = UI_CURRENT};
    return texts[current];
}

/* Offers only what is possible: nothing without a usable game, removing only with the mod, and neither playing nor removing
   while the game runs. */
static void update_state(void) {
    GetWindowTextW(game_dir_edit, game_dir, PATH_CAP);
    trim_path(game_dir);
    status = game_status(game_dir);
    running = game_running();
    const bool usable = status >= GAME_ORIGINAL, modded = status == GAME_MODDED;
    const bool complete = modded && !is_outdated();
    SetWindowTextW(status_text, usable && running                             ? UI_RUNNING
                                : usable && !complete && !may_write(game_dir) ? UI_NO_RIGHTS
                                : modded && !complete                         ? UI_OUTDATED
                                                                              : status_message(status));
    const bool may_remove = modded && !running;
    if ((GetFocus() == remove_button && !may_remove) || (GetFocus() == play_button && running))
        SetFocus(running ? editor_button : play_button);
    EnableWindow(play_button, !running);
    EnableWindow(remove_button, may_remove);
    for (int i = 0; i < game_control_count; i++) ShowWindow(game_controls[i], usable ? SW_SHOW : SW_HIDE);

    InvalidateRect(window, NULL, TRUE);

    RECT area = {0, 0, scaled(WINDOW_WIDTH), scaled(usable ? FULL_HEIGHT : SMALL_HEIGHT)}, now;
    AdjustWindowRect(&area, (DWORD)GetWindowLongPtrW(window, GWL_STYLE), FALSE);
    GetWindowRect(window, &now);
    if (now.bottom - now.top != area.bottom - area.top)
        SetWindowPos(window, NULL, 0, 0, area.right - area.left, area.bottom - area.top,
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static bool install_from_window(void) {
    Options options;
    wchar_t setup[PATH_CAP + 20];
    save_settings();
    log_clear();
    read_options(&options);
    SetWindowTextW(status_text, UI_INSTALLING);
    SetCursor(LoadCursor(NULL, IDC_WAIT));
    UpdateWindow(window);
    const bool ok = install_mod(game_dir, kit_dir, &options);
    SetCursor(LoadCursor(NULL, IDC_ARROW));
    describe_setup(setup, PATH_CAP + 20);
    WritePrivateProfileStringW(SETTINGS_SECTION, L"installed", ok ? setup : NULL, config_path);
    return ok;
}

/* True if the mod-kit may change the game. Otherwise offers to start again as administrator. */
static bool ensure_rights(void) {
    wchar_t path[PATH_CAP];
    if (may_write(game_dir)) return true;
    log_line(MSG_NO_RIGHTS);
    if (MessageBoxW(window, UI_ASK_ELEVATE, UI_TITLE, MB_YESNO | MB_ICONQUESTION) != IDYES) return false;
    save_settings();
    GetModuleFileNameW(NULL, path, PATH_CAP);
    if ((INT_PTR)ShellExecuteW(window, L"runas", path, NULL, kit_dir, SW_SHOWNORMAL) > 32) DestroyWindow(window);
    return false;
}

/* Installs first if anything is missing or has changed. */
static void play(void) {
    log_clear();
    if (game_running()) return; /* started a moment ago, the button is about to be disabled */
    if ((status != GAME_MODDED || is_outdated()) && !(ensure_rights() && install_from_window())) return;
    if (launch_game()) log_line(MSG_LAUNCHED);
}

/* Shows the map editor, which reads the game folder from the settings. */
static void open_editor(void) {
    wchar_t path[PATH_CAP];
    log_clear();
    save_settings();
    if (show_running(EDITOR_CLASS)) return;
    format_path(path, PATH_CAP, L"%ls\\Pizza2-Mapeditor.exe", kit_dir);
    if ((INT_PTR)ShellExecuteW(window, L"open", path, NULL, kit_dir, SW_SHOWNORMAL) <= 32) log_line(MSG_EDITOR_MISSING);
}

static void browse_for_game(void) {
    wchar_t path[PATH_CAP];
    BROWSEINFOW info;
    memset(&info, 0, sizeof info);
    info.hwndOwner = window;
    info.lpszTitle = UI_BROWSE_TITLE;
    info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST selection = SHBrowseForFolderW(&info);
    if (!selection) return;
    if (SHGetPathFromIDListW(selection, path)) SetWindowTextW(game_dir_edit, path);
    CoTaskMemFree(selection);
}

static void on_command(int id, int code) {
    switch (id) {
        case ID_GAME_DIR:
            if (code == EN_CHANGE && play_button) update_state();
            return;
        case ID_BROWSE:
            browse_for_game(); /* changes the edit */
            return;
        case ID_PLAY:
            play();
            show_log();
            break;
        case ID_EDITOR:
            open_editor();
            show_log();
            break;
        case ID_REMOVE:
            save_settings();
            if (MessageBoxW(window, UI_REMOVE_CONFIRM, UI_REMOVE, MB_YESNO | MB_ICONQUESTION) != IDYES) break;
            log_clear();
            if (ensure_rights()) remove_mod(game_dir);
            show_log();
            break;
        default:
            if (id < ID_FEATURE || id >= ID_FEATURE + FEATURE_COUNT) return;
    }
    update_state();
}

static void draw_window(HDC dc) {
    RECT client;
    GetClientRect(window, &client);
    RECT header = {0, 0, client.right, scaled(HEADER)}, title = header;
    FillRect(dc, &header, theme_brush(THEME_HEADER));
    const int icon_size = scaled(30), icon_left = scaled(16);
    static HICON icon;
    if (!icon) icon = theme_icon(icon_size);
    DrawIconEx(dc, icon_left, (header.bottom - icon_size) / 2, icon, icon_size, icon_size, 0, NULL, DI_NORMAL);
    title.left = icon_left + icon_size + scaled(10);
    title.right -= scaled(16);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, theme_colour(THEME_HEADER_TEXT));
    HGDIOBJ old_font = SelectObject(dc, title_font);
    DrawTextW(dc, UI_TITLE, -1, &title, DT_SINGLELINE | DT_VCENTER);
    SelectObject(dc, font);
    DrawTextW(dc, UI_SUBTITLE, -1, &title, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    SelectObject(dc, old_font);
    if (status < GAME_ORIGINAL) return;
    for (int i = 0; i < GROUP_COUNT; i++)
        theme_box(dc, cards[i], scaled(5), theme_colour(THEME_CARD), theme_colour(THEME_LINE), theme_colour(THEME_BACK));
}

/* The labels, and the log, which counts as one because it cannot be edited. */
static LRESULT label_colour(HDC dc, HWND label) {
    if (label == log_edit) return theme_label(dc, THEME_TEXT, THEME_CARD);
    for (int i = 0; i < GROUP_COUNT; i++)
        if (label == card_titles[i]) return theme_label(dc, THEME_TEXT, THEME_CARD);
    return theme_label(dc, THEME_TEXT, THEME_BACK);
}

static LRESULT CALLBACK window_proc(HWND handle, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_COMMAND:
            on_command(LOWORD(wparam), HIWORD(wparam));
            return 0;
        case WM_ACTIVATE: /* levels may have been changed with the map editor */
            if (LOWORD(wparam) != WA_INACTIVE && play_button) update_state();
            break;
        case WM_TIMER: /* the game has started or ended */
            if (game_running() != running) update_state();
            return 0;
        case WM_CTLCOLORSTATIC:
            return label_colour((HDC)wparam, (HWND)lparam);
        case WM_PAINT: {
            PAINTSTRUCT paint;
            draw_window(BeginPaint(handle, &paint));
            EndPaint(handle, &paint);
            return 0;
        }
        case WM_CLOSE:
            save_settings();
            DestroyWindow(handle);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(handle, message, wparam, lparam);
}

static HWND add_control(const wchar_t* class_name, const wchar_t* text, DWORD style, int x, int y, int width, int height,
                        int id) {
    DWORD extended = wcscmp(class_name, L"EDIT") == 0 ? WS_EX_CLIENTEDGE : 0;
    HWND control = CreateWindowExW(extended, class_name, text, WS_CHILD | WS_VISIBLE | style, scaled(x), scaled(y),
                                   scaled(width), scaled(height), window, (HMENU)(INT_PTR)id, NULL, NULL);
    SendMessageW(control, WM_SETFONT, (WPARAM)font, TRUE);
    return control;
}

/* A control that makes no sense without a game. */
static HWND add_game_control(const wchar_t* class_name, const wchar_t* text, DWORD style, int x, int y, int width,
                             int height, int id) {
    HWND control = add_control(class_name, text, style, x, y, width, height, id);
    ShowWindow(control, SW_HIDE);
    return game_controls[game_control_count++] = control;
}

/* Appears when the mouse rests on the control. */
static void add_tip(HWND control, const wchar_t* text) {
    enum { SHOWN_MS = 30000 };
    static HWND tips;
    if (!tips) {
        tips = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT,
                               CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, window, NULL, NULL, NULL);
        SendMessageW(tips, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessageW(tips, TTM_SETMAXTIPWIDTH, 0, scaled(340)); /* breaks lines */
        SendMessageW(tips, TTM_SETDELAYTIME, TTDT_AUTOPOP, SHOWN_MS);
    }
    TTTOOLINFOW info;
    memset(&info, 0, sizeof info);
    info.cbSize = TTTOOLINFOW_V1_SIZE; /* also known to old versions of the control */
    info.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    info.hwnd = window;
    info.uId = (UINT_PTR)control;
    info.lpszText = (wchar_t*)text;
    SendMessageW(tips, TTM_ADDTOOLW, 0, (LPARAM)&info);
}

static void create_controls(void) {
    wchar_t text[PATH_CAP];
    read_setting(L"game_dir", L"spielordner", L"", game_dir, PATH_CAP);
    if (!contains_game(game_dir)) find_game(kit_dir, game_dir);
    enum { LEFT = 16, INNER_WIDTH = WINDOW_WIDTH - 2 * LEFT, GAP = 10, BUTTON_WIDTH = 110 };
    add_control(L"STATIC", UI_GAME_DIR, 0, LEFT, HEADER + 12, 400, 16, 0);
    game_dir_edit = add_control(L"EDIT", game_dir, WS_TABSTOP | ES_AUTOHSCROLL, LEFT, HEADER + 30,
                                INNER_WIDTH - BUTTON_WIDTH - 8, 24, ID_GAME_DIR);
    theme_button(add_control(L"BUTTON", UI_BROWSE, WS_TABSTOP, LEFT + INNER_WIDTH - BUTTON_WIDTH, HEADER + 30, BUTTON_WIDTH,
                             24, ID_BROWSE),
                 false, THEME_BACK);
    status_text = add_control(L"STATIC", L"", SS_NOPREFIX, LEFT, HEADER + 64, INNER_WIDTH, 16, 0);

    static const wchar_t* const group_names[GROUP_COUNT] = {UI_GROUP_PICTURE, UI_GROUP_KEYS, UI_GROUP_CONTENT};
    enum { TOP = HEADER + 90, ROW = 22, ROWS = 3, FIRST_ROW = TOP + 28, GROUP_HEIGHT = 28 + ROWS * ROW + 7 };
    enum { GROUP_WIDTH = (INNER_WIDTH - (GROUP_COUNT - 1) * GAP) / GROUP_COUNT, GROUP_STEP = GROUP_WIDTH + GAP };
    enum { BUTTONS = TOP + GROUP_HEIGHT + 12, LOG = BUTTONS + 36 + 12, LOWEST = LOG + 60 + 12, EDITOR_WIDTH = GROUP_WIDTH };
    for (int i = 0; i < GROUP_COUNT; i++) {
        const int x = LEFT + i * GROUP_STEP;
        cards[i] = (RECT){scaled(x), scaled(TOP), scaled(x + GROUP_WIDTH), scaled(TOP + GROUP_HEIGHT)};
        card_titles[i] = add_game_control(L"STATIC", group_names[i], 0, x + 11, TOP + 8, GROUP_WIDTH - 22, 17, 0);
        SendMessageW(card_titles[i], WM_SETFONT, (WPARAM)bold_font, TRUE);
    }
    for (int i = 0; i < FEATURE_COUNT; i++) {
        const bool lower_edge = FEATURES[i].group == LOWER_EDGE;
        const int x = lower_edge ? LEFT : LEFT + FEATURES[i].group * GROUP_STEP + 11;
        const int y = lower_edge ? LOWEST + 2 : FIRST_ROW + FEATURES[i].row * ROW;
        feature_box[i] = add_game_control(L"BUTTON", FEATURES[i].label, WS_TABSTOP | BS_AUTOCHECKBOX, x, y, GROUP_WIDTH - 14,
                                          20, ID_FEATURE + i);
        theme_button(feature_box[i], false, lower_edge ? THEME_BACK : THEME_CARD);
        add_tip(feature_box[i], FEATURES[i].tip);
        read_setting(FEATURES[i].key, FEATURES[i].old_key, i == FEATURE_WINDOWED ? L"0" : L"1", text, PATH_CAP);
        SendMessageW(feature_box[i], BM_SETCHECK, *text == '0' ? BST_UNCHECKED : BST_CHECKED, 0);
    }

    play_button =
        add_game_control(L"BUTTON", UI_PLAY, WS_TABSTOP, LEFT, BUTTONS, INNER_WIDTH - EDITOR_WIDTH - GAP, 36, ID_PLAY);
    SendMessageW(play_button, WM_SETFONT, (WPARAM)title_font, TRUE);
    theme_button(play_button, true, THEME_BACK);
    add_tip(play_button, TIP_PLAY);
    editor_button = add_game_control(L"BUTTON", UI_EDITOR, WS_TABSTOP, LEFT + INNER_WIDTH - EDITOR_WIDTH, BUTTONS,
                                     EDITOR_WIDTH, 36, ID_EDITOR);
    theme_button(editor_button, false, THEME_BACK);
    add_tip(editor_button, TIP_EDITOR);
    log_edit = add_game_control(L"EDIT", UI_WELCOME, WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, LEFT, LOG,
                                INNER_WIDTH, 60, 0);
    remove_button = add_game_control(L"BUTTON", UI_REMOVE, WS_TABSTOP, LEFT + INNER_WIDTH - BUTTON_WIDTH, LOWEST,
                                     BUTTON_WIDTH, 24, ID_REMOVE);
    theme_button(remove_button, false, THEME_BACK);
    add_tip(remove_button, TIP_REMOVE);
    update_state();
}

static int run_window(HINSTANCE instance) {
    CoInitialize(NULL);
    InitCommonControls();
    HDC screen = GetDC(NULL);
    dpi = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(NULL, screen);
    font = CreateFontW(-scaled(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    bold_font =
        CreateFontW(-scaled(12), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    title_font =
        CreateFontW(-scaled(16), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

    WNDCLASSW class_info;
    memset(&class_info, 0, sizeof class_info);
    class_info.lpfnWndProc = window_proc;
    class_info.hInstance = instance;
    class_info.lpszClassName = MODKIT_CLASS;
    class_info.hbrBackground = theme_brush(THEME_BACK);
    class_info.hCursor = LoadCursor(NULL, IDC_ARROW);
    class_info.hIcon = theme_icon(GetSystemMetrics(SM_CXICON));
    RegisterClassW(&class_info);

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT area = {0, 0, scaled(WINDOW_WIDTH), scaled(SMALL_HEIGHT)};
    AdjustWindowRect(&area, style, FALSE);
    window = CreateWindowExW(WS_EX_CONTROLPARENT, class_info.lpszClassName, UI_TITLE, style, CW_USEDEFAULT, CW_USEDEFAULT,
                             area.right - area.left, area.bottom - area.top, NULL, NULL, instance, NULL);
    create_controls();
    SetTimer(window, 1, CHECK_GAME_MS, NULL);
    ShowWindow(window, SW_SHOWNORMAL);

    MSG message;
    while (GetMessageW(&message, NULL, 0, 0) > 0) {
        if (IsDialogMessageW(window, &message)) continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return 0;
}

/* ---- command line, used by the tests ----
   --game=DIR [--resolution=WxH]
   [--without=texts,levels,widescreen,crash_log,smooth,speed_keys,training,guests,fixed_ratings] [--windowed]
   --install | --remove | --status     The log is written to modkit-log.txt next to the program. */
static int run_command_line(int count, wchar_t** arguments) {
    enum { NOTHING, INSTALL, REMOVE, STATUS } action = NOTHING;
    Options options = {true,
                       true,
                       true,
                       false,
                       true,
                       true,
                       true,
                       true,
                       true,
                       true,
                       GetSystemMetrics(SM_CXSCREEN),
                       GetSystemMetrics(SM_CYSCREEN)};
    const wchar_t* resolution = NULL;
    bool ok = false;
    for (int i = 1; i < count; i++) {
        const wchar_t* argument = arguments[i];
        if (wcsncmp(argument, L"--game=", 7) == 0) {
            format_path(game_dir, PATH_CAP, L"%ls", argument + 7);
            trim_path(game_dir);
        } else if (wcsncmp(argument, L"--resolution=", 13) == 0) {
            resolution = argument + 13;
        } else if (wcsncmp(argument, L"--without=", 10) == 0) {
            if (wcsstr(argument, L"texts")) options.texts = false;
            if (wcsstr(argument, L"levels")) options.levels = false;
            if (wcsstr(argument, L"widescreen")) options.widescreen = false;
            if (wcsstr(argument, L"crash_log")) options.crash_log = false;
            if (wcsstr(argument, L"smooth")) options.smooth = false;
            if (wcsstr(argument, L"speed_keys")) options.speed_keys = false;
            if (wcsstr(argument, L"training")) options.training = false;
            if (wcsstr(argument, L"guests")) options.guests = false;
            if (wcsstr(argument, L"fixed_ratings")) options.fixed_ratings = false;
        } else if (wcscmp(argument, L"--windowed") == 0) {
            options.windowed = true;
        } else if (wcscmp(argument, L"--install") == 0) {
            action = INSTALL;
        } else if (wcscmp(argument, L"--remove") == 0) {
            action = REMOVE;
        } else if (wcscmp(argument, L"--status") == 0) {
            action = STATUS;
        }
    }

    if (action == NOTHING) {
        log_line(MSG_CLI_USAGE);
    } else if (action == STATUS) {
        const GameStatus found = game_status(game_dir);
        log_line(L"%ls", status_message(found));
        ok = found >= GAME_ORIGINAL;
    } else if (resolution && !parse_resolution(resolution, &options.screen_width, &options.screen_height))
        log_line(MSG_BAD_RESOLUTION);
    else
        ok = action == INSTALL ? install_mod(game_dir, kit_dir, &options) : remove_mod(game_dir);

    static char log_utf8[LOG_CAP * 3];
    wchar_t path[PATH_CAP];
    int size = WideCharToMultiByte(CP_UTF8, 0, log_text, -1, log_utf8, sizeof log_utf8, NULL, NULL);
    format_path(path, PATH_CAP, L"%ls\\modkit-log.txt", kit_dir);
    write_file(path, log_utf8, (uint32_t)(size - 1));
    return ok ? 0 : 1;
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command_line, int show) {
    (void)previous, (void)command_line, (void)show;
    GetModuleFileNameW(NULL, kit_dir, PATH_CAP);
    *wcsrchr(kit_dir, '\\') = 0;
    format_path(config_path, PATH_CAP, L"%ls\\" SETTINGS_FILE, kit_dir);

    int count;
    wchar_t** arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    return count > 1 ? run_command_line(count, arguments) : run_window(instance);
}
