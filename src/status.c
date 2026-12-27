#include "status.h"

#include <string.h>
#include <tlhelp32.h>

#include "game_dir.h"
#include "install.h"
#include "patch.h"

/* The patches compare every place they change, so trying all of them in memory tells whether the version is right. */
static bool can_be_patched(const wchar_t* game_dir) {
    wchar_t path[PATH_CAP];
    Buffer exe;
    format_path(path, PATH_CAP, L"%ls\\pizza2.exe", game_dir);
    if (!read_file(path, &exe)) return false;
    const Patches everything = {ORIGINAL_WIDTH + 8, true, true, true, true, true, true, true, true};
    const bool ok = patch_executable(&exe, &everything);
    buffer_free(&exe);
    return ok;
}

GameStatus game_status(const wchar_t* game_dir) {
    static const wchar_t* const archives[] = {L"main.pak", L"iso.pak"};
    wchar_t path[PATH_CAP];
    if (!*game_dir) return GAME_NOT_CHOSEN;
    if (!contains_game(game_dir)) return GAME_NOT_FOUND;
    if (!can_be_patched(game_dir)) return GAME_OTHER_VERSION;
    for (size_t i = 0; i < sizeof archives / sizeof *archives; i++) {
        format_path(path, PATH_CAP, L"%ls\\Resources\\%ls", game_dir, archives[i]);
        if (!file_exists(path)) return GAME_INCOMPLETE;
    }
    return is_mod_installed(game_dir) ? GAME_MODDED : GAME_ORIGINAL;
}

bool game_running(void) {
    PROCESSENTRY32W process = {.dwSize = sizeof process};
    const HANDLE processes = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (processes == INVALID_HANDLE_VALUE) return false;
    bool running = false;
    for (BOOL more = Process32FirstW(processes, &process); more && !running; more = Process32NextW(processes, &process))
        running = _wcsicmp(process.szExeFile, MOD_EXE) == 0 || _wcsicmp(process.szExeFile, L"pizza2.exe") == 0;
    CloseHandle(processes);
    return running;
}

/* ---- fingerprint ---- */

static uint64_t mix(uint64_t hash, const void* data, size_t size) {
    return hash * 1099511628211u ^ hash_bytes(data, (uint32_t)size);
}

/* Name, size and time of all files that match. The order in which they are found does not matter. */
static uint64_t hash_files(const wchar_t* pattern) {
    WIN32_FIND_DATAW found;
    uint64_t sum = 0;
    HANDLE search = FindFirstFileW(pattern, &found);
    if (search == INVALID_HANDLE_VALUE) return 0;
    do {
        if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        uint64_t hash = mix(0, found.cFileName, wcslen(found.cFileName) * sizeof *found.cFileName);
        hash = mix(hash, &found.nFileSizeLow, sizeof found.nFileSizeLow);
        sum += mix(hash, &found.ftLastWriteTime, sizeof found.ftLastWriteTime);
    } while (FindNextFileW(search, &found));
    FindClose(search);
    return sum;
}

uint64_t setup_fingerprint(const wchar_t* kit_dir, const Options* options) {
    const int choices[] = {options->texts,     options->levels,        options->widescreen,   options->windowed,
                           options->crash_log, options->smooth,        options->speed_keys,   options->training,
                           options->guests,    options->fixed_ratings, options->screen_width, options->screen_height};
    wchar_t path[PATH_CAP];
    uint64_t hash = mix(0, choices, sizeof choices);
    GetModuleFileNameW(NULL, path, PATH_CAP);
    hash = hash * 31 + hash_files(path);
    if (options->levels) {
        format_path(path, PATH_CAP, L"%ls\\levels\\*", kit_dir);
        hash = hash * 31 + hash_files(path);
    }
    return hash;
}
