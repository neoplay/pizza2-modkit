#include "payload.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "level.h"
#include "messages.h"
#include "pages.h"
#include "pak.h"
#include "patch.h"
#include "pause.h"
#include "room.h"

#define MAX_TITLE 14 /* longer names are cut off in the HUD */

/* The whole screen is a window without borders. Alt+Enter changes between both. devmode: the mouse can leave the window. */
static const char DISPLAY_CONFIG[] =
    "[ddraw]\r\nwidth=%d\r\nheight=%d\r\nposX=%d\r\nposY=%d\r\nfullscreen=%s\r\nwindowed=true\r\nmaintas=true\r\n"
    "adjmouse=true\r\nrenderer=auto\r\nshader=\r\nnonexclusive=true\r\nsinglecpu=true\r\nresizable=true\r\n"
    "toggle_borderless=true\r\ndevmode=%s\r\nsavesettings=%d\r\n";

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

/* Files made with the map editor lie next to the description of the level. */
static bool read_own_file(const wchar_t* kit_dir, const wchar_t* id, const wchar_t* extension, Buffer* out) {
    wchar_t path[PATH_CAP];
    format_path(path, PATH_CAP, L"%ls\\levels\\%ls.%ls", kit_dir, id, extension);
    return file_exists(path) && read_file(path, out);
}

/* Names, map, small map and ground picture come from the level itself if it has them. Everything else, and what is missing,
   is copied from the base city. */
static bool add_level_assets(Payload* payload, const wchar_t* id, const char* base, const wchar_t* game_dir,
                             const wchar_t* kit_dir, Pak* main_pak, Pak* iso_pak, int width) {
    enum { NAMES = 0, PREVIEW = 1, GROUND = 3, FROM_PAK = 4, ASSETS = 5 };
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
    Buffer content[ASSETS] = {{NULL, 0}}, own_names;
    bool ok = true;
    for (int i = 0; ok && i < FROM_PAK; i++) {
        char source[REL_CAP];
        if (i == NAMES && read_own_file(kit_dir, id, L"nam", &own_names)) {
            ok = level_encode((const char*)own_names.data, (int)own_names.size, &content[i]);
            buffer_free(&own_names);
            if (!ok) log_line(MSG_LEVEL_ENCODING, id);
            continue;
        }
        if (i == PREVIEW && read_own_file(kit_dir, id, L"spr", &content[i])) continue;
        if (i == GROUND && read_own_file(kit_dir, id, L"tga", &content[i])) continue;
        snprintf(source, sizeof source, assets[i].source, base);
        ok = pak_read_named(assets[i].pak, source, &content[i]);
    }
    if (ok && !read_own_file(kit_dir, id, L"iso", &content[FROM_PAK])) {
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

static bool add_level(Payload* payload, const wchar_t* file, const wchar_t* id, const wchar_t* game_dir,
                      const wchar_t* kit_dir, Pak* main_pak, Pak* iso_pak, int width) {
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
    if (!level_read_base(text, base))
        log_line(MSG_LEVEL_BASE, id);
    else if (!level_read_field(text, "SHORT", short_name, sizeof short_name) || strcmp(short_name, narrow_id) != 0)
        log_line(MSG_LEVEL_SHORT, id, id);
    else if (!level_read_field(text, "NAME", title, sizeof title))
        log_line(MSG_LEVEL_TITLE, id);
    else if (!level_encode(text, size, &encoded))
        log_line(MSG_LEVEL_ENCODING, id);
    else
        ok = add_level_assets(payload, id, base, game_dir, kit_dir, main_pak, iso_pak, width);
    buffer_free(&source);
    if (!ok) {
        buffer_free(&encoded);
        return false;
    }
    wchar_t target[REL_CAP];
    level_mark_base(&encoded, base);
    format_path(target, REL_CAP, L"daten\\%ls.ini", id);
    add_file(payload, target, encoded);
    if (strlen(title) > MAX_TITLE) log_line(MSG_LEVEL_LONG_TITLE, id);
    if (strcmp(narrow_id, CITIES[CITY_COUNT - 1]) < 0) log_line(MSG_LEVEL_ORDER, id); /* see add_original_cities */
    return true;
}

/* The game lists loose cities before archived ones and derives sounds from the position in that
   list. Loose copies of the original cities keep them first and in order. */
static void add_original_cities(Payload* payload, Pak* main_pak) {
    for (size_t i = 0; i < CITY_COUNT; i++) {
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
                if (add_level(payload, path, id, game_dir, kit_dir, main_pak, &iso_pak, width)) count++;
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
    for (size_t i = 0; ok && i < CITY_COUNT; i++) {
        wchar_t id[4];
        format_path(id, 4, L"%hs", CITIES[i]);
        ok = add_wide_pause_picture(payload, main_pak, CITIES[i], id, width);
    }
    return ok;
}

enum { CENTERED = -32000 }; /* for cnc-ddraw */
typedef struct {
    int width, height, x, y;
} WindowPlace;

/* Where the player left the window, or in the middle of the screen, enlarged in steps of a half. */
static WindowPlace window_place(const wchar_t* game_dir, const Options* options, int picture) {
    enum { HEIGHT = 600, FRAME = 100 /* taskbar and title */ };
    static const wchar_t section[] = L"ddraw";
    wchar_t path[PATH_CAP], fullscreen[8];
    format_path(path, PATH_CAP, L"%ls\\" DISPLAY_CONFIG_PATH, game_dir);
    const WindowPlace left = {(int)GetPrivateProfileIntW(section, L"width", 0, path),
                              (int)GetPrivateProfileIntW(section, L"height", 0, path),
                              (int)GetPrivateProfileIntW(section, L"posX", CENTERED, path),
                              (int)GetPrivateProfileIntW(section, L"posY", CENTERED, path)};
    GetPrivateProfileStringW(section, L"fullscreen", L"true", fullscreen, 8, path);
    if (_wcsicmp(fullscreen, L"false") == 0 && left.height >= HEIGHT / 2 &&
        abs(left.height * picture / HEIGHT - left.width) <= left.width / 10) /* not from a picture of another shape */
        return left;
    int halves = 2;
    while ((halves + 1) * HEIGHT / 2 <= options->screen_height - FRAME &&
           (halves + 1) * picture / 2 <= options->screen_width)
        halves++;
    return (WindowPlace){halves * picture / 2, halves * HEIGHT / 2, CENTERED, CENTERED};
}

/* Always needed: the game asks for 16-bit colours, and crashes at start if Windows refuses that mode. */
static bool add_display_library(Payload* payload, const wchar_t* game_dir, const wchar_t* kit_dir, const Options* options,
                                int picture) {
    wchar_t path[PATH_CAP];
    Buffer library, config;
    format_path(path, PATH_CAP, L"%ls\\cnc-ddraw\\ddraw.dll", kit_dir);
    if (!read_file(path, &library)) {
        log_line(MSG_SCALER_MISSING);
        return false;
    }
    add_file(payload, L"ddraw.dll", library);
    WindowPlace place = {0, 0, CENTERED, CENTERED};
    if (options->windowed) place = window_place(game_dir, options, picture);
    char text[sizeof DISPLAY_CONFIG + 60];
    config.size =
        (uint32_t)snprintf(text, sizeof text, DISPLAY_CONFIG, place.width, place.height, place.x, place.y,
                           options->windowed ? "false" : "true", options->windowed ? "true" : "false", options->windowed);
    config.data = malloc(config.size);
    memcpy(config.data, text, config.size);
    add_file(payload, DISPLAY_CONFIG_PATH, config);
    return true;
}

/* The libraries are resources of the mod-kit. */
static bool add_library(Payload* payload, int resource_id, const char* name) {
    HRSRC resource = FindResourceW(NULL, MAKEINTRESOURCEW(resource_id), (LPCWSTR)RT_RCDATA);
    HGLOBAL loaded = resource ? LoadResource(NULL, resource) : NULL;
    const void* data = loaded ? LockResource(loaded) : NULL;
    if (!data) return false;
    Buffer content = {NULL, SizeofResource(NULL, resource)};
    content.data = malloc(content.size);
    memcpy(content.data, data, content.size);
    wchar_t path[REL_CAP];
    format_path(path, REL_CAP, L"%hs", name);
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
    const Patches patches = {width,           options->crash_log,     options->levels,
                             options->smooth, options->speed_keys,    options->training,
                             options->guests, options->fixed_ratings, options->windowed};
    if (!patch_executable(&exe, &patches)) {
        log_line(MSG_UNKNOWN_EXE);
        buffer_free(&exe);
        return false;
    }
    add_file(payload, MOD_EXE, exe);
    if (options->crash_log && !add_library(payload, 2, CRASH_LOG_LIBRARY)) return false; /* ids from app.rc */
    if (options->speed_keys && !add_library(payload, 3, SPEED_LIBRARY)) return false;
    if (options->training && !add_library(payload, 4, TRAINING_LIBRARY)) return false;
    if (options->guests && !add_library(payload, 5, GUESTS_LIBRARY)) return false;

    if (!pak_open(&main_pak, game_dir, L"main.pak")) return false;
    bool ok = width == ORIGINAL_WIDTH || add_wide_pictures(payload, game_dir, &main_pak, width);
    if (ok && options->texts) ok = add_texts(payload, game_dir);
    if (ok && options->levels) add_levels(payload, game_dir, kit_dir, &main_pak, width);
    pak_close(&main_pak);
    ok = ok && add_display_library(payload, game_dir, kit_dir, options, width);
    if (ok) log_line(MSG_PICTURE, options->screen_width, options->screen_height, width);
    return ok;
}
