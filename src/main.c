/* User interface and command line of the mod-kit. */
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "install.h"
#include "messages.h"

enum {
    FEATURE_TEXTS,
    FEATURE_LEVELS,
    FEATURE_WIDESCREEN,
    FEATURE_SCALING,
    FEATURE_REVERSE_DRAG,
    FEATURE_CRASH_LOG,
    FEATURE_COUNT
};
enum { ID_BROWSE = 10, ID_PLAY, ID_INSTALL, ID_REMOVE, ID_FEATURE = 20 };

#define SECTION L"modkit"

static const struct {
    const wchar_t *key, *old_key, *label;
} FEATURES[FEATURE_COUNT] = {
    {L"texts", L"texte", UI_TEXTS},
    {L"levels", L"level", UI_LEVELS},
    {L"widescreen", L"breitbild", UI_WIDESCREEN},
    {L"scaling", L"skalierung", UI_SCALING},
    {L"reverse_drag", L"reverse_drag", UI_REVERSE_DRAG},
    {L"crash_log", L"crash_log", UI_CRASH_LOG},
};

static wchar_t kit_dir[PATH_CAP], config_path[PATH_CAP], game_dir[PATH_CAP];
static HWND window, game_dir_edit, resolution_edit, log_edit, feature_box[FEATURE_COUNT];
static HFONT font;
static int dpi = 96;

static int scaled(int value) { return MulDiv(value, dpi, 96); }

static bool parse_resolution(const wchar_t* text, int* width, int* height) {
    if (!*text || _wcsicmp(text, L"auto") == 0) {
        *width = GetSystemMetrics(SM_CXSCREEN);
        *height = GetSystemMetrics(SM_CYSCREEN);
        return true;
    }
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
    GetPrivateProfileStringW(SECTION, old_key, fallback, old_value, PATH_CAP, config_path);
    GetPrivateProfileStringW(SECTION, key, old_value, out, size, config_path);
}

static bool feature_checked(int feature) { return SendMessageW(feature_box[feature], BM_GETCHECK, 0, 0) == BST_CHECKED; }

static void save_settings(void) {
    wchar_t resolution[40];
    GetWindowTextW(game_dir_edit, game_dir, PATH_CAP);
    trim_path(game_dir);
    GetWindowTextW(resolution_edit, resolution, 40);
    WritePrivateProfileStringW(SECTION, L"game_dir", game_dir, config_path);
    WritePrivateProfileStringW(SECTION, L"resolution", resolution, config_path);
    for (int i = 0; i < FEATURE_COUNT; i++)
        WritePrivateProfileStringW(SECTION, FEATURES[i].key, feature_checked(i) ? L"1" : L"0", config_path);
}

/* ---- window ---- */

static void show_log(void) {
    SetWindowTextW(log_edit, log_text);
    SendMessageW(log_edit, EM_LINESCROLL, 0, 999);
}

/* Without the scaler the game crashes on the wide display modes. */
static void update_dependencies(void) {
    bool scaling = feature_checked(FEATURE_SCALING);
    if (!scaling) SendMessageW(feature_box[FEATURE_WIDESCREEN], BM_SETCHECK, BST_UNCHECKED, 0);
    EnableWindow(feature_box[FEATURE_WIDESCREEN], scaling);
}

static bool install_from_window(void) {
    wchar_t resolution[40];
    Options options;
    save_settings();
    log_clear();
    GetWindowTextW(resolution_edit, resolution, 40);
    if (!parse_resolution(resolution, &options.screen_width, &options.screen_height)) {
        log_line(MSG_BAD_RESOLUTION);
        return false;
    }
    options.texts = feature_checked(FEATURE_TEXTS);
    options.levels = feature_checked(FEATURE_LEVELS);
    options.widescreen = feature_checked(FEATURE_WIDESCREEN);
    options.scaling = feature_checked(FEATURE_SCALING);
    options.reverse_drag = feature_checked(FEATURE_REVERSE_DRAG);
    options.crash_log = feature_checked(FEATURE_CRASH_LOG);
    SetCursor(LoadCursor(NULL, IDC_WAIT));
    bool ok = install_mod(game_dir, kit_dir, &options);
    SetCursor(LoadCursor(NULL, IDC_ARROW));
    return ok;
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

static void on_command(int id) {
    switch (id) {
        case ID_BROWSE:
            browse_for_game();
            break;
        case ID_PLAY:
            if (install_from_window() && launch_game()) log_line(MSG_LAUNCHED);
            show_log();
            break;
        case ID_INSTALL:
            install_from_window();
            show_log();
            break;
        case ID_REMOVE:
            save_settings();
            if (MessageBoxW(window, UI_REMOVE_CONFIRM, UI_REMOVE, MB_YESNO | MB_ICONQUESTION) != IDYES) break;
            log_clear();
            remove_mod(game_dir);
            show_log();
            break;
        case ID_FEATURE + FEATURE_SCALING:
            update_dependencies();
            break;
    }
}

static LRESULT CALLBACK window_proc(HWND handle, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_COMMAND:
            on_command(LOWORD(wparam));
            return 0;
        case WM_CTLCOLORSTATIC:
            SetBkMode((HDC)wparam, TRANSPARENT);
            return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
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

static bool contains_game(const wchar_t* folder) {
    wchar_t path[PATH_CAP];
    format_path(path, PATH_CAP, L"%ls\\pizza2.exe", folder);
    return file_exists(path);
}

/* Looks next to the mod-kit and in the default folder of the game's setup. */
static void find_game(void) {
    wchar_t programs[MAX_PATH], folder[PATH_CAP];
    if (contains_game(kit_dir)) {
        wcscpy(game_dir, kit_dir);
        return;
    }
    /* C:\Program Files (x86) on 64-bit Windows, because this is a 32-bit program */
    if (SHGetFolderPathW(NULL, CSIDL_PROGRAM_FILES, NULL, SHGFP_TYPE_CURRENT, programs) != S_OK) return;
    format_path(folder, PATH_CAP, L"%ls\\Software2000\\Pizza Connection 2", programs);
    if (contains_game(folder)) wcscpy(game_dir, folder);
}

static void create_controls(void) {
    wchar_t text[PATH_CAP];
    read_setting(L"game_dir", L"spielordner", L"", game_dir, PATH_CAP);
    if (!*game_dir) find_game();
    add_control(L"STATIC", UI_GAME_DIR, 0, 16, 14, 400, 20, 0);
    game_dir_edit = add_control(L"EDIT", game_dir, WS_TABSTOP | ES_AUTOHSCROLL, 16, 36, 410, 26, 0);
    add_control(L"BUTTON", UI_BROWSE, WS_TABSTOP, 434, 36, 110, 26, ID_BROWSE);

    for (int i = 0; i < FEATURE_COUNT; i++) {
        feature_box[i] = add_control(L"BUTTON", FEATURES[i].label, WS_TABSTOP | BS_AUTOCHECKBOX, 16, 76 + i * 26, 520, 22,
                                     ID_FEATURE + i);
        read_setting(FEATURES[i].key, FEATURES[i].old_key, L"1", text, PATH_CAP);
        SendMessageW(feature_box[i], BM_SETCHECK, *text == '0' ? BST_UNCHECKED : BST_CHECKED, 0);
    }
    update_dependencies();

    read_setting(L"resolution", L"aufloesung", L"auto", text, 40);
    add_control(L"STATIC", UI_RESOLUTION, 0, 16, 242, 260, 20, 0);
    resolution_edit = add_control(L"EDIT", text, WS_TABSTOP | ES_AUTOHSCROLL, 284, 238, 142, 26, 0);
    add_control(L"BUTTON", UI_PLAY, WS_TABSTOP | BS_DEFPUSHBUTTON, 16, 278, 170, 34, ID_PLAY);
    add_control(L"BUTTON", UI_INSTALL, WS_TABSTOP, 196, 278, 170, 34, ID_INSTALL);
    add_control(L"BUTTON", UI_REMOVE, WS_TABSTOP, 376, 278, 168, 34, ID_REMOVE);
    log_edit =
        add_control(L"EDIT", UI_WELCOME, WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, 16, 326, 528, 140, 0);
}

static int run_window(HINSTANCE instance) {
    CoInitialize(NULL);
    HDC screen = GetDC(NULL);
    dpi = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(NULL, screen);
    font = CreateFontW(-scaled(14), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

    WNDCLASSW class_info;
    memset(&class_info, 0, sizeof class_info);
    class_info.lpfnWndProc = window_proc;
    class_info.hInstance = instance;
    class_info.lpszClassName = L"Pizza2Modkit";
    class_info.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    class_info.hCursor = LoadCursor(NULL, IDC_ARROW);
    class_info.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    RegisterClassW(&class_info);

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT area = {0, 0, scaled(560), scaled(482)};
    AdjustWindowRect(&area, style, FALSE);
    window = CreateWindowExW(WS_EX_CONTROLPARENT, class_info.lpszClassName, UI_TITLE, style, CW_USEDEFAULT, CW_USEDEFAULT,
                             area.right - area.left, area.bottom - area.top, NULL, NULL, instance, NULL);
    create_controls();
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
   --game=DIR [--resolution=WxH] [--without=texts,levels,widescreen,scaling,reverse_drag,crash_log] [--force-widescreen]
   --install | --remove     The log is written to modkit-log.txt next to the program. */
static int run_command_line(int count, wchar_t** arguments) {
    enum { NOTHING, INSTALL, REMOVE } action = NOTHING;
    Options options = {true, true, true, true, true, true, 0, 0};
    const wchar_t* resolution = L"auto";
    bool force_widescreen = false, ok = false;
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
            if (wcsstr(argument, L"scaling")) options.scaling = false;
            if (wcsstr(argument, L"reverse_drag")) options.reverse_drag = false;
            if (wcsstr(argument, L"crash_log")) options.crash_log = false;
        } else if (wcscmp(argument, L"--force-widescreen") == 0) {
            force_widescreen = true;
        } else if (wcscmp(argument, L"--install") == 0) {
            action = INSTALL;
        } else if (wcscmp(argument, L"--remove") == 0) {
            action = REMOVE;
        }
    }
    if (!options.scaling && !force_widescreen) options.widescreen = false;

    if (action == NOTHING)
        log_line(MSG_CLI_USAGE);
    else if (!parse_resolution(resolution, &options.screen_width, &options.screen_height))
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
    format_path(config_path, PATH_CAP, L"%ls\\modkit.ini", kit_dir);

    int count;
    wchar_t** arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    return count > 1 ? run_command_line(count, arguments) : run_window(instance);
}
