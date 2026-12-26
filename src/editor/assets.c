#include "assets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../level.h"
#include "../sprite.h"
#include "../tga.h"

static uint32_t opaque(const uint8_t* bgr) { return 0xff000000u | (uint32_t)bgr[2] << 16 | (uint32_t)bgr[1] << 8 | bgr[0]; }

/* Object list: count, then for each object a flag, its name, three flags for sprites of other zoom levels, and its
   animations (four bytes, a short name and a file name each). */
static bool load_names(ObjectNames* objects, const Buffer* index) {
    enum { ANIMATION_SIZE = 4 + 15 + 50 };
    if (index->size < 4) return false;
    const uint32_t count = read_u32(index->data);
    uint32_t position = 4;
    if (count == 0 || count > 0x7fff) return false;
    objects->names = calloc(count, sizeof *objects->names);
    for (uint32_t i = 0; i < count; i++) {
        if (index->size - position < 1 + NAME_SIZE + 16) return false;
        memcpy(objects->names[i], index->data + position + 1, NAME_SIZE);
        objects->names[i][NAME_SIZE - 1] = 0;
        position += 1 + NAME_SIZE + 12;
        const uint32_t animations = read_u32(index->data + position);
        position += 4;
        if (animations > (index->size - position) / ANIMATION_SIZE) return false;
        position += animations * ANIMATION_SIZE;
    }
    objects->count = (int)count;
    return position == index->size;
}

static void note_used_objects(Assets* assets, const wchar_t* game_dir) {
    for (int i = 0; i < CITY_COUNT; i++) {
        wchar_t path[PATH_CAP];
        Buffer file;
        Map map;
        format_path(path, PATH_CAP, L"%ls\\Isokarten\\%hs.iso", game_dir, CITIES[i]);
        if (!read_file(path, &file)) continue;
        if (map_load(&map, &file, &assets->objects)) {
            for (int cell = 0; cell < map.columns * map.rows; cell++)
                if (map.tiles[cell].object != NO_OBJECT) assets->used_in_cities[map.tiles[cell].object] = true;
            map_free(&map);
        }
        buffer_free(&file);
    }
}

bool assets_open(Assets* assets, const wchar_t* game_dir) {
    Buffer index;
    memset(assets, 0, sizeof *assets);
    if (!pak_open(&assets->archive, game_dir, L"iso.pak")) return false;
    if (!pak_read_named(&assets->archive, "isodaten\\isodaten.idx", &index)) return false;
    const bool ok = load_names(&assets->objects, &index);
    buffer_free(&index);
    if (!ok) return false;
    const size_t count = (size_t)assets->objects.count;
    assets->sprites = calloc(count, sizeof *assets->sprites);
    assets->loaded = calloc(count, sizeof *assets->loaded);
    assets->used_in_cities = calloc(count, sizeof *assets->used_in_cities);
    note_used_objects(assets, game_dir);
    return true;
}

void assets_close(Assets* assets) {
    for (int i = 0; assets->sprites && i < assets->objects.count; i++) free(assets->sprites[i].pixels);
    free(assets->sprites);
    free(assets->loaded);
    free(assets->used_in_cities);
    free(assets->objects.names);
    pak_close(&assets->archive);
    memset(assets, 0, sizeof *assets);
}

static bool load_sprite(Assets* assets, int object, Sprite* sprite) {
    char path[NAME_SIZE + 32];
    Buffer file;
    snprintf(path, sizeof path, "isodaten\\sprites\\%s", assets->objects.names[object]);
    if (!pak_read_named(&assets->archive, path, &file)) return false;
    int16_t* indices = sprite_decode(&file, &sprite->width, &sprite->height);
    const uint8_t* palette = sprite_palette(&file);
    if (indices && palette) {
        const size_t count = (size_t)sprite->width * (size_t)sprite->height;
        sprite->pixels = malloc(count * sizeof *sprite->pixels);
        for (size_t i = 0; i < count; i++)
            sprite->pixels[i] = indices[i] == CLEAR_PIXEL ? 0 : opaque(palette + indices[i] * 3);
        sprite_placement(&file, &sprite->x, &sprite->y, &sprite->canvas_width, &sprite->canvas_height);
    }
    free(indices);
    buffer_free(&file);
    return sprite->pixels != NULL;
}

const Sprite* assets_sprite(Assets* assets, int object) {
    if (object < 0 || object >= assets->objects.count) return NULL;
    if (!assets->loaded[object]) {
        assets->loaded[object] = true;
        load_sprite(assets, object, &assets->sprites[object]);
        log_clear(); /* a missing picture is not an error, some objects have none */
    }
    return assets->sprites[object].pixels ? &assets->sprites[object] : NULL;
}

bool ground_decode(const Buffer* file, uint32_t* pixels) {
    int width, height;
    int16_t* indices = tga_decode(file, &width, &height);
    const bool ok = indices && width == GROUND_WIDTH && height == GROUND_HEIGHT;
    if (ok) {
        const uint8_t* palette = tga_palette(file);
        for (int i = 0; i < GROUND_WIDTH * GROUND_HEIGHT; i++) pixels[i] = opaque(palette + indices[i] * 3);
    }
    free(indices);
    return ok;
}

int assets_rotated(const Assets* assets, int object) {
    char name[NAME_SIZE];
    strcpy(name, assets->objects.names[object]);
    char* dot = strrchr(name, '.');
    if (!dot || dot == name || dot[-1] < '0' || dot[-1] > '3') return object;
    const char direction = dot[-1];
    for (int turn = 1; turn < 4; turn++) {
        dot[-1] = (char)('0' + (direction - '0' + turn) % 4);
        for (int i = 0; i < assets->objects.count; i++)
            if (_stricmp(assets->objects.names[i], name) == 0) return i;
    }
    return object;
}
