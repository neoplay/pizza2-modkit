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

bool is_sight(int object) { return object >= 2152 && object <= 2173; } /* type 11 in the table at 0x566698 */

ObjectClass assets_class(const Assets* assets, int object) {
    const char* name = assets->objects.names[object];
    if (_strnicmp(name, "B_", 2) == 0) return CLASS_PLANT;
    const bool building = _strnicmp(name, "H_", 2) == 0 || _strnicmp(name, "W_", 2) == 0 || is_sight(object);
    return building ? CLASS_BUILDING : CLASS_OTHER;
}

static double limited(double value, double lowest, double highest) {
    return value < lowest ? lowest : value > highest ? highest : value;
}

/* The game does not store how much ground an object covers, but its picture shows it: the lower edge follows the two front
   sides of the footprint, which run along the cells. Parts of the edge that are clearly higher, such as roofs, treetops and
   the arms of lamps, do not touch the ground. Without footpaths or lanes through them, the footprints of buildings agree
   with all original cities. */
static Footprint find_footprint(const Sprite* sprite) {
    const double tolerance = 0.35, smallest = 0.1, largest = 1.5; /* no object covers more than three cells */
    const double bottom = sprite->canvas_width > 64 ? 96 - sprite->canvas_height : 0;
    Footprint result = {-0.5, -0.5, 0.5, 0.5};
    double *columns = malloc((size_t)sprite->width * sizeof *columns), *rows = malloc((size_t)sprite->width * sizeof *rows);
    double column_max = -1e9, row_max = -1e9;
    for (int x = 0; x < sprite->width; x++) {
        int y = sprite->height - 1;
        while (y >= 0 && !sprite->pixels[y * sprite->width + x]) y--;
        columns[x] = rows[x] = -1e9;
        if (y < 0) continue;
        const double across = (x + sprite->x - sprite->canvas_width / 2 + 0.5) / 32;
        const double down = (y + sprite->y + 0.5 - 48 + bottom) / 16;
        columns[x] = (down + across) / 2;
        rows[x] = (down - across) / 2;
        column_max = max(column_max, columns[x]);
        row_max = max(row_max, rows[x]);
    }
    if (column_max > -1e9) {
        int left = 0, right = sprite->width - 1;
        while (rows[left] < row_max - tolerance) left++;
        while (columns[right] < column_max - tolerance) right--;
        result.column_max = limited(column_max, -largest + smallest, largest);
        result.row_max = limited(row_max, -largest + smallest, largest);
        result.column_min = limited(columns[left], -largest, result.column_max - smallest);
        result.row_min = limited(rows[right], -largest, result.row_max - smallest);
    }
    free(columns);
    free(rows);
    return result;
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
        const Footprint trunk = {-0.25, -0.25, 0.25, 0.25};
        sprite->footprint = assets_class(assets, object) == CLASS_PLANT ? trunk : find_footprint(sprite);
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
