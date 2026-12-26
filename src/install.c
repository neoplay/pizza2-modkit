/* The manifest in the game folder lists every file and folder the mod-kit created, with the hash
   of what was written. A file whose hash no longer matches was edited by the user and is left
   alone. Files that existed before are kept next to ours with BACKUP_SUFFIX. */
#include "install.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "messages.h"
#include "patch.h"

#define MANIFEST L"modkit-installed.txt"
#define BACKUP_SUFFIX L".pre-modkit"
/* Names used by the first releases, still recognised for upgrades. */
#define OLD_MANIFEST L"modkit-installiert.txt"
#define OLD_BACKUP_SUFFIX L".vor-modkit"
#define CRASH_REPORT L"modkit-crash.txt" /* written by the crash logger, src/crashlog */
#define SCRIPT_RELEASE_EXE L"pizza2_mod.exe"

typedef enum { ENTRY_FILE = 'N', ENTRY_FILE_WITH_BACKUP = 'B', ENTRY_DIRECTORY = 'D' } EntryKind;

typedef struct {
    wchar_t path[REL_CAP];
    uint64_t hash;
    EntryKind kind;
} Entry;

typedef struct {
    Entry* entries;
    int count;
} Manifest;

static void join(wchar_t* out, const wchar_t* game_dir, const wchar_t* path) {
    format_path(out, PATH_CAP, L"%ls\\%ls", game_dir, path);
}

/* ---- manifest ---- */

static bool is_safe_path(const wchar_t* path) {
    return *path && !wcsstr(path, L"..") && !wcschr(path, ':') && *path != '\\' && *path != '/';
}

static Entry* manifest_find(Manifest* manifest, const wchar_t* path) {
    for (int i = 0; i < manifest->count; i++)
        if (_wcsicmp(manifest->entries[i].path, path) == 0) return &manifest->entries[i];
    return NULL;
}

static Entry* manifest_add(Manifest* manifest, const wchar_t* path, EntryKind kind, uint64_t hash) {
    Entry* entry = manifest_find(manifest, path);
    if (entry) return entry;
    manifest->entries = realloc(manifest->entries, (size_t)(manifest->count + 1) * sizeof *manifest->entries);
    entry = &manifest->entries[manifest->count++];
    memset(entry, 0, sizeof *entry);
    wcsncpy(entry->path, path, REL_CAP - 1);
    entry->kind = kind;
    entry->hash = hash;
    return entry;
}

static void manifest_delete(Manifest* manifest, int index) {
    manifest->count--;
    memmove(&manifest->entries[index], &manifest->entries[index + 1],
            (size_t)(manifest->count - index) * sizeof *manifest->entries);
}

static void manifest_free(Manifest* manifest) {
    free(manifest->entries);
    memset(manifest, 0, sizeof *manifest);
}

static void rename_old_backups(const Manifest* manifest, const wchar_t* game_dir) {
    for (int i = 0; i < manifest->count; i++) {
        wchar_t path[PATH_CAP], from[PATH_CAP], to[PATH_CAP];
        if (manifest->entries[i].kind != ENTRY_FILE_WITH_BACKUP) continue;
        join(path, game_dir, manifest->entries[i].path);
        format_path(from, PATH_CAP, L"%ls" OLD_BACKUP_SUFFIX, path);
        format_path(to, PATH_CAP, L"%ls" BACKUP_SUFFIX, path);
        MoveFileW(from, to); /* fails harmlessly if already renamed */
    }
}

static bool manifest_load(Manifest* manifest, const wchar_t* game_dir) {
    wchar_t path[PATH_CAP];
    Buffer content;
    memset(manifest, 0, sizeof *manifest);
    join(path, game_dir, MANIFEST);
    bool old = false;
    if (!read_file(path, &content)) {
        join(path, game_dir, OLD_MANIFEST);
        if (!read_file(path, &content)) return false;
        old = true;
    }
    for (char* line = strtok((char*)content.data, "\r\n"); line; line = strtok(NULL, "\r\n")) {
        char kind;
        unsigned long long hash;
        int offset = 0;
        wchar_t name[REL_CAP];
        if (sscanf(line, "%c %llx %n", &kind, &hash, &offset) < 2 || offset == 0) continue;
        if (kind != ENTRY_FILE && kind != ENTRY_FILE_WITH_BACKUP && kind != ENTRY_DIRECTORY) continue;
        if (!MultiByteToWideChar(CP_UTF8, 0, line + offset, -1, name, REL_CAP) || !is_safe_path(name)) continue;
        manifest_add(manifest, name, (EntryKind)kind, hash);
    }
    buffer_free(&content);
    if (old) rename_old_backups(manifest, game_dir);
    return true;
}

bool is_mod_installed(const wchar_t* game_dir) {
    wchar_t path[PATH_CAP];
    join(path, game_dir, MANIFEST);
    if (file_exists(path)) return true;
    join(path, game_dir, OLD_MANIFEST);
    return file_exists(path);
}

static bool manifest_save(const Manifest* manifest, const wchar_t* game_dir) {
    wchar_t path[PATH_CAP], old_path[PATH_CAP];
    join(path, game_dir, MANIFEST);
    join(old_path, game_dir, OLD_MANIFEST);
    bool ok;
    if (manifest->count == 0) {
        ok = !file_exists(path) || delete_file(path);
    } else {
        size_t capacity = 200 + (size_t)manifest->count * (REL_CAP * 3 + 30);
        char* text = malloc(capacity);
        int size = snprintf(text, capacity, "# Created by Pizza2-Modkit and needed to remove the mod. Please keep.\r\n");
        for (int i = 0; i < manifest->count; i++) {
            const Entry* entry = &manifest->entries[i];
            char name[REL_CAP * 3];
            WideCharToMultiByte(CP_UTF8, 0, entry->path, -1, name, sizeof name, NULL, NULL);
            size += snprintf(text + size, capacity - (size_t)size, "%c %016llx %s\r\n", entry->kind,
                             (unsigned long long)entry->hash, name);
        }
        ok = write_file(path, text, (uint32_t)size);
        free(text);
    }
    if (ok) DeleteFileW(old_path);
    return ok;
}

static bool is_display_config(const wchar_t* path) { return _wcsicmp(path, DISPLAY_CONFIG_PATH) == 0; }

/* ---- rights ---- */

bool may_write(const wchar_t* game_dir) {
    wchar_t path[PATH_CAP];
    join(path, game_dir, MANIFEST);
    const DWORD attributes = GetFileAttributesW(path);
    if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_READONLY)) return false;
    join(path, game_dir, L"modkit-probe.tmp"); /* trying is the only reliable check */
    HANDLE probe = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (probe == INVALID_HANDLE_VALUE) return GetLastError() != ERROR_ACCESS_DENIED;
    CloseHandle(probe);
    return true;
}

/* ---- removing ---- */

/* Returns true once the entry needs no more attention, false if a file is locked. */
static bool remove_entry(const Entry* entry, const wchar_t* game_dir) {
    wchar_t path[PATH_CAP], backup[PATH_CAP];
    Buffer content;
    bool has_backup = entry->kind == ENTRY_FILE_WITH_BACKUP;
    join(path, game_dir, entry->path);
    format_path(backup, PATH_CAP, L"%ls" BACKUP_SUFFIX, path);
    if (file_exists(path)) {
        if (!read_file(path, &content)) {
            log_line(MSG_UNREADABLE, entry->path);
            return false;
        }
        bool edited = hash_bytes(content.data, content.size) != entry->hash && !is_display_config(entry->path);
        buffer_free(&content);
        if (edited) {
            log_line(MSG_KEPT_ON_REMOVE, entry->path);
            if (has_backup) log_line(MSG_ORIGINAL_BESIDE, entry->path, BACKUP_SUFFIX);
            return true;
        }
        if (!delete_file(path)) {
            log_line(MSG_DELETE_FAILED, entry->path);
            return false;
        }
    }
    if (has_backup && file_exists(backup) && !move_file(backup, path, false)) {
        log_line(MSG_RESTORE_FAILED, entry->path);
        return false;
    }
    return true;
}

/* Removes files that are not in `keep` (NULL removes all). Returns the number that failed. */
static int remove_files(Manifest* manifest, const wchar_t* game_dir, const Payload* keep) {
    int failures = 0;
    for (int i = manifest->count - 1; i >= 0; i--) {
        const Entry* entry = &manifest->entries[i];
        if (entry->kind == ENTRY_DIRECTORY || (keep && payload_contains(keep, entry->path))) continue;
        if (remove_entry(entry, game_dir))
            manifest_delete(manifest, i);
        else
            failures++;
    }
    return failures;
}

/* Parents are recorded before children, so walking backwards empties nested folders first. */
static void remove_empty_directories(Manifest* manifest, const wchar_t* game_dir) {
    for (int i = manifest->count - 1; i >= 0; i--) {
        wchar_t path[PATH_CAP];
        if (manifest->entries[i].kind != ENTRY_DIRECTORY) continue;
        join(path, game_dir, manifest->entries[i].path);
        if (RemoveDirectoryW(path) || !file_exists(path)) manifest_delete(manifest, i);
    }
}

bool remove_mod(const wchar_t* game_dir) {
    Manifest manifest;
    if (!manifest_load(&manifest, game_dir)) {
        log_line(MSG_NOT_INSTALLED);
        return true;
    }
    if (!may_write(game_dir)) {
        log_line(MSG_NO_RIGHTS);
        manifest_free(&manifest);
        return false;
    }
    int failures = remove_files(&manifest, game_dir, NULL);
    remove_empty_directories(&manifest, game_dir);
    wchar_t report[PATH_CAP];
    join(report, game_dir, CRASH_REPORT);
    DeleteFileW(report);
    if (failures == 0) {
        for (int i = 0; i < manifest.count; i++) log_line(MSG_DIR_NOT_EMPTY, manifest.entries[i].path);
        manifest.count = 0;
    }
    if (!manifest_save(&manifest, game_dir)) failures++;
    manifest_free(&manifest);
    if (failures)
        log_line(MSG_REMOVE_INCOMPLETE, failures);
    else
        log_line(MSG_REMOVED);
    return failures == 0;
}

/* ---- installing ---- */

static bool create_parents(Manifest* manifest, const wchar_t* game_dir, const wchar_t* file) {
    wchar_t relative[REL_CAP], path[PATH_CAP];
    wcscpy(relative, file);
    for (wchar_t* c = relative; *c; c++) {
        if (*c != '\\') continue;
        *c = 0;
        join(path, game_dir, relative);
        if (!file_exists(path)) {
            if (!CreateDirectoryW(path, NULL)) return false;
            manifest_add(manifest, relative, ENTRY_DIRECTORY, 0);
        }
        *c = '\\';
    }
    return true;
}

/* The first release was a set of scripts without a manifest. Its files must not be treated as the
   user's own, except where they differ from what those scripts wrote. */
static bool from_script_release(const PayloadFile* file, uint64_t existing_hash) {
    return existing_hash == file->hash || is_display_config(file->path) || _wcsicmp(file->path, WIDE_FRAME_PATH) == 0;
}

static void adopt_script_release(Manifest* manifest, const wchar_t* game_dir) {
    static const wchar_t* const executables[] = {SCRIPT_RELEASE_EXE, L"pizza2_wide.exe"};
    static const wchar_t* const directories[] = {L"daten", L"sprites", L"sprites\\maps", L"pictures", L"Backgrounds"};
    for (size_t i = 0; i < sizeof executables / sizeof *executables; i++) {
        wchar_t path[PATH_CAP];
        join(path, game_dir, executables[i]);
        DeleteFileW(path);
    }
    for (size_t i = 0; i < sizeof directories / sizeof *directories; i++)
        manifest_add(manifest, directories[i], ENTRY_DIRECTORY, 0);
    log_line(MSG_UPGRADED);
}

static bool back_up(const wchar_t* path, const wchar_t* relative) {
    wchar_t backup[PATH_CAP];
    format_path(backup, PATH_CAP, L"%ls" BACKUP_SUFFIX, path);
    if (file_exists(backup)) {
        log_line(MSG_OLD_BACKUP, relative, BACKUP_SUFFIX);
        return false;
    }
    if (!move_file(path, backup, false)) {
        log_line(MSG_BACKUP_FAILED, relative);
        return false;
    }
    log_line(MSG_BACKED_UP, relative);
    return true;
}

static bool install_file(Manifest* manifest, const wchar_t* game_dir, const PayloadFile* file, bool script_release) {
    wchar_t path[PATH_CAP];
    join(path, game_dir, file->path);
    if (!create_parents(manifest, game_dir, file->path)) {
        log_line(MSG_DIR_FAILED, file->path);
        return false;
    }
    bool exists = file_exists(path);
    uint64_t existing_hash = 0;
    if (exists) {
        Buffer content;
        if (!read_file(path, &content)) {
            log_line(MSG_UNREADABLE, file->path);
            return false;
        }
        existing_hash = hash_bytes(content.data, content.size);
        buffer_free(&content);
    }

    Entry* entry = manifest_find(manifest, file->path);
    if (entry && exists && existing_hash != entry->hash && existing_hash != file->hash && !is_display_config(file->path)) {
        log_line(MSG_KEPT_ON_INSTALL, file->path);
        return true;
    }
    if (!entry) {
        EntryKind kind = ENTRY_FILE;
        if (exists && !(script_release && from_script_release(file, existing_hash))) {
            if (!back_up(path, file->path)) return false;
            kind = ENTRY_FILE_WITH_BACKUP;
            exists = false;
        }
        entry = manifest_add(manifest, file->path, kind, file->hash);
        manifest_save(manifest, game_dir); /* a crash from here on can still be undone */
    }
    entry->hash = file->hash;
    if (exists && existing_hash == file->hash) return true;
    if (!write_file(path, file->content.data, file->content.size)) {
        log_line(MSG_WRITE_FAILED, file->path);
        return false;
    }
    return true;
}

bool install_mod(const wchar_t* game_dir, const wchar_t* kit_dir, const Options* options) {
    Payload payload;
    Manifest manifest;
    if (!may_write(game_dir)) {
        log_line(MSG_NO_RIGHTS);
        return false;
    }
    if (!payload_build(&payload, game_dir, kit_dir, options)) {
        payload_free(&payload);
        return false;
    }
    wchar_t marker[PATH_CAP];
    join(marker, game_dir, SCRIPT_RELEASE_EXE);
    bool script_release = !manifest_load(&manifest, game_dir) && file_exists(marker);

    bool ok = remove_files(&manifest, game_dir, &payload) == 0; /* features that were switched off */
    for (int i = 0; ok && i < payload.count; i++) ok = install_file(&manifest, game_dir, &payload.files[i], script_release);
    if (ok && script_release) adopt_script_release(&manifest, game_dir);
    if (ok) remove_empty_directories(&manifest, game_dir);
    if (!manifest_save(&manifest, game_dir)) {
        log_line(MSG_MANIFEST_FAILED);
        ok = false;
    }
    manifest_free(&manifest);
    payload_free(&payload);
    log_line(ok ? MSG_DONE : MSG_INSTALL_FAILED);
    return ok;
}
