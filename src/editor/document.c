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

static bool load_ground(Assets* assets, const wchar_t* kit_dir, Document* document, uint32_t* ground) {
    wchar_t path[PATH_CAP];
    char name[32];
    Buffer file;
    level_path(path, kit_dir, document->id, L"tga");
    if (file_exists(path)) {
        if (!read_file(path, &file)) return false;
        document->own_ground = true;
    } else {
        snprintf(name, sizeof name, "backgrounds\\%s.tga", document->base);
        if (!pak_read_named(&assets->archive, name, &file)) return false;
    }
    const bool ok = ground_decode(&file, ground);
    buffer_free(&file);
    return ok;
}

void document_load_surfaces(Document* document, const wchar_t* path) {
    Buffer file;
    const uint32_t cells = (uint32_t)(document->map.columns * document->map.rows);
    if (!file_exists(path) || !read_file(path, &file)) return;
    bool ok = file.size == cells;
    for (uint32_t i = 0; ok && i < cells; i++) ok = file.data[i] < SURFACE_COUNT;
    if (ok) {
        document->surfaces = malloc(cells);
        memcpy(document->surfaces, file.data, cells);
    }
    buffer_free(&file);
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
    document->ground = ground;
    if (ok && !load_ground(assets, kit_dir, document, ground)) {
        map_free(&document->map);
        ok = false;
    }
    if (!ok) log_line(MSG_EDITOR_BAD_MAP, id);
    if (ok && document->own_ground) {
        level_path(path, kit_dir, id, L"sfc");
        document_load_surfaces(document, path);
    }
    return ok;
}

void document_find_surfaces(Document* document, const GroundSource* source) {
    const size_t cells = (size_t)document->map.columns * document->map.rows;
    if (document->surfaces) return;
    document->surfaces = malloc(cells);
    if (document->own_ground)
        surfaces_find(&document->map, document->ground, document->surfaces);
    else
        memcpy(document->surfaces, source->surfaces, cells);
}

static bool save_ground(const Document* document, const wchar_t* kit_dir, wchar_t* path) {
    Buffer file;
    level_path(path, kit_dir, document->id, L"tga");
    if (!ground_encode(document->ground, &file)) return false;
    bool ok = write_file(path, file.data, file.size);
    buffer_free(&file);
    if (ok && document->surfaces) {
        level_path(path, kit_dir, document->id, L"sfc");
        ok = write_file(path, document->surfaces, (uint32_t)(document->map.columns * document->map.rows));
    }
    return ok;
}

bool document_save(Document* document, const Assets* assets, const wchar_t* kit_dir, const Buffer* preview) {
    wchar_t path[PATH_CAP];
    Buffer file;
    level_path(path, kit_dir, document->id, L"iso");
    if (!map_save(&document->map, &assets->objects, &file)) return false;
    bool ok = write_file(path, file.data, file.size);
    buffer_free(&file);
    if (ok && document->own_ground) ok = save_ground(document, kit_dir, path);
    if (ok) {
        level_path(path, kit_dir, document->id, L"spr");
        ok = write_file(path, preview->data, preview->size);
    }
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
        ground_change_free(&document->history[i].ground);
    }
    if (document->history_count > from) document->history_count = from;
}

void document_close(Document* document) {
    forget_steps(document, 0);
    free(document->history);
    free(document->surfaces);
    map_free(&document->map);
    memset(document, 0, sizeof *document);
}

void document_replace(Document* document, Map map, const uint32_t* ground) {
    forget_steps(document, 0);
    free(document->surfaces);
    document->surfaces = NULL;
    map_free(&document->map);
    document->map = map;
    if (ground) {
        memcpy(document->ground, ground, (size_t)GROUND_WIDTH * GROUND_HEIGHT * sizeof *ground);
        document->own_ground = true;
    }
    document->history_position = 0;
    document->saved_position = -1;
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

static void swap_other_states(Document* document, Step* step) {
    ground_change_swap(&step->ground, document->ground, document->surfaces);
    if (step->kind < 0) return;
    const Network current = document->map.networks[step->kind];
    document->map.networks[step->kind] = step->network;
    step->network = current;
}

void document_clear(Document* document) {
    Map* map = &document->map;
    for (int cell = 0; cell < map->columns * map->rows; cell++) map->tiles[cell] = (Tile){NO_OBJECT, false};
    for (int i = 0; i < NETWORK_COUNT; i++) map->networks[i].count = 0;
    forget_steps(document, 0);
    document->history_position = 0;
}

void document_apply_network(Document* document, int kind, Network network) {
    Step* step = add_step(document);
    step->kind = kind;
    step->network = network;
    swap_other_states(document, step);
}

/* Keeps those changes that change something, and makes them. */
static void make_changes(Document* document, Step* step, Change* changes, int count) {
    step->changes = malloc(((size_t)count + 1) * sizeof *step->changes);
    for (int i = 0; i < count; i++) {
        changes[i].before = document->map.tiles[changes[i].cell];
        if (same_tile(changes[i].before, changes[i].after)) continue;
        step->changes[step->count++] = changes[i];
        document->map.tiles[changes[i].cell] = changes[i].after;
    }
}

void document_apply(Document* document, Change* changes, int count) {
    int i = 0;
    while (i < count && same_tile(document->map.tiles[changes[i].cell], changes[i].after)) i++;
    if (i < count) make_changes(document, add_step(document), changes, count);
}

/* Pictures need a lot of memory, so the oldest steps are given up at some point. */
static void limit_history(Document* document) {
    enum { MAX_PATCHES = 24000 }; /* about 200 MB */
    int patches = 0, first = document->history_count;
    while (first > 0 && patches + document->history[first - 1].ground.count <= MAX_PATCHES)
        patches += document->history[--first].ground.count;
    first = min(first, document->history_count - 1);
    if (first <= 0) return;
    for (int i = 0; i < first; i++) {
        free(document->history[i].changes);
        free(document->history[i].network.nodes);
        ground_change_free(&document->history[i].ground);
    }
    document->history_count -= first;
    document->history_position -= first;
    document->saved_position = document->saved_position < first ? -1 : document->saved_position - first;
    memmove(document->history, document->history + first, (size_t)document->history_count * sizeof *document->history);
}

void document_apply_ground(Document* document, GroundChange ground, Change* changes, int count) {
    Step* step = add_step(document);
    step->ground = ground;
    make_changes(document, step, changes, count);
    document->own_ground = document->own_ground || ground.count > 0;
    limit_history(document);
}

const Step* document_undo(Document* document) {
    if (document->history_position == 0) return NULL;
    Step* step = &document->history[--document->history_position];
    swap_other_states(document, step);
    for (int i = step->count - 1; i >= 0; i--) document->map.tiles[step->changes[i].cell] = step->changes[i].before;
    return step;
}

const Step* document_redo(Document* document) {
    if (document->history_position == document->history_count) return NULL;
    Step* step = &document->history[document->history_position++];
    swap_other_states(document, step);
    for (int i = 0; i < step->count; i++) document->map.tiles[step->changes[i].cell] = step->changes[i].after;
    return step;
}
