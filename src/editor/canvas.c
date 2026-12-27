#include "canvas.h"

#include "composites.h"
#include "overlap.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <windowsx.h>

#define CLASS_NAME L"Pizza2MapCanvas"
#define DRAG_THRESHOLD 4
#define GHOST_ALPHA 170

static const double ZOOMS[] = {0.25, 0.35, 0.5, 0.7, 1, 1.5, 2, 3};
enum { ZOOM_COUNT = sizeof ZOOMS / sizeof *ZOOMS };

static const COLORREF NETWORK_COLOURS[NETWORK_COUNT] = {RGB(40, 230, 60), RGB(255, 60, 60)};
#define CROSSING_COLOUR RGB(255, 225, 0)
#define OVERLAP_COLOUR RGB(255, 240, 0)
#define GRID_COLOUR RGB(120, 120, 120)

static void notify(const Canvas* canvas, int code) {
    SendMessageW(GetParent(canvas->window), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(canvas->window), code),
                 (LPARAM)canvas->window);
}

void canvas_refresh(Canvas* canvas) {
    InvalidateRect(canvas->window, NULL, FALSE);
    notify(canvas, CANVAS_POINTED);
}

void canvas_changed(Canvas* canvas) {
    InvalidateRect(canvas->window, NULL, FALSE);
    notify(canvas, CANVAS_CHANGED);
}

bool canvas_edits_paths(const Canvas* canvas) { return canvas->tool == TOOL_FOOTPATHS || canvas->tool == TOOL_LANES; }

/* ---- coordinates ---- */

POINT canvas_to_window(const Canvas* canvas, double x, double y) {
    return (POINT){(int)floor((x - canvas->x) * canvas->zoom), (int)floor((y - canvas->y) * canvas->zoom)};
}

static POINT to_ground(const Canvas* canvas, POINT window) {
    return (POINT){(int)floor(canvas->x + window.x / canvas->zoom), (int)floor(canvas->y + window.y / canvas->zoom)};
}

static int cell_at(const Canvas* canvas, POINT window) {
    const POINT ground = to_ground(canvas, window);
    const Map* map = ground_shown_map(canvas); /* cities differ in size */
    return map_cell_at(map, ground.x + map->ground_x, ground.y + map->ground_y);
}

int canvas_cell_under_mouse(const Canvas* canvas) {
    return canvas->document && canvas->mouse_inside ? cell_at(canvas, canvas->mouse) : -1;
}

RECT canvas_visible_area(const Canvas* canvas) {
    RECT client;
    GetClientRect(canvas->window, &client);
    return (RECT){(int)canvas->x, (int)canvas->y, (int)(canvas->x + client.right / canvas->zoom),
                  (int)(canvas->y + client.bottom / canvas->zoom)};
}

static double limited(double position, double visible, double size) {
    if (visible >= size) return (size - visible) / 2;
    return position < 0 ? 0 : position > size - visible ? size - visible : position;
}

static void move_view(Canvas* canvas, double x, double y) {
    RECT client;
    GetClientRect(canvas->window, &client);
    canvas->x = limited(x, client.right / canvas->zoom, GROUND_WIDTH);
    canvas->y = limited(y, client.bottom / canvas->zoom, GROUND_HEIGHT);
    InvalidateRect(canvas->window, NULL, FALSE);
    notify(canvas, CANVAS_VIEW_MOVED);
}

void canvas_center(Canvas* canvas, double x, double y) {
    RECT client;
    GetClientRect(canvas->window, &client);
    move_view(canvas, x - client.right / canvas->zoom / 2, y - client.bottom / canvas->zoom / 2);
}

void canvas_zoom(Canvas* canvas, int steps, POINT around) {
    int level = 0;
    while (level < ZOOM_COUNT - 1 && ZOOMS[level] < canvas->zoom - 0.001) level++;
    level += steps;
    if (level < 0) level = 0;
    if (level >= ZOOM_COUNT) level = ZOOM_COUNT - 1;
    const double x = canvas->x + around.x / canvas->zoom, y = canvas->y + around.y / canvas->zoom;
    canvas->zoom = ZOOMS[level];
    move_view(canvas, x - around.x / canvas->zoom, y - around.y / canvas->zoom);
}

/* ---- selection ---- */

static int cell_count(const Canvas* canvas) { return canvas->document->map.columns * canvas->document->map.rows; }

static void select_cell(Canvas* canvas, int cell, bool selected) {
    if (canvas->selected[cell] == selected) return;
    canvas->selected[cell] = selected;
    canvas->selected_count += selected ? 1 : -1;
}

/* Selects or drops the whole building that the object belongs to. */
static void select_building(Canvas* canvas, int cell, bool selected) {
    int cells[MAX_PARTS];
    const int count = composite_cells(&canvas->document->map, cell, cells);
    for (int i = 0; i < count; i++) select_cell(canvas, cells[i], selected);
}

static void select_none(Canvas* canvas) {
    memset(canvas->selected, 0, (size_t)cell_count(canvas) * sizeof *canvas->selected);
    canvas->selected_count = 0;
    InvalidateRect(canvas->window, NULL, FALSE);
}

void canvas_document_opened(Canvas* canvas) {
    free(canvas->selected);
    canvas->selected = NULL;
    canvas->selected_count = 0;
    canvas->drag = DRAG_NONE;
    canvas->brush = NO_OBJECT;
    canvas->zoom = 0.7;
    path_reset(canvas);
    if (!canvas->document) return;
    canvas->selected = calloc((size_t)cell_count(canvas), sizeof *canvas->selected);
    scene_draw(canvas->scene, &canvas->document->map, canvas->assets, NULL);
    canvas_center(canvas, GROUND_WIDTH / 2, GROUND_HEIGHT / 2);
}

void canvas_redraw_scene(Canvas* canvas) {
    if (canvas->document) scene_draw(canvas->scene, &canvas->document->map, canvas->assets, NULL);
    canvas_refresh(canvas);
    notify(canvas, CANVAS_VIEW_MOVED); /* the overview shows the same picture */
}

static void update_flat(Canvas* canvas) {
    const bool flat = canvas->tool == TOOL_OBJECTS ? canvas->flat_objects : canvas->flat_paths;
    if (canvas->scene->flat == flat) return;
    canvas->scene->flat = flat;
    canvas_redraw_scene(canvas);
}

void canvas_toggle_flat(Canvas* canvas) {
    bool* flat = canvas->tool == TOOL_OBJECTS ? &canvas->flat_objects : &canvas->flat_paths;
    *flat = !*flat;
    update_flat(canvas);
}

void canvas_set_tool(Canvas* canvas, Tool tool) {
    canvas->tool = tool;
    ground_leave(canvas);
    update_flat(canvas);
    path_reset(canvas);
    if (canvas->document) select_none(canvas);
    canvas_set_brush(canvas, NO_OBJECT);
}

void canvas_cancel(Canvas* canvas) {
    if (!canvas->document) return;
    if (canvas_edits_paths(canvas)) path_cancel(canvas);
    if (canvas->tool == TOOL_GROUND) ground_cancel(canvas);
    select_none(canvas);
    canvas_set_brush(canvas, NO_OBJECT);
}

void canvas_show_cell(Canvas* canvas, int cell) {
    const Map* map = &canvas->document->map;
    const POINT corner = map_cell_position(map, cell);
    canvas_center(canvas, corner.x + map->cell_width / 2 - map->ground_x,
                  corner.y + map->cell_height * 3 / 2 - map->ground_y);
    if (canvas_edits_paths(canvas)) {
        path_select_cell(canvas, cell);
    } else if (map->tiles[cell].object != NO_OBJECT) {
        select_none(canvas);
        select_building(canvas, cell, true);
    }
    canvas_refresh(canvas);
}

void canvas_set_brush(Canvas* canvas, int object) {
    canvas->brush = object;
    if (object != NO_OBJECT) select_none(canvas);
    InvalidateRect(canvas->window, NULL, FALSE);
    notify(canvas, CANVAS_BRUSH_CHANGED);
}

/* ---- changing the map ---- */

static void include_object(const Canvas* canvas, RECT* area, int object, int cell) {
    const RECT place = scene_touched_area(&canvas->document->map, canvas->assets, object, cell);
    UnionRect(area, area, &place);
}

/* Draws what a step touched and drops cells without objects from the selection. */
static void show_step(Canvas* canvas, const Step* step) {
    if (!step) return;
    path_reset(canvas);
    const RECT ground = ground_change_area(&step->ground);
    if (!IsRectEmpty(&ground)) scene_draw(canvas->scene, &canvas->document->map, canvas->assets, &ground);
    for (int i = 0; i < step->count; i++) {
        RECT area = {0, 0, 0, 0};
        const Change* change = &step->changes[i];
        include_object(canvas, &area, change->before.object, change->cell);
        include_object(canvas, &area, change->after.object, change->cell);
        if (!IsRectEmpty(&area)) scene_draw(canvas->scene, &canvas->document->map, canvas->assets, &area);
        if (canvas->document->map.tiles[change->cell].object == NO_OBJECT) select_cell(canvas, change->cell, false);
    }
    canvas_changed(canvas);
}

void canvas_apply_ground(Canvas* canvas, GroundChange ground, Change* changes, int count) {
    document_apply_ground(canvas->document, ground, changes, count);
    show_step(canvas, &canvas->document->history[canvas->document->history_position - 1]);
}

static void apply(Canvas* canvas, Change* changes, int count) {
    Document* document = canvas->document;
    const int before = document->history_position;
    document_apply(document, changes, count);
    if (document->history_position != before) show_step(canvas, &document->history[document->history_position - 1]);
}

void canvas_undo(Canvas* canvas) {
    if (canvas->document) show_step(canvas, document_undo(canvas->document));
}

void canvas_redo(Canvas* canvas) {
    if (canvas->document) show_step(canvas, document_redo(canvas->document));
}

/* Collects one change per selected cell; `after` starts as the current tile. */
static Change* changes_of_selection(const Canvas* canvas, int* count) {
    Change* changes = malloc(((size_t)canvas->selected_count * 2 + 1) * sizeof *changes);
    *count = 0;
    for (int cell = 0; cell < cell_count(canvas); cell++) {
        if (!canvas->selected[cell]) continue;
        changes[*count].cell = cell;
        changes[(*count)++].after = canvas->document->map.tiles[cell];
    }
    return changes;
}

void canvas_delete_selection(Canvas* canvas) {
    if (canvas->document && canvas_edits_paths(canvas)) path_delete(canvas);
    if (!canvas->document || canvas->selected_count == 0) return;
    int count;
    Change* changes = changes_of_selection(canvas, &count);
    for (int i = 0; i < count; i++) changes[i].after.object = NO_OBJECT;
    apply(canvas, changes, count);
    free(changes);
}

/* Is there room for the building? */
static bool building_fits(const Map* map, int object, int cell, const Tile* tiles) {
    Part parts[MAX_PARTS];
    const int count = composite_parts(object, parts);
    for (int i = 0; cell >= 0 && i < count; i++) {
        const int place = composite_cell(map, cell, &parts[i]);
        if (place < 0 || tiles[place].object != NO_OBJECT) return false;
    }
    return cell >= 0;
}

static void set_building(const Map* map, int object, int cell, Tile* tiles) {
    Part parts[MAX_PARTS];
    const int count = composite_parts(object, parts);
    for (int i = 0; i < count; i++) tiles[composite_cell(map, cell, &parts[i])].object = (int16_t)parts[i].object;
}

static Tile* copy_tiles(const Canvas* canvas) {
    Tile* tiles = malloc((size_t)cell_count(canvas) * sizeof *tiles);
    memcpy(tiles, canvas->document->map.tiles, (size_t)cell_count(canvas) * sizeof *tiles);
    return tiles;
}

/* Makes the map look like `tiles`, as one step. */
static void apply_tiles(Canvas* canvas, const Tile* tiles) {
    const Map* map = &canvas->document->map;
    Change* changes = malloc((size_t)cell_count(canvas) * sizeof *changes);
    int count = 0;
    for (int cell = 0; cell < cell_count(canvas); cell++) {
        if (tiles[cell].object == map->tiles[cell].object && tiles[cell].crossing == map->tiles[cell].crossing) continue;
        changes[count].cell = cell;
        changes[count++].after = tiles[cell];
    }
    apply(canvas, changes, count);
    free(changes);
}

/* Buildings of several parts turn as a whole around their main object. */
static void rotate_selection(Canvas* canvas) {
    const Map* map = &canvas->document->map;
    Tile* tiles = copy_tiles(canvas);
    bool* selected = calloc((size_t)cell_count(canvas), sizeof *selected);
    bool blocked = false;
    for (int cell = 0; cell < cell_count(canvas); cell++) {
        int cells[MAX_PARTS];
        const int object = map->tiles[cell].object;
        if (!canvas->selected[cell] || object == NO_OBJECT) continue;
        const int count = composite_cells(map, cell, cells);
        if (cells[0] != cell) continue; /* done with its main object */
        int rotated = assets_rotated(canvas->assets, object);
        for (int i = 0; i < count; i++) tiles[cells[i]].object = NO_OBJECT;
        if (!building_fits(map, rotated, cell, tiles)) {
            blocked = true;
            for (int i = 0; i < count; i++) tiles[cells[i]].object = map->tiles[cells[i]].object;
            for (int i = 0; i < count; i++) selected[cells[i]] = true;
            continue;
        }
        set_building(map, rotated, cell, tiles);
        Part parts[MAX_PARTS];
        const int part_count = composite_parts(rotated, parts);
        for (int i = 0; i < part_count; i++) selected[composite_cell(map, cell, &parts[i])] = true;
    }
    apply_tiles(canvas, tiles);
    select_none(canvas);
    for (int cell = 0; cell < cell_count(canvas); cell++)
        if (selected[cell]) select_cell(canvas, cell, true);
    notify(canvas, CANVAS_POINTED); /* the number of selected objects */
    if (blocked) MessageBeep(MB_OK);
    free(tiles);
    free(selected);
}

void canvas_rotate(Canvas* canvas) {
    if (!canvas->document) return;
    if (canvas_edits_paths(canvas))
        path_reverse(canvas);
    else if (canvas->brush != NO_OBJECT)
        canvas_set_brush(canvas, assets_rotated(canvas->assets, canvas->brush));
    else if (canvas->selected_count > 0)
        rotate_selection(canvas);
}

/* Cell that lies as far from `cell` as `to` from `from`, or -1 outside the map. */
static int shifted_cell(const Map* map, int cell, int from, int to) {
    const int column = cell % map->columns + to % map->columns - from % map->columns;
    const int row = cell / map->columns + to / map->columns - from / map->columns;
    return column < 0 || row < 0 || column >= map->columns || row >= map->rows ? -1 : row * map->columns + column;
}

/* Where the grabbed object would go. The cell is found from how far the mouse moved, not from where it is, because tall
   buildings are grabbed far from their cell. */
static int drop_cell(const Canvas* canvas) {
    const Map* map = &canvas->document->map;
    const POINT corner = map_cell_position(map, canvas->drag_cell);
    const double x = corner.x + map->cell_width / 2 + (canvas->mouse.x - canvas->drag_start.x) / canvas->zoom;
    const double y = corner.y + map->cell_height * 1.5 + (canvas->mouse.y - canvas->drag_start.y) / canvas->zoom;
    return map_cell_at(map, (int)x, (int)y);
}

static bool can_drop(const Canvas* canvas, int cell, int target) {
    const int place = target < 0 ? -1 : shifted_cell(&canvas->document->map, cell, canvas->drag_cell, target);
    return place >= 0 && (canvas->selected[place] || canvas->document->map.tiles[place].object == NO_OBJECT);
}

static void drop_objects(Canvas* canvas) {
    const Map* map = &canvas->document->map;
    const int target = drop_cell(canvas);
    if (target == canvas->drag_cell) return;
    for (int cell = 0; cell < cell_count(canvas); cell++)
        if (canvas->selected[cell] && !can_drop(canvas, cell, target)) return;
    int count;
    Change* changes = changes_of_selection(canvas, &count);
    const int sources = count;
    for (int i = 0; i < sources; i++) changes[i].after.object = NO_OBJECT;
    for (int i = 0; i < sources; i++) {
        const int place = shifted_cell(map, changes[i].cell, canvas->drag_cell, target);
        int k = 0;
        while (k < count && changes[k].cell != place) k++;
        if (k == count) {
            changes[count].cell = place;
            changes[count++].after = map->tiles[place];
        }
        changes[k].after.object = map->tiles[changes[i].cell].object;
    }
    bool* places = calloc((size_t)cell_count(canvas), sizeof *places);
    for (int i = 0; i < sources; i++) places[shifted_cell(map, changes[i].cell, canvas->drag_cell, target)] = true;
    apply(canvas, changes, count);
    select_none(canvas);
    for (int cell = 0; cell < cell_count(canvas); cell++)
        if (places[cell]) select_cell(canvas, cell, true);
    free(places);
    free(changes);
}

static void place_brush(Canvas* canvas) {
    const Map* map = &canvas->document->map;
    const int cell = canvas_cell_under_mouse(canvas);
    if (!building_fits(map, canvas->brush, cell, map->tiles)) {
        MessageBeep(MB_OK);
        return;
    }
    Tile* tiles = copy_tiles(canvas);
    set_building(map, canvas->brush, cell, tiles);
    apply_tiles(canvas, tiles);
    free(tiles);
}

/* ---- zebra crossings ---- */

static void begin_stroke(Canvas* canvas) {
    const int cell = canvas_cell_under_mouse(canvas);
    if (cell < 0) return;
    canvas->stroke = calloc((size_t)cell_count(canvas), sizeof *canvas->stroke);
    canvas->stroke[cell] = true;
    canvas->stroke_crossing = !canvas->document->map.tiles[cell].crossing;
    canvas_begin_drag(canvas, DRAG_CROSSINGS);
}

static void end_stroke(Canvas* canvas) { ground_paint_crossings(canvas, canvas->stroke, canvas->stroke_crossing); }

/* ---- painting ---- */

HBITMAP canvas_object_bitmap(const Sprite* sprite, int width, int height, Tint tint) {
    BITMAPINFO info;
    memset(&info, 0, sizeof info);
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* data = NULL;
    HBITMAP bitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &data, NULL, 0);
    if (!bitmap) return NULL;
    uint32_t* pixels = data;
    for (int y = 0; y < height; y++) {
        const int top = y * sprite->height / height, bottom = max(top + 1, (y + 1) * sprite->height / height);
        for (int x = 0; x < width; x++) {
            const int left = x * sprite->width / width, right = max(left + 1, (x + 1) * sprite->width / width);
            unsigned sum[4] = {0, 0, 0, 0}, count = 0;
            for (int v = top; v < bottom && v < sprite->height; v++)
                for (int u = left; u < right && u < sprite->width; u++, count++) {
                    const uint32_t pixel = sprite->pixels[v * sprite->width + u];
                    for (int c = 0; c < 4; c++) sum[c] += pixel >> (c * 8) & 0xff;
                }
            if (count == 0) count = 1;
            for (int c = 0; c < 4; c++) sum[c] /= count;
            if (tint != TINT_NONE) sum[0] /= 3, sum[2] = (sum[2] + 2 * sum[3]) / 3;
            if (tint == TINT_BLOCKED) sum[1] /= 3;
            if (tint == TINT_OVERLAP) sum[1] = (sum[1] + sum[3]) / 3;
            pixels[y * width + x] = sum[3] << 24 | sum[2] << 16 | sum[1] << 8 | sum[0];
        }
    }
    return bitmap;
}

static HGDIOBJ use_pen(HDC dc, int width, COLORREF colour) { return SelectObject(dc, CreatePen(PS_SOLID, width, colour)); }
static void drop_pen(HDC dc, HGDIOBJ old) { DeleteObject(SelectObject(dc, old)); }

static int overlapped_by_part(const Canvas* canvas, int object, int cell, const bool* ignored) {
    return cell < 0 ? -1 : overlap_next(&canvas->document->map, canvas->assets, object, cell, ignored, -1);
}

static int overlapped_by_brush(const Canvas* canvas, int cell) {
    Part parts[MAX_PARTS];
    const int count = composite_parts(canvas->brush, parts);
    int other = -1;
    for (int i = 0; i < count && other < 0; i++)
        other = overlapped_by_part(canvas, parts[i].object, composite_cell(&canvas->document->map, cell, &parts[i]), NULL);
    return other;
}

static int overlapped_by_dragged(const Canvas* canvas, int target) {
    const Map* map = &canvas->document->map;
    int other = -1;
    for (int cell = 0; target >= 0 && other < 0 && cell < cell_count(canvas); cell++)
        if (canvas->selected[cell])
            other = overlapped_by_part(canvas, map->tiles[cell].object, shifted_cell(map, cell, canvas->drag_cell, target),
                                       canvas->selected);
    return other;
}

int canvas_overlapped_cell(const Canvas* canvas) {
    const int cell = canvas->document ? canvas_cell_under_mouse(canvas) : -1;
    if (cell < 0) return -1;
    if (canvas->brush != NO_OBJECT) return overlapped_by_brush(canvas, cell);
    return canvas->drag == DRAG_OBJECTS && canvas->dragged ? overlapped_by_dragged(canvas, drop_cell(canvas)) : -1;
}

static void draw_ground(const Canvas* canvas, HDC dc, const POINT corners[4]) {
    POINT points[4];
    for (int i = 0; i < 4; i++) points[i] = canvas_to_window(canvas, corners[i].x, corners[i].y);
    Polygon(dc, points, 4);
}

/* Shows the ground that the object shares with others, and the footprints of those. */
static void draw_overlaps(const Canvas* canvas, HDC dc, int object, int cell, const bool* ignored) {
    const Map* map = &canvas->document->map;
    int other = -1;
    if (cell < 0) return;
    HGDIOBJ old_pen = use_pen(dc, 2, OVERLAP_COLOUR), old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    HBRUSH shared_ground = CreateHatchBrush(HS_DIAGCROSS, OVERLAP_COLOUR);
    SetBkMode(dc, TRANSPARENT);
    while ((other = overlap_next(map, canvas->assets, object, cell, ignored, other)) >= 0) {
        Footprint common;
        POINT corners[4];
        overlap_between(map, canvas->assets, object, cell, map->tiles[other].object, other, &common);
        scene_footprint(map, canvas->assets, map->tiles[other].object, other, corners);
        draw_ground(canvas, dc, corners);
        scene_ground(map, &common, cell, corners);
        SelectObject(dc, shared_ground);
        draw_ground(canvas, dc, corners);
        SelectObject(dc, GetStockObject(NULL_BRUSH));
    }
    SelectObject(dc, old_brush);
    DeleteObject(shared_ground);
    drop_pen(dc, old_pen);
}

static void draw_ghost(const Canvas* canvas, HDC dc, int object, int cell, Tint tint) {
    const Sprite* sprite = assets_sprite(canvas->assets, object);
    const RECT place = scene_object_area(&canvas->document->map, canvas->assets, object, cell);
    if (!sprite) return;
    const POINT corner = canvas_to_window(canvas, place.left, place.top);
    const int width = max(1, (int)(sprite->width * canvas->zoom)), height = max(1, (int)(sprite->height * canvas->zoom));
    HBITMAP bitmap = canvas_object_bitmap(sprite, width, height, tint);
    HDC source = CreateCompatibleDC(dc);
    HGDIOBJ old = SelectObject(source, bitmap);
    const BLENDFUNCTION blend = {AC_SRC_OVER, 0, GHOST_ALPHA, AC_SRC_ALPHA};
    AlphaBlend(dc, corner.x, corner.y, width, height, source, 0, 0, width, height, blend);
    SelectObject(source, old);
    DeleteDC(source);
    DeleteObject(bitmap);
}

static void draw_cell(const Canvas* canvas, HDC dc, int cell) {
    POINT corners[5];
    scene_cell_outline(&canvas->document->map, cell, corners);
    for (int i = 0; i < 4; i++) corners[i] = canvas_to_window(canvas, corners[i].x, corners[i].y);
    corners[4] = corners[0];
    Polyline(dc, corners, 5);
}

static void draw_grid(const Canvas* canvas, HDC dc) {
    const Map* map = &canvas->document->map;
    HGDIOBJ old = use_pen(dc, 1, GRID_COLOUR);
    POINT corners[4], end;
    for (int row = 0; row < map->rows; row++) {
        scene_cell_outline(map, row * map->columns, corners);
        const POINT start = canvas_to_window(canvas, corners[0].x, corners[0].y);
        end = canvas_to_window(canvas, corners[0].x + (double)map->columns * map->cell_width / 2,
                               corners[0].y + (double)map->columns * map->cell_height / 2);
        MoveToEx(dc, start.x, start.y, NULL);
        LineTo(dc, end.x, end.y);
    }
    for (int column = 0; column < map->columns; column++) {
        scene_cell_outline(map, column, corners);
        const POINT start = canvas_to_window(canvas, corners[0].x, corners[0].y);
        end = canvas_to_window(canvas, corners[0].x - (double)map->rows * map->cell_width / 2,
                               corners[0].y + (double)map->rows * map->cell_height / 2);
        MoveToEx(dc, start.x, start.y, NULL);
        LineTo(dc, end.x, end.y);
    }
    drop_pen(dc, old);
}

/* The tip of a car lane points in driving direction. */
void canvas_draw_arrow(HDC dc, POINT from, POINT to) {
    const double length = hypot(to.x - from.x, to.y - from.y);
    if (length < 14) return;
    const double x = (to.x - from.x) / length, y = (to.y - from.y) / length, size = 6;
    const POINT middle = {(from.x + to.x) / 2, (from.y + to.y) / 2};
    MoveToEx(dc, (int)(middle.x - (x + y * 0.7) * size), (int)(middle.y - (y - x * 0.7) * size), NULL);
    LineTo(dc, middle.x, middle.y);
    LineTo(dc, (int)(middle.x - (x - y * 0.7) * size), (int)(middle.y - (y + x * 0.7) * size));
}

static void draw_network(const Canvas* canvas, HDC dc, int which) {
    const Map* map = &canvas->document->map;
    const Network* network = &map->networks[which];
    HGDIOBJ old = use_pen(dc, 2, NETWORK_COLOURS[which]);
    HBRUSH brush = CreateSolidBrush(NETWORK_COLOURS[which]);
    HGDIOBJ old_brush = SelectObject(dc, brush);
    const int radius = canvas->zoom >= 0.7 ? 4 : 2, border = 10;
    RECT client;
    GetClientRect(canvas->window, &client);
    for (int i = 0; i < network->count; i++) {
        const Node* node = &network->nodes[i];
        const POINT from = canvas_to_window(canvas, node->x - map->ground_x, node->y - map->ground_y);
        for (int k = 0; k < MAX_LINKS; k++) {
            if (node->links[k] < 0) continue;
            const Node* next = &network->nodes[node->links[k]];
            const POINT to = canvas_to_window(canvas, next->x - map->ground_x, next->y - map->ground_y);
            if (max(from.x, to.x) < -border || min(from.x, to.x) > client.right + border || max(from.y, to.y) < -border ||
                min(from.y, to.y) > client.bottom + border)
                continue;
            MoveToEx(dc, from.x, from.y, NULL);
            LineTo(dc, to.x, to.y);
            if (which == CAR_LANES) canvas_draw_arrow(dc, from, to);
        }
        if (from.x < -border || from.x > client.right + border || from.y < -border || from.y > client.bottom + border)
            continue;
        Ellipse(dc, from.x - radius, from.y - radius, from.x + radius, from.y + radius);
    }
    SelectObject(dc, old_brush);
    DeleteObject(brush);
    drop_pen(dc, old);
}

static void draw_overlays(const Canvas* canvas, HDC dc) {
    if (canvas->tool == TOOL_GROUND) ground_draw(canvas, dc);
    if (canvas->scene->other_ground) return;
    const Map* map = &canvas->document->map;
    if (canvas->layers[LAYER_GRID]) draw_grid(canvas, dc);
    if (canvas->layers[LAYER_FOOTPATHS] || canvas->tool == TOOL_FOOTPATHS) draw_network(canvas, dc, FOOTPATHS);
    if (canvas->layers[LAYER_LANES] || canvas->tool == TOOL_LANES) draw_network(canvas, dc, CAR_LANES);
    if (canvas->layers[LAYER_CROSSINGS] || canvas->tool == TOOL_CROSSINGS) {
        HGDIOBJ old = use_pen(dc, 2, CROSSING_COLOUR);
        for (int cell = 0; cell < cell_count(canvas); cell++)
            if (canvas->stroke && canvas->stroke[cell] ? canvas->stroke_crossing : map->tiles[cell].crossing)
                draw_cell(canvas, dc, cell);
        drop_pen(dc, old);
    }
    if (canvas_edits_paths(canvas)) path_draw(canvas, dc);
    const bool moving = canvas->drag == DRAG_OBJECTS && canvas->dragged;
    HGDIOBJ old = use_pen(dc, 2, SELECTION_COLOUR);
    const int target = moving ? drop_cell(canvas) : -1;
    const Tint moved_tint = moving && overlapped_by_dragged(canvas, target) >= 0 ? TINT_OVERLAP : TINT_NONE;
    for (int cell = 0; canvas->selected_count > 0 && cell < cell_count(canvas); cell++) {
        if (!canvas->selected[cell]) continue;
        const int object = map->tiles[cell].object;
        if (moving) {
            const int place = target < 0 ? -1 : shifted_cell(map, cell, canvas->drag_cell, target);
            if (place >= 0)
                draw_ghost(canvas, dc, object, place, !can_drop(canvas, cell, target) ? TINT_BLOCKED : moved_tint);
            continue;
        }
        draw_cell(canvas, dc, cell);
        if (canvas->scene->flat) continue;
        const RECT place = scene_object_area(map, canvas->assets, object, cell);
        const POINT a = canvas_to_window(canvas, place.left, place.top),
                    b = canvas_to_window(canvas, place.right, place.bottom);
        const RECT frame = {a.x, a.y, b.x, b.y};
        DrawFocusRect(dc, &frame);
    }
    for (int cell = 0; canvas->selected_count > 0 && cell < cell_count(canvas); cell++)
        if (canvas->selected[cell])
            draw_overlaps(canvas, dc, map->tiles[cell].object,
                          moving && target >= 0 ? shifted_cell(map, cell, canvas->drag_cell, target)
                          : moving              ? -1
                                                : cell,
                          moving ? canvas->selected : NULL);
    const int cell = canvas_cell_under_mouse(canvas);
    if (canvas->brush != NO_OBJECT && cell >= 0 && canvas->drag != DRAG_VIEW) {
        Part parts[MAX_PARTS];
        const int count = composite_parts(canvas->brush, parts);
        const Tint tint = !building_fits(map, canvas->brush, cell, map->tiles) ? TINT_BLOCKED
                          : overlapped_by_brush(canvas, cell) >= 0             ? TINT_OVERLAP
                                                                               : TINT_NONE;
        for (int depth = -2 * MAX_PARTS; depth <= 2 * MAX_PARTS; depth++) /* back to front */
            for (int i = 0; i < count; i++)
                if (parts[i].columns + parts[i].rows == depth && composite_cell(map, cell, &parts[i]) >= 0)
                    draw_ghost(canvas, dc, parts[i].object, composite_cell(map, cell, &parts[i]), tint);
        for (int i = 0; i < count; i++)
            draw_overlaps(canvas, dc, parts[i].object, composite_cell(map, cell, &parts[i]), NULL);
        draw_cell(canvas, dc, cell);
    }
    if (canvas->tool == TOOL_CROSSINGS && cell >= 0) draw_cell(canvas, dc, cell);
    drop_pen(dc, old);
    if (canvas->drag == DRAG_FRAME && canvas->dragged) {
        const RECT frame = canvas_drag_frame(canvas);
        DrawFocusRect(dc, &frame);
    }
}

static void draw_scene(Canvas* canvas, HDC dc) {
    const RECT all = {0, 0, GROUND_WIDTH, GROUND_HEIGHT};
    RECT part = canvas_visible_area(canvas);
    part.right += 2, part.bottom += 2;
    if (!IntersectRect(&part, &part, &all)) return;
    if (canvas->zoom < 1) {
        const int width = (int)(GROUND_WIDTH * canvas->zoom + 0.5), height = (int)(GROUND_HEIGHT * canvas->zoom + 0.5);
        const POINT corner = canvas_to_window(canvas, 0, 0);
        if (scaled_update(&canvas->scaled, canvas->scene, width, height, &part)) {
            BitBlt(dc, corner.x, corner.y, width, height, canvas->scaled.dc, 0, 0, SRCCOPY);
            return;
        }
    }
    const POINT a = canvas_to_window(canvas, part.left, part.top), b = canvas_to_window(canvas, part.right, part.bottom);
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchBlt(dc, a.x, a.y, b.x - a.x, b.y - a.y, canvas->scene->dc, part.left, part.top, part.right - part.left,
               part.bottom - part.top, SRCCOPY);
}

/* Keeps the picture behind the window, because making one takes time. */
static HDC paint_buffer(Canvas* canvas, HDC window_dc, SIZE size) {
    if (canvas->buffer && canvas->buffer_size.cx == size.cx && canvas->buffer_size.cy == size.cy) return canvas->buffer;
    if (!canvas->buffer) canvas->buffer = CreateCompatibleDC(window_dc);
    HGDIOBJ old = SelectObject(canvas->buffer, CreateCompatibleBitmap(window_dc, size.cx, size.cy));
    DeleteObject(old); /* the one that comes with a new DC stays, it cannot be deleted */
    canvas->buffer_size = size;
    return canvas->buffer;
}

static void paint(Canvas* canvas) {
    PAINTSTRUCT paint;
    RECT client;
    HDC window_dc = BeginPaint(canvas->window, &paint);
    GetClientRect(canvas->window, &client);
    HDC dc = paint_buffer(canvas, window_dc, (SIZE){max(1, client.right), max(1, client.bottom)});
    FillRect(dc, &client, GetSysColorBrush(COLOR_APPWORKSPACE));
    if (canvas->document) {
        draw_scene(canvas, dc);
        draw_overlays(canvas, dc);
    }
    BitBlt(window_dc, 0, 0, client.right, client.bottom, dc, 0, 0, SRCCOPY);
    EndPaint(canvas->window, &paint);
}

/* ---- mouse and keyboard ---- */

RECT canvas_drag_frame(const Canvas* canvas) {
    return (RECT){min(canvas->drag_start.x, canvas->mouse.x), min(canvas->drag_start.y, canvas->mouse.y),
                  max(canvas->drag_start.x, canvas->mouse.x), max(canvas->drag_start.y, canvas->mouse.y)};
}

void canvas_begin_drag(Canvas* canvas, int kind) {
    canvas->drag = kind;
    canvas->drag_start = canvas->mouse;
    canvas->dragged = false;
    SetCapture(canvas->window);
}

/* Cell of the building that canvas_pick would take, or -1. */
static int cell_to_pick(const Canvas* canvas) {
    const Map* map = &canvas->document->map;
    if (canvas->mouse_inside) {
        const POINT ground = to_ground(canvas, canvas->mouse);
        const int visible = scene_object_at(canvas->scene, map, canvas->assets, ground.x, ground.y);
        const int cell = canvas_cell_under_mouse(canvas); /* lamps and signs are hard to hit */
        return visible >= 0 || cell < 0 || map->tiles[cell].object == NO_OBJECT ? visible : cell;
    }
    for (int cell = 0; canvas->selected_count > 0 && cell < cell_count(canvas); cell++)
        if (canvas->selected[cell] && map->tiles[cell].object != NO_OBJECT) return cell;
    return -1;
}

bool canvas_pick(Canvas* canvas) {
    if (!canvas->document || canvas->drag != DRAG_NONE) return false;
    int cells[MAX_PARTS];
    const int cell = cell_to_pick(canvas);
    if (cell < 0 || composite_cells(&canvas->document->map, cell, cells) == 0) return false;
    const int object = canvas->document->map.tiles[cells[0]].object; /* the main one of its parts */
    if (!assets_placeable(canvas->assets, object)) return false;
    if (canvas->tool != TOOL_OBJECTS) canvas_set_tool(canvas, TOOL_OBJECTS);
    canvas_set_brush(canvas, object);
    return true;
}

static void left_button_down(Canvas* canvas, bool add) {
    if (canvas_edits_paths(canvas)) {
        path_button_down(canvas, add);
        return;
    }
    if (canvas->tool == TOOL_GROUND) {
        ground_button_down(canvas);
        return;
    }
    if (canvas->tool == TOOL_CROSSINGS) {
        begin_stroke(canvas);
        InvalidateRect(canvas->window, NULL, FALSE);
        return;
    }
    if (canvas->brush != NO_OBJECT) {
        place_brush(canvas);
        return;
    }
    const POINT ground = to_ground(canvas, canvas->mouse);
    const int cell = scene_object_at(canvas->scene, &canvas->document->map, canvas->assets, ground.x, ground.y);
    if (!add && (cell < 0 || !canvas->selected[cell])) select_none(canvas);
    if (cell < 0) {
        canvas_begin_drag(canvas, DRAG_FRAME);
    } else {
        select_building(canvas, cell, add ? !canvas->selected[cell] : true);
        canvas->drag_cell = cell;
        if (canvas->selected[cell]) canvas_begin_drag(canvas, DRAG_OBJECTS);
    }
    InvalidateRect(canvas->window, NULL, FALSE);
    notify(canvas, CANVAS_POINTED);
}

/* Selects objects whose cell is inside the frame. */
static void select_frame(Canvas* canvas) {
    const POINT a = to_ground(canvas, canvas->drag_start), b = to_ground(canvas, canvas->mouse);
    const RECT frame = {min(a.x, b.x), min(a.y, b.y), max(a.x, b.x), max(a.y, b.y)};
    for (int cell = 0; cell < cell_count(canvas); cell++) {
        POINT corners[4];
        if (canvas->document->map.tiles[cell].object == NO_OBJECT) continue;
        scene_cell_outline(&canvas->document->map, cell, corners);
        const POINT middle = {corners[0].x, corners[1].y};
        if (PtInRect(&frame, middle)) select_building(canvas, cell, true);
    }
}

static void end_drag(Canvas* canvas) {
    const int kind = canvas->drag;
    if (canvas_edits_paths(canvas) && kind != DRAG_VIEW)
        path_button_up(canvas);
    else if (canvas->dragged && kind == DRAG_OBJECTS)
        drop_objects(canvas);
    else if (canvas->dragged && kind == DRAG_FRAME)
        select_frame(canvas);
    else if (kind == DRAG_CROSSINGS)
        end_stroke(canvas);
    else if (kind == DRAG_GROUND)
        ground_button_up(canvas);
    canvas->drag = DRAG_NONE;
    ReleaseCapture();
    InvalidateRect(canvas->window, NULL, FALSE);
    notify(canvas, CANVAS_POINTED);
}

static void mouse_moved(Canvas* canvas, POINT mouse) {
    const POINT last = canvas->mouse;
    canvas->mouse = mouse;
    if (!canvas->mouse_inside) {
        TRACKMOUSEEVENT leave = {sizeof leave, TME_LEAVE, canvas->window, 0};
        TrackMouseEvent(&leave);
        canvas->mouse_inside = true;
    }
    if (canvas->drag != DRAG_NONE &&
        (abs(mouse.x - canvas->drag_start.x) >= DRAG_THRESHOLD || abs(mouse.y - canvas->drag_start.y) >= DRAG_THRESHOLD))
        canvas->dragged = true;
    ground_mouse_moved(canvas);
    if (canvas->drag == DRAG_CROSSINGS) {
        const int steps = max(abs(mouse.x - last.x), abs(mouse.y - last.y)) / 4 + 1; /* a fast mouse skips cells */
        for (int i = 1; i <= steps; i++) {
            const POINT between = {last.x + (mouse.x - last.x) * i / steps, last.y + (mouse.y - last.y) * i / steps};
            const int cell = cell_at(canvas, between);
            if (cell >= 0) canvas->stroke[cell] = true;
        }
    }
    if (canvas->drag == DRAG_VIEW)
        move_view(canvas, canvas->x + (last.x - mouse.x) / canvas->zoom, canvas->y + (last.y - mouse.y) / canvas->zoom);
    else if (canvas->drag != DRAG_NONE || canvas->brush != NO_OBJECT || canvas->tool != TOOL_OBJECTS)
        InvalidateRect(canvas->window, NULL, FALSE);
    notify(canvas, CANVAS_POINTED);
}

static void key_down(Canvas* canvas, WPARAM key) {
    RECT client;
    GetClientRect(canvas->window, &client);
    const double step = 120 / canvas->zoom;
    switch (key) {
        case VK_LEFT:
            move_view(canvas, canvas->x - step, canvas->y);
            break;
        case VK_RIGHT:
            move_view(canvas, canvas->x + step, canvas->y);
            break;
        case VK_UP:
            move_view(canvas, canvas->x, canvas->y - step);
            break;
        case VK_DOWN:
            move_view(canvas, canvas->x, canvas->y + step);
            break;
    }
}

static LRESULT CALLBACK canvas_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    Canvas* canvas = (Canvas*)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (message == WM_NCCREATE) {
        canvas = ((CREATESTRUCTW*)lparam)->lpCreateParams;
        canvas->window = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, (LONG_PTR)canvas);
    }
    if (!canvas) return DefWindowProcW(window, message, wparam, lparam);
    if (message == WM_PAINT) {
        paint(canvas);
        return 0;
    }
    if (message == WM_ERASEBKGND) return 1;
    if (!canvas->document) return DefWindowProcW(window, message, wparam, lparam);
    const POINT mouse = {GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
    switch (message) {
        case WM_SIZE:
            move_view(canvas, canvas->x, canvas->y);
            return 0;
        case WM_LBUTTONDOWN:
            SetFocus(window);
            canvas->mouse = mouse;
            if (canvas->drag == DRAG_NONE) left_button_down(canvas, wparam & (MK_CONTROL | MK_SHIFT));
            return 0;
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN:
            SetFocus(window);
            canvas->mouse = mouse;
            if (canvas->drag == DRAG_NONE) canvas_begin_drag(canvas, DRAG_VIEW);
            return 0;
        case WM_LBUTTONUP:
            if (canvas->drag != DRAG_NONE && canvas->drag != DRAG_VIEW) end_drag(canvas);
            return 0;
        case WM_RBUTTONUP:
        case WM_MBUTTONUP:
            if (canvas->drag != DRAG_VIEW) return 0;
            const bool clicked = !canvas->dragged;
            end_drag(canvas);
            if (clicked) canvas_cancel(canvas);
            return 0;
        case WM_CAPTURECHANGED:
            canvas->drag = DRAG_NONE;
            free(canvas->stroke);
            canvas->stroke = NULL;
            InvalidateRect(window, NULL, FALSE);
            return 0;
        case WM_MOUSEMOVE:
            mouse_moved(canvas, mouse);
            return 0;
        case WM_MOUSELEAVE:
            canvas->mouse_inside = false;
            InvalidateRect(window, NULL, FALSE);
            notify(canvas, CANVAS_POINTED);
            return 0;
        case WM_MOUSEWHEEL: {
            POINT around = mouse; /* screen coordinates here */
            ScreenToClient(window, &around);
            canvas_zoom(canvas, GET_WHEEL_DELTA_WPARAM(wparam) > 0 ? 1 : -1, around);
            return 0;
        }
        case WM_KEYDOWN:
            key_down(canvas, wparam);
            break;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

bool canvas_register(HINSTANCE instance) {
    WNDCLASSW info;
    memset(&info, 0, sizeof info);
    info.lpfnWndProc = canvas_proc;
    info.hInstance = instance;
    info.lpszClassName = CLASS_NAME;
    info.hCursor = LoadCursor(NULL, IDC_ARROW);
    return RegisterClassW(&info) != 0;
}

HWND canvas_create(Canvas* canvas, HWND parent, int id) {
    canvas->brush = NO_OBJECT;
    canvas->flat_paths = true; /* so that one can see what is behind the buildings */
    canvas->zoom = 0.7;
    return CreateWindowExW(WS_EX_CLIENTEDGE, CLASS_NAME, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, parent,
                           (HMENU)(INT_PTR)id, NULL, canvas);
}
