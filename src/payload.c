#include "payload.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "messages.h"
#include "pages.h"
#include "pak.h"
#include "patch.h"
#include "pause.h"
#include "room.h"

#define CODEPAGE_GAME 1252
#define MAX_TITLE 14 /* longer names are cut off in the HUD */

static const char* const CITIES[] = {"ber", "lon", "mad", "mos", "par", "rio", "rom", "syd", "tok", "yor"};

static const char SCALER_CONFIG[] =
    "[ddraw]\r\nwidth=0\r\nheight=0\r\nfullscreen=true\r\nwindowed=true\r\nmaintas=true\r\nadjmouse=true\r\n"
    "renderer=auto\r\nshader=\r\nnonexclusive=true\r\nsinglecpu=true\r\nsavesettings=0\r\n";

/* Takes ownership of `content`. A file added twice replaces the earlier one. */
static void add_file(Payload* payload, const wchar_t* path, Buffer content) {
    PayloadFile* file = NULL;
    for (int i = 0; i < payload->count; i++)
        if (_wcsicmp(payload->files[i].path, path) == 0) file = &payload->files[i];
    if (file) {
        buffer_free(&file->content);
    } else {
        payload->files = realloc(payload->files, (size_t)(payload->count + 1) * sizeof *payload->files);
        file = &payload->files[payload->count++];
        memset(file, 0, sizeof *file);
        wcsncpy(file->path, path, REL_CAP - 1);
    }
    file->content = content;
    file->hash = hash_bytes(content.data, content.size);
}

bool payload_contains(const Payload* payload, const wchar_t* path) {
    for (int i = 0; i < payload->count; i++)
        if (_wcsicmp(payload->files[i].path, path) == 0) return true;
    return false;
}

void payload_free(Payload* payload) {
    for (int i = 0; i < payload->count; i++) buffer_free(&payload->files[i].content);
    free(payload->files);
    payload->files = NULL;
    payload->count = 0;
}

/* The options page shows a picture of the current city, which the widescreen executable looks up as op_wide.<id>.spr. */
static bool add_wide_pause_picture(Payload* payload, Pak* main_pak, const char* city, const wchar_t* id, int width) {
    char source[REL_CAP];
    wchar_t target[REL_CAP];
    Buffer original, wide;
    snprintf(source, sizeof source, "sprites\\op_back.%s.spr", city);
    bool ok = pak_read_named(main_pak, source, &original);
    if (ok) {
        ok = widen_pause_picture(&original, width - ORIGINAL_WIDTH, &wide);
        buffer_free(&original);
    }
    if (ok) {
        format_path(target, REL_CAP, L"sprites\\op_wide.%ls.spr", id);
        add_file(payload, target, wide);
    } else {
        log_line(MSG_PAGE_FAILED);
    }
    return ok;
}

/* ---- corrected texts ---- */

/* The game ships UPDATE.PAK but never opens it. */
static bool add_texts(Payload* payload, const wchar_t* game_dir) {
    Pak update;
    if (!pak_open(&update, game_dir, L"UPDATE.PAK")) {
        log_line(MSG_TEXTS_SKIPPED);
        return true;
    }
    int count = 0;
    bool ok = true;
    for (uint32_t i = 0; ok && i < update.count; i++) {
        const char* path = pak_entry_name(&update, i);
        const char* slash = strrchr(path, '\\');
        const char* name = slash ? slash + 1 : path;
        size_t length = strlen(name);
        wchar_t wide_name[REL_CAP], target[REL_CAP];
        if (length < 5 || _stricmp(name + length - 4, ".txt") != 0 || _stricmp(name, "mission.txt") == 0) continue;
        if (!MultiByteToWideChar(CODEPAGE_GAME, 0, name, -1, wide_name, REL_CAP)) continue;
        if (wcspbrk(wide_name, L"/:*?\"<>|") || wcsstr(wide_name, L"..")) continue;
        Buffer content;
        ok = pak_read(&update, i, &content);
        if (!ok) break;
        format_path(target, REL_CAP, L"daten\\%ls", wide_name);
        add_file(payload, target, content);
        count++;
    }
    pak_close(&update);
    log_line(MSG_TEXTS, count);
    return ok;
}

/* ---- custom levels ---- */

static bool is_original_city(const char* id) {
    for (size_t i = 0; i < sizeof CITIES / sizeof *CITIES; i++)
        if (strcmp(id, CITIES[i]) == 0) return true;
    return false;
}

/* Reads the quoted value of a line such as: NAME "Berlin" */
static bool read_field(const char* text, const char* key, char* out, size_t capacity) {
    size_t key_length = strlen(key);
    for (const char* line = text; line; line = strchr(line, '\n')) {
        if (*line == '\n') line++;
        if (strncmp(line, key, key_length) != 0 || (line[key_length] != ' ' && line[key_length] != '\t')) continue;
        size_t line_length = strcspn(line, "\r\n");
        const char* start = memchr(line, '"', line_length);
        if (!start) return false;
        start++;
        const char* stop = memchr(start, '"', line_length - (size_t)(start - line));
        if (!stop || (size_t)(stop - start) >= capacity) return false;
        memcpy(out, start, (size_t)(stop - start));
        out[stop - start] = 0;
        return true;
    }
    return false;
}

/* Reads the city id of the "// BASE ber" line. "BASIS" was used by the first releases. */
static bool read_base_city(const char* text, char base[4]) {
    const char* line = strstr(text, "// BASE ");
    size_t skip = 8;
    if (!line) {
        line = strstr(text, "// BASIS ");
        skip = 9;
    }
    if (!line) return false;
    strncpy(base, line + skip, 3);
    base[3] = 0;
    return is_original_city(base);
}

/* Converts UTF-8 to the game's code page with CRLF line ends. */
static bool encode_for_game(const char* text, int size, Buffer* out) {
    int wide_size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, size, NULL, 0);
    if (wide_size == 0) return false;
    wchar_t* wide = malloc((size_t)wide_size * sizeof *wide);
    MultiByteToWideChar(CP_UTF8, 0, text, size, wide, wide_size);
    int narrow_size = WideCharToMultiByte(CODEPAGE_GAME, 0, wide, wide_size, NULL, 0, NULL, NULL);
    char* narrow = malloc((size_t)narrow_size);
    WideCharToMultiByte(CODEPAGE_GAME, 0, wide, wide_size, narrow, narrow_size, NULL, NULL);
    free(wide);
    out->data = malloc((size_t)narrow_size * 2);
    out->size = 0;
    for (int i = 0; i < narrow_size; i++) {
        if (narrow[i] == '\r') continue;
        if (narrow[i] == '\n') out->data[out->size++] = '\r';
        out->data[out->size++] = (uint8_t)narrow[i];
    }
    free(narrow);
    return true;
}

static bool valid_level_id(const wchar_t* id, char narrow[4]) {
    if (wcslen(id) != 3) {
        log_line(MSG_LEVEL_NAME_LENGTH, id);
        return false;
    }
    for (int i = 0; i < 3; i++) {
        if (!((id[i] >= 'a' && id[i] <= 'z') || (id[i] >= '0' && id[i] <= '9'))) {
            log_line(MSG_LEVEL_NAME_CHARS, id);
            return false;
        }
        narrow[i] = (char)id[i];
    }
    narrow[3] = 0;
    if (is_original_city(narrow)) {
        log_line(MSG_LEVEL_NAME_TAKEN, id);
        return false;
    }
    return true;
}

/* Copies map, preview, names and pictures of the base city under the level's id. */
static bool add_level_assets(Payload* payload, const wchar_t* id, const char* base, const wchar_t* game_dir, Pak* main_pak,
                             Pak* iso_pak, int width) {
    enum { FROM_PAK = 4, ASSETS = 5 };
    const struct {
        Pak* pak;
        const char* source;
        const wchar_t* target;
    } assets[ASSETS] = {
        {main_pak, "daten\\names_%s.txt", L"daten\\names_%ls.txt"},
        {main_pak, "sprites\\maps\\%s.spr", L"sprites\\maps\\%ls.spr"},
        {main_pak, "sprites\\op_back.%s.spr", L"sprites\\op_back.%ls.spr"},
        {iso_pak, "backgrounds\\%s.tga", L"Backgrounds\\%ls.tga"},
        {NULL, NULL, L"Isokarten\\%ls.iso"},
    };
    Buffer content[ASSETS] = {{NULL, 0}};
    bool ok = true;
    for (int i = 0; ok && i < FROM_PAK; i++) {
        char source[REL_CAP];
        snprintf(source, sizeof source, assets[i].source, base);
        ok = pak_read_named(assets[i].pak, source, &content[i]);
    }
    if (ok) {
        wchar_t map[PATH_CAP];
        format_path(map, PATH_CAP, L"%ls\\Isokarten\\%hs.iso", game_dir, base);
        ok = read_file(map, &content[FROM_PAK]);
        if (!ok) log_line(MSG_LEVEL_MAP_MISSING, base);
    }
    for (int i = 0; i < ASSETS; i++) {
        wchar_t target[REL_CAP];
        format_path(target, REL_CAP, assets[i].target, id);
        if (ok)
            add_file(payload, target, content[i]);
        else
            buffer_free(&content[i]);
    }
    return ok && (width == ORIGINAL_WIDTH || add_wide_pause_picture(payload, main_pak, base, id, width));
}

static bool add_level(Payload* payload, const wchar_t* file, const wchar_t* id, const wchar_t* game_dir, Pak* main_pak,
                      Pak* iso_pak, int width) {
    char narrow_id[4], base[4], short_name[64], title[128];
    Buffer source, encoded = {NULL, 0};
    if (!valid_level_id(id, narrow_id)) return false;
    if (!read_file(file, &source)) {
        log_line(MSG_LEVEL_UNREADABLE, id);
        return false;
    }
    const char* text = (const char*)source.data;
    int size = (int)source.size;
    if (size >= 3 && memcmp(text, "\xef\xbb\xbf", 3) == 0) {
        text += 3;
        size -= 3;
    }
    bool ok = false;
    if (!read_base_city(text, base))
        log_line(MSG_LEVEL_BASE, id);
    else if (!read_field(text, "SHORT", short_name, sizeof short_name) || strcmp(short_name, narrow_id) != 0)
        log_line(MSG_LEVEL_SHORT, id, id);
    else if (!read_field(text, "NAME", title, sizeof title))
        log_line(MSG_LEVEL_TITLE, id);
    else if (!encode_for_game(text, size, &encoded))
        log_line(MSG_LEVEL_ENCODING, id);
    else
        ok = add_level_assets(payload, id, base, game_dir, main_pak, iso_pak, width);
    buffer_free(&source);
    if (!ok) {
        buffer_free(&encoded);
        return false;
    }
    wchar_t target[REL_CAP];
    format_path(target, REL_CAP, L"daten\\%ls.ini", id);
    add_file(payload, target, encoded);
    if (strlen(title) > MAX_TITLE) log_line(MSG_LEVEL_LONG_TITLE, id);
    return true;
}

/* The game lists loose cities before archived ones and derives sounds from the position in that
   list. Loose copies of the original cities keep them first and in order. */
static void add_original_cities(Payload* payload, Pak* main_pak) {
    for (size_t i = 0; i < sizeof CITIES / sizeof *CITIES; i++) {
        char source[REL_CAP];
        wchar_t target[REL_CAP];
        Buffer content;
        snprintf(source, sizeof source, "daten\\%s.ini", CITIES[i]);
        format_path(target, REL_CAP, L"daten\\%hs.ini", CITIES[i]);
        if (pak_read_named(main_pak, source, &content)) add_file(payload, target, content);
    }
}

static void add_levels(Payload* payload, const wchar_t* game_dir, const wchar_t* kit_dir, Pak* main_pak, int width) {
    wchar_t path[PATH_CAP], id[MAX_PATH];
    WIN32_FIND_DATAW found;
    Pak iso_pak;
    int count = 0;
    format_path(path, PATH_CAP, L"%ls\\levels\\*.txt", kit_dir);
    HANDLE search = FindFirstFileW(path, &found);
    if (search != INVALID_HANDLE_VALUE) {
        if (pak_open(&iso_pak, game_dir, L"iso.pak")) {
            do {
                wcscpy(id, found.cFileName);
                wchar_t* extension = wcsrchr(id, '.');
                if (extension) *extension = 0;
                _wcslwr(id);
                format_path(path, PATH_CAP, L"%ls\\levels\\%ls", kit_dir, found.cFileName);
                if (add_level(payload, path, id, game_dir, main_pak, &iso_pak, width)) count++;
            } while (FindNextFileW(search, &found));
            pak_close(&iso_pak);
        }
        FindClose(search);
    }
    if (count > 0) add_original_cities(payload, main_pak);
    log_line(MSG_LEVELS, count);
}

/* ---- picture ---- */

static bool add_wide_frame(Payload* payload, Pak* main_pak, int width) {
    Buffer original, wide;
    bool ok = pak_read_named(main_pak, FRAME_SPRITE, &original);
    if (ok) {
        ok = widen_frame_sprite(&original, width, &wide);
        buffer_free(&original);
    }
    if (ok)
        add_file(payload, WIDE_FRAME_PATH, wide);
    else
        log_line(MSG_FRAME_FAILED);
    return ok;
}

static bool add_wide_page(Payload* payload, Pak* main_pak, int width, const char* source, const wchar_t* target,
                          bool (*widen)(const Buffer*, int, Buffer*)) {
    Buffer original, wide;
    bool ok = pak_read_named(main_pak, source, &original);
    if (ok) {
        ok = widen(&original, width, &wide);
        buffer_free(&original);
    }
    if (ok)
        add_file(payload, target, wide);
    else
        log_line(MSG_PAGE_FAILED);
    return ok;
}

static bool widen_view_picture(const Buffer* original, int width, Buffer* out) {
    return widen_building_site(original, width - ORIGINAL_WIDTH, out);
}

static bool add_wide_pages(Payload* payload, Pak* main_pak, int width) {
    static const struct {
        const char* source;
        const wchar_t* target;
        bool (*widen)(const Buffer*, int, Buffer*);
    } pages[] = {
        {RECIPE_PAGE, WIDE_RECIPE_PAGE_PATH, widen_recipe_page},
        {STATISTICS_PAGE, WIDE_STATISTICS_PAGE_PATH, widen_statistics_page},
        {LOADING_PICTURE, WIDE_LOADING_PICTURE_PATH, centre_loading_picture},
        {"pictures\\Bauhintergrund_mittel.tga", L"pictures\\BUILDSITE_WIDE_MITTEL.tga", widen_view_picture},
        {"pictures\\Bauhintergrund_gross.tga", L"pictures\\BUILDSITE_WIDE_GROSS.tga", widen_view_picture},
    };
    for (size_t i = 0; i < sizeof pages / sizeof *pages; i++)
        if (!add_wide_page(payload, main_pak, width, pages[i].source, pages[i].target, pages[i].widen)) return false;
    return true;
}

/* These keep their names. The original executable prefers the ones in the archive. */
static bool add_wide_rooms(Payload* payload, const wchar_t* game_dir, int width) {
    static const char* const sizes[] = {"klein", "mittel", "gross"};
    static const char* const styles[] = {"edel", "einf", "mode", "roh", "rust"};
    Pak iso_pak;
    bool ok = pak_open(&iso_pak, game_dir, L"iso.pak");
    if (!ok) return false;
    for (size_t i = 0; ok && i < sizeof sizes / sizeof *sizes * (sizeof styles / sizeof *styles); i++) {
        const size_t style_count = sizeof styles / sizeof *styles;
        char name[REL_CAP];
        wchar_t path[REL_CAP];
        Buffer original, wide;
        bool needed = false;
        snprintf(name, sizeof name, "isodaten\\sprites\\filiale_%s_%s_back.spr", sizes[i / style_count],
                 styles[i % style_count]);
        ok = pak_read_named(&iso_pak, name, &original);
        if (!ok) break;
        ok = widen_room(&original, width - ORIGINAL_WIDTH + ORIGINAL_VIEW_WIDTH, &needed, &wide);
        buffer_free(&original);
        if (ok && needed) {
            format_path(path, REL_CAP, L"%hs", name);
            add_file(payload, path, wide);
        }
    }
    pak_close(&iso_pak);
    if (!ok) log_line(MSG_PAGE_FAILED);
    return ok;
}

static bool add_wide_pictures(Payload* payload, const wchar_t* game_dir, Pak* main_pak, int width) {
    bool ok = add_wide_frame(payload, main_pak, width) && add_wide_pages(payload, main_pak, width) &&
              add_wide_rooms(payload, game_dir, width);
    for (size_t i = 0; ok && i < sizeof CITIES / sizeof *CITIES; i++) {
        wchar_t id[4];
        format_path(id, 4, L"%hs", CITIES[i]);
        ok = add_wide_pause_picture(payload, main_pak, CITIES[i], id, width);
    }
    return ok;
}

static bool add_scaler(Payload* payload, const wchar_t* kit_dir) {
    wchar_t path[PATH_CAP];
    Buffer library, config;
    format_path(path, PATH_CAP, L"%ls\\cnc-ddraw\\ddraw.dll", kit_dir);
    if (!read_file(path, &library)) {
        log_line(MSG_SCALER_MISSING);
        return false;
    }
    add_file(payload, L"ddraw.dll", library);
    config.size = sizeof SCALER_CONFIG - 1;
    config.data = malloc(config.size);
    memcpy(config.data, SCALER_CONFIG, config.size);
    add_file(payload, L"ddraw.ini", config);
    return true;
}

/* The library is a resource of this program, see app.rc. */
static bool add_crash_logger(Payload* payload) {
    HRSRC resource = FindResourceW(NULL, MAKEINTRESOURCEW(2), (LPCWSTR)RT_RCDATA);
    HGLOBAL loaded = resource ? LoadResource(NULL, resource) : NULL;
    const void* data = loaded ? LockResource(loaded) : NULL;
    if (!data) return false;
    Buffer content = {NULL, SizeofResource(NULL, resource)};
    content.data = malloc(content.size);
    memcpy(content.data, data, content.size);
    wchar_t path[REL_CAP];
    format_path(path, REL_CAP, L"%hs", CRASH_LOG_LIBRARY);
    add_file(payload, path, content);
    return true;
}

bool payload_build(Payload* payload, const wchar_t* game_dir, const wchar_t* kit_dir, const Options* options) {
    wchar_t path[PATH_CAP];
    Buffer exe;
    Pak main_pak;
    int width = options->widescreen ? picture_width(options->screen_width, options->screen_height) : ORIGINAL_WIDTH;
    memset(payload, 0, sizeof *payload);

    format_path(path, PATH_CAP, L"%ls\\pizza2.exe", game_dir);
    if (!read_file(path, &exe)) {
        log_line(MSG_NO_GAME);
        return false;
    }
    if (!patch_executable(&exe, width, options->reverse_drag, options->crash_log)) {
        log_line(MSG_UNKNOWN_EXE);
        buffer_free(&exe);
        return false;
    }
    add_file(payload, MOD_EXE, exe);
    if (options->crash_log && !add_crash_logger(payload)) return false;

    if (!pak_open(&main_pak, game_dir, L"main.pak")) return false;
    bool ok = width == ORIGINAL_WIDTH || add_wide_pictures(payload, game_dir, &main_pak, width);
    if (ok && options->texts) ok = add_texts(payload, game_dir);
    if (ok && options->levels) add_levels(payload, game_dir, kit_dir, &main_pak, width);
    pak_close(&main_pak);
    if (ok && options->scaling) ok = add_scaler(payload, kit_dir);
    if (ok) log_line(MSG_PICTURE, options->screen_width, options->screen_height, width);
    return ok;
}
