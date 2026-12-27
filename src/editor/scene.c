#include "scene.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define EMPTY_COLOUR 0xff808080u

bool scene_create(Scene* scene) {
    memset(scene, 0, sizeof *scene);
    BITMAPINFO info;
    memset(&info, 0, sizeof info);
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = GROUND_WIDTH;
    info.bmiHeader.biHeight = -GROUND_HEIGHT; /* top-down */
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* pixels = NULL;
    scene->dc = CreateCompatibleDC(NULL);
    scene->bitmap = CreateDIBSection(scene->dc, &info, DIB_RGB_COLORS, &pixels, NULL, 0);
    scene->pixels = pixels;
    scene->ground = calloc(GROUND_WIDTH * GROUND_HEIGHT, sizeof *scene->ground);
    scene->show_ground = scene->show_objects = true;
    if (!scene->dc || !scene->bitmap || !scene->ground) return false;
    SelectObject(scene->dc, scene->bitmap);
    return true;
}

void scene_destroy(Scene* scene) {
    DeleteDC(scene->dc);
    DeleteObject(scene->bitmap);
    free(scene->ground);
    memset(scene, 0, sizeof *scene);
}

/* Cells from back to front: `step` runs over all of them. Returns the cell, or -1 for a place outside the map. */
static int cell_in_order(const Map* map, int step) {
    const int depth = step / map->columns, column = step % map->columns, row = depth - column;
    return row < 0 || row >= map->rows ? -1 : row * map->columns + column;
}

static int order_length(const Map* map) { return (map->columns + map->rows - 1) * map->columns; }

RECT scene_object_area(const Map* map, Assets* assets, int object, int cell) {
    RECT area = {0, 0, 0, 0};
    const Sprite* sprite = assets_sprite(assets, object);
    if (!sprite) return area;
    const POINT position = map_cell_position(map, cell);
    area.left = position.x - map->ground_x + map->cell_width / 2 - sprite->canvas_width / 2 + sprite->x;
    area.top = position.y - map->ground_y + sprite->y;
    if (sprite->canvas_width > map->cell_width) area.top += 3 * map->cell_height - sprite->canvas_height;
    area.right = area.left + sprite->width;
    area.bottom = area.top + sprite->height;
    return area;
}

void scene_cell_outline(const Map* map, int cell, POINT corners[4]) {
    POINT top = map_cell_position(map, cell);
    top.x += map->cell_width / 2 - map->ground_x;
    top.y += map->cell_height - map->ground_y;
    corners[0] = top;
    corners[1] = (POINT){top.x + map->cell_width / 2, top.y + map->cell_height / 2};
    corners[2] = (POINT){top.x, top.y + map->cell_height};
    corners[3] = (POINT){top.x - map->cell_width / 2, top.y + map->cell_height / 2};
}

void scene_ground(const Map* map, const Footprint* ground, int cell, POINT corners[4]) {
    const POINT position = map_cell_position(map, cell);
    const double x = position.x - map->ground_x + map->cell_width / 2,
                 y = position.y - map->ground_y + map->cell_height * 1.5;
    const double columns[4] = {ground->column_min, ground->column_max, ground->column_max, ground->column_min};
    const double rows[4] = {ground->row_min, ground->row_min, ground->row_max, ground->row_max};
    for (int i = 0; i < 4; i++) {
        corners[i].x = (LONG)floor(x + (columns[i] - rows[i]) * map->cell_width / 2 + 0.5);
        corners[i].y = (LONG)floor(y + (columns[i] + rows[i]) * map->cell_height / 2 + 0.5);
    }
}

void scene_footprint(const Map* map, Assets* assets, int object, int cell, POINT corners[4]) {
    const Sprite* sprite = assets_sprite(assets, object);
    const Footprint whole = {-0.5, -0.5, 0.5, 0.5};
    scene_ground(map, sprite ? &sprite->footprint : &whole, cell, corners);
}

RECT scene_touched_area(const Map* map, Assets* assets, int object, int cell) {
    RECT area = scene_object_area(map, assets, object, cell);
    if (IsRectEmpty(&area)) return area;
    POINT corners[4];
    scene_footprint(map, assets, object, cell, corners);
    const RECT ground = {corners[3].x - 1, corners[0].y - 1, corners[1].x + 2, corners[2].y + 2};
    UnionRect(&area, &area, &ground);
    return area;
}

/* Is the point inside the footprint? `border` pixels are added on each side. */
static bool in_footprint(const POINT corners[4], int x, int y, double border) {
    for (int i = 0; i < 4; i++) {
        const POINT a = corners[i], b = corners[(i + 1) % 4];
        const double width = b.x - a.x, height = b.y - a.y;
        if (width * (y - a.y) - height * (x - a.x) < -border * hypot(width, height)) return false;
    }
    return true;
}

static uint32_t blend(uint32_t below, uint32_t above, unsigned percent) {
    uint32_t result = 0xff000000u;
    for (int shift = 0; shift < 24; shift += 8)
        result |= ((below >> shift & 0xff) * (100 - percent) + (above >> shift & 0xff) * percent) / 100 << shift;
    return result;
}

static void draw_footprint(Scene* scene, const Map* map, Assets* assets, int cell, const RECT* clip) {
    static const uint32_t colours[] = {[CLASS_BUILDING] = 0xd2643cu, [CLASS_PLANT] = 0x3c9628u, [CLASS_OTHER] = 0x5a6ee6u};
    const int object = map->tiles[cell].object;
    const uint32_t colour = colours[assets_class(assets, object)];
    POINT corners[4];
    scene_footprint(map, assets, object, cell, corners);
    const RECT place = {corners[3].x - 1, corners[0].y - 1, corners[1].x + 2, corners[2].y + 2};
    RECT visible;
    if (!IntersectRect(&visible, &place, clip)) return;
    for (int y = visible.top; y < visible.bottom; y++) {
        for (int x = visible.left; x < visible.right; x++) {
            if (!in_footprint(corners, x, y, 0.5)) continue;
            uint32_t* pixel = &scene->pixels[y * GROUND_WIDTH + x];
            *pixel = in_footprint(corners, x, y, -1) ? blend(*pixel, colour, 60) : blend(*pixel, 0xffffff, 85);
        }
    }
}

static void draw_sprite(Scene* scene, const Sprite* sprite, const RECT* place, const RECT* clip) {
    RECT visible;
    if (!IntersectRect(&visible, place, clip)) return;
    for (int y = visible.top; y < visible.bottom; y++) {
        const uint32_t* source = sprite->pixels + (y - place->top) * sprite->width - place->left;
        uint32_t* target = scene->pixels + y * GROUND_WIDTH;
        for (int x = visible.left; x < visible.right; x++)
            if (source[x]) target[x] = source[x];
    }
}

void scene_draw(Scene* scene, const Map* map, Assets* assets, const RECT* area) {
    const RECT everything = {0, 0, GROUND_WIDTH, GROUND_HEIGHT};
    RECT clip = everything;
    if (area && !IntersectRect(&clip, area, &everything)) return;
    for (int row = clip.top / SCENE_TILE; row <= (clip.bottom - 1) / SCENE_TILE; row++)
        for (int column = clip.left / SCENE_TILE; column <= (clip.right - 1) / SCENE_TILE; column++)
            scene->changes[row][column]++;
    GdiFlush();
    for (int y = clip.top; y < clip.bottom; y++) {
        const int start = y * GROUND_WIDTH + clip.left, length = clip.right - clip.left;
        if (scene->show_ground || scene->other_ground)
            memcpy(scene->pixels + start, (scene->other_ground ? scene->other_ground : scene->ground) + start,
                   (size_t)length * sizeof *scene->pixels);
        else
            for (int i = 0; i < length; i++) scene->pixels[start + i] = EMPTY_COLOUR;
    }
    if (!scene->show_objects || scene->other_ground) return;
    for (int step = 0; step < order_length(map); step++) {
        const int cell = cell_in_order(map, step);
        if (cell < 0 || map->tiles[cell].object == NO_OBJECT) continue;
        const RECT place = scene_object_area(map, assets, map->tiles[cell].object, cell);
        if (scene->flat && !IsRectEmpty(&place))
            draw_footprint(scene, map, assets, cell, &clip);
        else if (!IsRectEmpty(&place))
            draw_sprite(scene, assets_sprite(assets, map->tiles[cell].object), &place, &clip);
    }
}

int scene_object_at(const Scene* scene, const Map* map, Assets* assets, int x, int y) {
    const POINT point = {x, y};
    for (int step = order_length(map) - 1; step >= 0; step--) {
        const int cell = cell_in_order(map, step);
        if (cell < 0 || map->tiles[cell].object == NO_OBJECT) continue;
        const RECT place = scene_object_area(map, assets, map->tiles[cell].object, cell);
        if (scene->flat) {
            POINT corners[4];
            scene_footprint(map, assets, map->tiles[cell].object, cell, corners);
            if (!IsRectEmpty(&place) && in_footprint(corners, x, y, 3)) return cell;
            continue;
        }
        if (!PtInRect(&place, point)) continue;
        const Sprite* sprite = assets_sprite(assets, map->tiles[cell].object);
        if (sprite->pixels[(y - place.top) * sprite->width + x - place.left]) return cell;
    }
    return -1;
}
