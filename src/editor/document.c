#include "document.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../level.h"
#include "../messages.h"

/* ---- files ---- */

static void level_path(wchar_t* path, const wchar_t* kit_dir, const char* id, const wchar_t* extension) {
    format_path(path, PATH_CAP, L"%ls\\levels\\%hs.%ls", kit_dir, id, extension);
}

static char* to_utf8(const char* text, int size) {
    wchar_t* wide = calloc((size_t)size + 1, sizeof *wide);
    MultiByteToWideChar(CODEPAGE_GAME, 0, text, size, wide, size);
    char* result = calloc((size_t)size * 3 + 1, 1);
    WideCharToMultiByte(CP_UTF8, 0, wide, -1, result, size * 3 + 1, NULL, NULL);
    free(wide);
    return result;
}

static bool starts_with_key(const char* line, const char* key) {
    const size_t length = strlen(key);
    return strncmp(line, key, length) == 0 && (line[length] == ' ' || line[length] == '\t');
}

bool document_create(const wchar_t* kit_dir, const wchar_t* game_dir, const char* base, const char* id, const char* title) {
    Pak archive;
    Buffer file;
    char name[32];
    snprintf(name, sizeof name, "daten\\%s.ini", base);
    if (!pak_open(&archive, game_dir, L"main.pak")) return false;
    const bool found = pak_read_named(&archive, name, &file);
    pak_close(&archive);
    if (!found) return false;
    char* source = to_utf8((const char*)file.data, (int)file.size);
    buffer_free(&file);

    char* text = malloc(strlen(source) + strlen(title) + 200);
    int size = sprintf(text, "// BASE %s\r\n", base);
    for (const char* line = source; *line;) {
        const size_t length = strcspn(line, "\r\n");
        if (starts_with_key(line, "NAME"))
            size += sprintf(text + size, "NAME\t\t\"%s\"", title);
        else if (starts_with_key(line, "SHORT"))
            size += sprintf(text + size, "SHORT\t\t\"%s\"", id);
        else
            size += sprintf(text + size, "%.*s", (int)length, line);
        size += sprintf(text + size, "\r\n");
        line += length;
        if (*line == '\r') line++;
        if (*line == '\n') line++;
    }
    free(source);
    wchar_t path[PATH_CAP];
    format_path(path, PATH_CAP, L"%ls\\levels", kit_dir);
    CreateDirectoryW(path, NULL);
    level_path(path, kit_dir, id, L"txt");
    const bool ok = write_file(path, text, (uint32_t)size);
    if (!ok) log_line(MSG_WRITE_FAILED, path);
    free(text);
    return ok;
}

static bool load_ground(Assets* assets, const wchar_t* kit_dir, const Document* document, uint32_t* ground) {
    wchar_t path[PATH_CAP];
    char name[32];
    Buffer file;
    level_path(path, kit_dir, document->id, L"tga");
    if (file_exists(path)) {
        if (!read_file(path, &file)) return false;
    } else {
        snprintf(name, sizeof name, "backgrounds\\%s.tga", document->base);
        if (!pak_read_named(&assets->archive, name, &file)) return false;
    }
    const bool ok = ground_decode(&file, ground);
    buffer_free(&file);
    return ok;
}

bool document_open(Document* document, Assets* assets, const wchar_t* kit_dir, const wchar_t* game_dir, const char* id,
                   uint32_t* ground) {
    wchar_t path[PATH_CAP];
    Buffer file;
    memset(document, 0, sizeof *document);
    snprintf(document->id, sizeof document->id, "%s", id);
    level_path(path, kit_dir, id, L"txt");
    if (!read_file(path, &file)) {
        log_line(MSG_UNREADABLE, path);
        return false;
    }
    const char* text = (const char*)file.data;
    const bool described =
        level_read_base(text, document->base) && level_read_field(text, "NAME", document->title, TITLE_SIZE);
    buffer_free(&file);
    if (!described) {
        log_line(MSG_EDITOR_BAD_LEVEL, id);
        return false;
    }
    level_path(path, kit_dir, id, L"iso");
    if (!file_exists(path)) format_path(path, PATH_CAP, L"%ls\\Isokarten\\%hs.iso", game_dir, document->base);
    bool ok = read_file(path, &file);
    if (ok) {
        ok = map_load(&document->map, &file, &assets->objects);
        buffer_free(&file);
    }
    if (ok && !load_ground(assets, kit_dir, document, ground)) {
        map_free(&document->map);
        ok = false;
    }
    if (!ok) log_line(MSG_EDITOR_BAD_MAP, id);
    return ok;
}

bool document_save(Document* document, const Assets* assets, const wchar_t* kit_dir) {
    wchar_t path[PATH_CAP];
    Buffer file;
    level_path(path, kit_dir, document->id, L"iso");
    if (!map_save(&document->map, &assets->objects, &file)) return false;
    const bool ok = write_file(path, file.data, file.size);
    buffer_free(&file);
    if (ok)
        document->saved_position = document->history_position;
    else
        log_line(MSG_WRITE_FAILED, path);
    return ok;
}

/* ---- history ---- */

static void forget_steps(Document* document, int from) {
    for (int i = from; i < document->history_count; i++) {
        free(document->history[i].changes);
        free(document->history[i].network.nodes);
    }
    if (document->history_count > from) document->history_count = from;
}

void document_close(Document* document) {
    forget_steps(document, 0);
    free(document->history);
    map_free(&document->map);
    memset(document, 0, sizeof *document);
}

bool document_changed(const Document* document) { return document->history_position != document->saved_position; }

static bool same_tile(Tile a, Tile b) { return a.object == b.object && a.crossing == b.crossing; }

/* Drops the steps that were taken back and appends a new one. */
static Step* add_step(Document* document) {
    if (document->saved_position > document->history_position) document->saved_position = -1;
    forget_steps(document, document->history_position);
    document->history = realloc(document->history, (size_t)(document->history_count + 1) * sizeof *document->history);
    Step* step = &document->history[document->history_count++];
    memset(step, 0, sizeof *step);
    step->kind = -1;
    document->history_position++;
    return step;
}

static void swap_network(Document* document, Step* step) {
    if (step->kind < 0) return;
    const Network current = document->map.networks[step->kind];
    document->map.networks[step->kind] = step->network;
    step->network = current;
}

void document_apply_network(Document* document, int kind, Network network) {
    Step* step = add_step(document);
    step->kind = kind;
    step->network = network;
    swap_network(document, step);
}

void document_apply(Document* document, Change* changes, int count) {
    int real = 0;
    for (int i = 0; i < count; i++) {
        changes[i].before = document->map.tiles[changes[i].cell];
        if (!same_tile(changes[i].before, changes[i].after)) changes[real++] = changes[i];
    }
    if (real == 0) return;
    Step* step = add_step(document);
    step->count = real;
    step->changes = malloc((size_t)real * sizeof *step->changes);
    memcpy(step->changes, changes, (size_t)real * sizeof *step->changes);
    for (int i = 0; i < real; i++) document->map.tiles[changes[i].cell] = changes[i].after;
}

const Step* document_undo(Document* document) {
    if (document->history_position == 0) return NULL;
    Step* step = &document->history[--document->history_position];
    swap_network(document, step);
    for (int i = step->count - 1; i >= 0; i--) document->map.tiles[step->changes[i].cell] = step->changes[i].before;
    return step;
}

const Step* document_redo(Document* document) {
    if (document->history_position == document->history_count) return NULL;
    Step* step = &document->history[document->history_position++];
    swap_network(document, step);
    for (int i = 0; i < step->count; i++) document->map.tiles[step->changes[i].cell] = step->changes[i].after;
    return step;
}
