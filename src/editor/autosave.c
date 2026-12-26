#include "autosave.h"

#include <stdlib.h>
#include <string.h>

#include "backup.h"

#define FOLDER L"unsaved"
enum { GROUND_SIZE = GROUND_WIDTH * GROUND_HEIGHT * 4 };

/* Of what was written last, to write only when something changed. */
static uint64_t written_map, written_ground;

bool autosave_write(const Document* document, const Assets* assets, const wchar_t* kit_dir) {
    wchar_t path[PATH_CAP];
    Buffer map;
    if (!document_changed(document)) return true;
    if (!map_save(&document->map, &assets->objects, &map)) return false;
    const uint64_t map_hash = hash_bytes(map.data, map.size);
    const uint64_t ground_hash = document->own_ground ? hash_bytes((const uint8_t*)document->ground, GROUND_SIZE) : 0;
    bool ok = true;
    if (map_hash != written_map || ground_hash != written_ground) {
        ok = backup_make_folder(kit_dir, document->id, FOLDER);
        if (ok && document->own_ground && ground_hash != written_ground) { /* plain pixels, as a TGA would take too long */
            backup_path(path, kit_dir, document->id, FOLDER, L"raw");
            ok = write_file(path, document->ground, GROUND_SIZE);
        }
        if (ok && document->own_ground && document->surfaces) {
            backup_path(path, kit_dir, document->id, FOLDER, L"sfc");
            ok = write_file(path, document->surfaces, (uint32_t)(document->map.columns * document->map.rows));
        }
        backup_path(path, kit_dir, document->id, FOLDER, L"iso"); /* last, as it is what autosave_found looks for */
        ok = ok && write_file(path, map.data, map.size);
        written_map = ok ? map_hash : 0;
        written_ground = ok ? ground_hash : 0;
    }
    buffer_free(&map);
    return ok;
}

void autosave_remove(const wchar_t* kit_dir, const char* id) {
    static const wchar_t* const extensions[] = {L"iso", L"raw", L"sfc"};
    wchar_t path[PATH_CAP];
    for (size_t i = 0; i < sizeof extensions / sizeof *extensions; i++) {
        backup_path(path, kit_dir, id, FOLDER, extensions[i]);
        DeleteFileW(path);
    }
    format_path(path, PATH_CAP, L"%ls\\levels\\backup\\%hs\\" FOLDER, kit_dir, id);
    RemoveDirectoryW(path);
    format_path(path, PATH_CAP, L"%ls\\levels\\backup\\%hs", kit_dir, id);
    RemoveDirectoryW(path); /* only if it is empty */
    written_map = written_ground = 0;
}

bool autosave_found(const wchar_t* kit_dir, const char* id, SYSTEMTIME* written) {
    wchar_t path[PATH_CAP];
    WIN32_FILE_ATTRIBUTE_DATA info;
    FILETIME local;
    backup_path(path, kit_dir, id, FOLDER, L"iso");
    return GetFileAttributesExW(path, GetFileExInfoStandard, &info) &&
           FileTimeToLocalFileTime(&info.ftLastWriteTime, &local) && FileTimeToSystemTime(&local, written);
}

bool autosave_recover(Document* document, const Assets* assets, const wchar_t* kit_dir) {
    wchar_t path[PATH_CAP];
    Buffer file, ground = {NULL, 0};
    Map map;
    backup_path(path, kit_dir, document->id, FOLDER, L"iso");
    if (!read_file(path, &file)) return false;
    bool ok = map_load(&map, &file, &assets->objects);
    buffer_free(&file);
    if (!ok) return false;
    backup_path(path, kit_dir, document->id, FOLDER, L"raw");
    const bool own_ground = file_exists(path);
    if (own_ground && (!read_file(path, &ground) || ground.size != GROUND_SIZE)) {
        buffer_free(&ground);
        map_free(&map);
        return false;
    }
    document_replace(document, map, own_ground ? (const uint32_t*)ground.data : NULL);
    buffer_free(&ground);
    backup_path(path, kit_dir, document->id, FOLDER, L"sfc");
    if (own_ground) document_load_surfaces(document, path);
    return true;
}
