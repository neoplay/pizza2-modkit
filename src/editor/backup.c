#include "backup.h"

#include <stdlib.h>
#include <string.h>

#include "../messages.h"

static const wchar_t* const EXTENSIONS[] = {L"txt", L"iso", L"tga", L"sfc", L"spr", L"nam"};
enum { FILE_COUNT = sizeof EXTENSIONS / sizeof *EXTENSIONS };

static void level_file(wchar_t* path, const wchar_t* kit_dir, const char* id, const wchar_t* extension) {
    format_path(path, PATH_CAP, L"%ls\\levels\\%hs.%ls", kit_dir, id, extension);
}

static void folder_path(wchar_t* path, const wchar_t* kit_dir, const char* id, const wchar_t* name) {
    format_path(path, PATH_CAP, L"%ls\\levels\\backup\\%hs%ls%ls", kit_dir, id, *name ? L"\\" : L"", name);
}

void backup_path(wchar_t* path, const wchar_t* kit_dir, const char* id, const wchar_t* stamp, const wchar_t* extension) {
    format_path(path, PATH_CAP, L"%ls\\levels\\backup\\%hs\\%ls\\%hs.%ls", kit_dir, id, stamp, id, extension);
}

static bool make_folder(const wchar_t* path) {
    return CreateDirectoryW(path, NULL) || GetLastError() == ERROR_ALREADY_EXISTS;
}

bool backup_make_folder(const wchar_t* kit_dir, const char* id, const wchar_t* name) {
    wchar_t path[PATH_CAP];
    format_path(path, PATH_CAP, L"%ls\\levels\\backup", kit_dir);
    if (!make_folder(path)) return false;
    folder_path(path, kit_dir, id, L"");
    if (!make_folder(path)) return false;
    folder_path(path, kit_dir, id, name);
    return make_folder(path);
}

bool backup_exists(const wchar_t* kit_dir, const char* id) {
    wchar_t path[PATH_CAP];
    folder_path(path, kit_dir, id, L"");
    return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

/* ---- list ---- */

static bool parse_stamp(const wchar_t* stamp, SYSTEMTIME* time) {
    int v[6], length = 0;
    if (swscanf(stamp, L"%4d-%2d-%2d %2d.%2d.%2d%n", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &length) != 6) return false;
    memset(time, 0, sizeof *time);
    time->wYear = (WORD)v[0], time->wMonth = (WORD)v[1], time->wDay = (WORD)v[2];
    time->wHour = (WORD)v[3], time->wMinute = (WORD)v[4], time->wSecond = (WORD)v[5];
    return length == STAMP_SIZE - 1 && !stamp[length];
}

static int newest_first(const void* a, const void* b) { return wcscmp(b, a); }

int backup_list(const wchar_t* kit_dir, const char* id, wchar_t stamps[MAX_BACKUPS][STAMP_SIZE]) {
    wchar_t pattern[PATH_CAP];
    WIN32_FIND_DATAW found;
    int count = 0;
    folder_path(pattern, kit_dir, id, L"*");
    HANDLE search = FindFirstFileW(pattern, &found);
    if (search == INVALID_HANDLE_VALUE) return 0;
    do {
        SYSTEMTIME time;
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && count < MAX_BACKUPS &&
            parse_stamp(found.cFileName, &time))
            wcscpy(stamps[count++], found.cFileName);
    } while (FindNextFileW(search, &found));
    FindClose(search);
    qsort(stamps, (size_t)count, sizeof *stamps, newest_first);
    return count;
}

/* ---- old versions ---- */

static int day_number(SYSTEMTIME time) {
    FILETIME file_time;
    ULARGE_INTEGER ticks;
    time.wHour = time.wMinute = time.wSecond = time.wMilliseconds = 0;
    if (!SystemTimeToFileTime(&time, &file_time)) return 0;
    ticks.LowPart = file_time.dwLowDateTime;
    ticks.HighPart = file_time.dwHighDateTime;
    return (int)(ticks.QuadPart / 864000000000ULL);
}

bool backup_is_kept(wchar_t stamps[][STAMP_SIZE], int index, const SYSTEMTIME* now) {
    enum { NEWEST = 10, DAYS = 14, DAY_LENGTH = 10 };
    SYSTEMTIME time;
    if (index < NEWEST || !parse_stamp(stamps[index], &time)) return true;
    const bool last_of_day = wcsncmp(stamps[index], stamps[index - 1], DAY_LENGTH) != 0;
    return last_of_day && day_number(*now) - day_number(time) < DAYS;
}

/* Only touches files of the level, so a folder with anything else stays. */
static void remove_version(const wchar_t* kit_dir, const char* id, const wchar_t* name) {
    wchar_t path[PATH_CAP];
    for (int i = 0; i < FILE_COUNT; i++) {
        backup_path(path, kit_dir, id, name, EXTENSIONS[i]);
        DeleteFileW(path);
    }
    folder_path(path, kit_dir, id, name);
    RemoveDirectoryW(path);
}

static void remove_old_versions(const wchar_t* kit_dir, const char* id) {
    wchar_t(*stamps)[STAMP_SIZE] = malloc(MAX_BACKUPS * sizeof *stamps);
    SYSTEMTIME now;
    GetLocalTime(&now);
    const int count = backup_list(kit_dir, id, stamps);
    for (int i = count - 1; i >= 0; i--)
        if (!backup_is_kept(stamps, i, &now)) remove_version(kit_dir, id, stamps[i]);
    free(stamps);
}

/* ---- new version ---- */

/* Both missing counts as the same. */
static bool same_file(const wchar_t* a, const wchar_t* b) {
    Buffer first = {NULL, 0}, second = {NULL, 0};
    const bool has_first = file_exists(a), has_second = file_exists(b);
    if (!has_first || !has_second) return has_first == has_second;
    const bool same = read_file(a, &first) && read_file(b, &second) && first.size == second.size &&
                      memcmp(first.data, second.data, first.size) == 0;
    buffer_free(&first);
    buffer_free(&second);
    return same;
}

static void make_stamp(wchar_t stamp[STAMP_SIZE], int seconds_later) {
    SYSTEMTIME time;
    FILETIME file_time;
    ULARGE_INTEGER ticks;
    GetLocalTime(&time);
    SystemTimeToFileTime(&time, &file_time);
    ticks.LowPart = file_time.dwLowDateTime;
    ticks.HighPart = file_time.dwHighDateTime;
    ticks.QuadPart += (ULONGLONG)seconds_later * 10000000;
    file_time.dwLowDateTime = ticks.LowPart;
    file_time.dwHighDateTime = ticks.HighPart;
    FileTimeToSystemTime(&file_time, &time);
    format_path(stamp, STAMP_SIZE, L"%04d-%02d-%02d %02d.%02d.%02d", time.wYear, time.wMonth, time.wDay, time.wHour,
                time.wMinute, time.wSecond);
}

bool backup_create(const wchar_t* kit_dir, const char* id) {
    static const wchar_t UNFINISHED[] = L"unfinished";
    wchar_t(*stamps)[STAMP_SIZE] = malloc(MAX_BACKUPS * sizeof *stamps);
    wchar_t newest[STAMP_SIZE] = L"", stamp[STAMP_SIZE], from[PATH_CAP], to[PATH_CAP], old[PATH_CAP];
    if (backup_list(kit_dir, id, stamps) > 0) wcscpy(newest, stamps[0]);
    free(stamps);

    bool same[FILE_COUNT], all_same = true, any = false;
    for (int i = 0; i < FILE_COUNT; i++) {
        level_file(from, kit_dir, id, EXTENSIONS[i]);
        backup_path(old, kit_dir, id, newest, EXTENSIONS[i]);
        same[i] = *newest && same_file(from, old);
        all_same = all_same && same[i];
        any = any || file_exists(from);
    }
    if (all_same || !any) return true;

    remove_version(kit_dir, id, UNFINISHED); /* of an earlier crash */
    bool ok = backup_make_folder(kit_dir, id, UNFINISHED);
    for (int i = 0; ok && i < FILE_COUNT; i++) {
        level_file(from, kit_dir, id, EXTENSIONS[i]);
        if (!file_exists(from)) continue;
        backup_path(to, kit_dir, id, UNFINISHED, EXTENSIONS[i]);
        backup_path(old, kit_dir, id, newest, EXTENSIONS[i]);
        /* the same file in two folders needs its space only once, where the disk supports that */
        ok = (same[i] && CreateHardLinkW(to, old, NULL)) || CopyFileW(from, to, FALSE);
    }
    bool named = false;
    for (int later = 0; ok && !named && later < 60; later++) { /* two versions within a second */
        make_stamp(stamp, later);
        folder_path(from, kit_dir, id, UNFINISHED);
        folder_path(to, kit_dir, id, stamp);
        named = MoveFileW(from, to);
    }
    if (!named) {
        remove_version(kit_dir, id, UNFINISHED);
        return false;
    }
    remove_old_versions(kit_dir, id);
    return true;
}

bool backup_before_saving(HWND owner, const wchar_t* kit_dir, const char* id) {
    return backup_create(kit_dir, id) ||
           MessageBoxW(owner, ED_BACKUP_FAILED, ED_TITLE, MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) == IDYES;
}

/* ---- going back ---- */

bool backup_restore(const wchar_t* kit_dir, const char* id, const wchar_t* stamp) {
    wchar_t path[PATH_CAP];
    Buffer files[FILE_COUNT];
    bool ok = true;
    memset(files, 0, sizeof files);
    /* read first: making room for the current version may remove this one */
    for (int i = 0; ok && i < FILE_COUNT; i++) {
        backup_path(path, kit_dir, id, stamp, EXTENSIONS[i]);
        if (file_exists(path)) ok = read_file(path, &files[i]);
    }
    ok = ok && files[0].data && backup_create(kit_dir, id);
    for (int i = 0; ok && i < FILE_COUNT; i++) {
        level_file(path, kit_dir, id, EXTENSIONS[i]);
        if (files[i].data)
            ok = write_file(path, files[i].data, files[i].size);
        else if (file_exists(path)) /* comes from the base city in that version */
            ok = delete_file(path);
    }
    for (int i = 0; i < FILE_COUNT; i++) buffer_free(&files[i]);
    return ok;
}
