#include "ground_tool.h"

#include <stdlib.h>
#include <string.h>

#include "canvas.h"

static const Map* map_of(const Canvas* canvas) { return &canvas->document->map; }

static size_t cell_count(const Canvas* canvas) { return (size_t)map_of(canvas)->columns * map_of(canvas)->rows; }

/* ---- resources ---- */

bool ground_prepare(Canvas* canvas) {
    GroundTool* tool = &canvas->ground;
    if (!canvas->document) return false;
    if (tool->source.pixels) return true;
    HCURSOR cursor = SetCursor(LoadCursor(NULL, IDC_WAIT));
    const bool ok = source_open(&tool->source, canvas->assets, canvas->game_dir, canvas->document->base) &&
                    tool->source.map.columns == map_of(canvas)->columns && tool->source.map.rows == map_of(canvas)->rows;
    if (ok) document_find_surfaces(canvas->document, &tool->source);
    SetCursor(cursor);
    return ok;
}

static void drop_stamp(GroundTool* tool) {
    if (tool->stamp_bitmap) DeleteObject(tool->stamp_bitmap);
    tool->stamp_bitmap = NULL;
    stamp_free(&tool->stamp);
}

static void show_other(Canvas* canvas) {
    const GroundTool* tool = &canvas->ground;
    const uint32_t* other = tool->copying && !tool->stamp_bitmap ? tool->other.pixels : NULL;
    if (canvas->scene->other_ground == other) return;
    canvas->scene->other_ground = other;
    canvas_redraw_scene(canvas);
}

void ground_leave(Canvas* canvas) {
    GroundTool* tool = &canvas->ground;
    drop_stamp(tool);
    source_close(&tool->other);
    tool->copying = false;
    tool->start = tool->end = -1;
    if (tool->surface == SURFACE_OTHER) tool->surface = SURFACE_PAVEMENT;
    show_other(canvas);
}

void ground_close(Canvas* canvas) {
    canvas->scene->other_ground = NULL;
    drop_stamp(&canvas->ground);
    source_close(&canvas->ground.other);
    source_close(&canvas->ground.source);
    canvas->ground.start = canvas->ground.end = -1;
}

bool ground_has_surface(const Canvas* canvas, Surface surface) {
    const GroundSource* source = &canvas->ground.source;
    for (int i = 0; i < source->cell_count; i++)
        if (source->surfaces[source->cells[i]] == surface) return true;
    return false;
}

void ground_use_surface(Canvas* canvas, Surface surface) {
    ground_leave(canvas);
    canvas->ground.surface = surface;
    canvas_refresh(canvas);
}

bool ground_use_copying(Canvas* canvas, const char* id) {
    GroundTool* tool = &canvas->ground;
    ground_leave(canvas);
    HCURSOR cursor = SetCursor(LoadCursor(NULL, IDC_WAIT));
    tool->copying = true;
    const bool ok = !id || source_open(&tool->other, canvas->assets, canvas->game_dir, id);
    show_other(canvas);
    SetCursor(cursor);
    canvas_refresh(canvas);
    return ok;
}

/* ---- changing the ground ---- */

/* Finishes an edit. Zebra crossings follow the surfaces. */
static void apply(Canvas* canvas, GroundEdit* edit, const bool* crossings_too) {
    const Map* map = map_of(canvas);
    GroundChange change = ground_edit_end(edit);
    Change* tiles = malloc(cell_count(canvas) * sizeof *tiles);
    int count = 0;
    for (int cell = 0; cell < change.cells; cell++) {
        const uint8_t surface = canvas->document->surfaces[cell];
        const bool changed = surface != change.surfaces[cell];
        if (!changed && !(crossings_too && crossings_too[cell])) continue;
        tiles[count].cell = cell;
        tiles[count].after = map->tiles[cell];
        tiles[count++].after.crossing =
            changed ? surface == SURFACE_CROSSING && map->tiles[cell].object == NO_OBJECT : !map->tiles[cell].crossing;
    }
    canvas_apply_ground(canvas, change, tiles, count);
    free(tiles);
}

static void paint(Canvas* canvas, const bool* marked, Surface surface) {
    HCURSOR cursor = SetCursor(LoadCursor(NULL, IDC_WAIT));
    GroundEdit edit;
    ground_edit_begin(&edit, map_of(canvas), canvas->document->ground, canvas->document->surfaces);
    ground_paint(&edit, &canvas->ground.source, marked, surface);
    apply(canvas, &edit, NULL);
    SetCursor(cursor);
}

void ground_fill(Canvas* canvas, Surface surface) {
    if (!ground_prepare(canvas)) return;
    bool* marked = malloc(cell_count(canvas) * sizeof *marked);
    memset(marked, true, cell_count(canvas) * sizeof *marked);
    paint(canvas, marked, surface);
    free(marked);
}

void ground_paint_lanes(Canvas* canvas) {
    if (!ground_prepare(canvas)) return;
    bool* marked = calloc(cell_count(canvas), sizeof *marked);
    network_mark_cells(map_of(canvas), CAR_LANES, marked);
    int count = 0;
    for (size_t cell = 0; cell < cell_count(canvas); cell++) {
        const uint8_t surface = canvas->document->surfaces[cell];
        /* leaves bridges and the like alone */
        marked[cell] = marked[cell] && surface != SURFACE_ROAD && surface != SURFACE_CROSSING && surface != SURFACE_OTHER;
        count += marked[cell];
    }
    if (count > 0) paint(canvas, marked, SURFACE_ROAD);
    free(marked);
}

void ground_paint_crossings(Canvas* canvas, const bool* marked, bool crossing) {
    const Map* map = map_of(canvas);
    if (!ground_prepare(canvas)) return;
    bool *road = calloc(cell_count(canvas), sizeof *road), *plain = calloc(cell_count(canvas), sizeof *plain);
    for (size_t cell = 0; cell < cell_count(canvas); cell++) {
        const uint8_t surface = canvas->document->surfaces[cell];
        if (!marked[cell] || (crossing && map->tiles[cell].object != NO_OBJECT)) continue;
        if (surface == SURFACE_ROAD || surface == SURFACE_CROSSING)
            road[cell] = true;
        else
            plain[cell] = map->tiles[cell].crossing != crossing;
    }
    GroundEdit edit;
    ground_edit_begin(&edit, map, canvas->document->ground, canvas->document->surfaces);
    ground_paint(&edit, &canvas->ground.source, road, crossing ? SURFACE_CROSSING : SURFACE_ROAD);
    apply(canvas, &edit, plain);
    free(road);
    free(plain);
}

/* ---- area ---- */

typedef struct {
    int column, row, columns, rows;
} Area;

const Map* ground_shown_map(const Canvas* canvas) {
    return canvas->scene->other_ground ? &canvas->ground.other.map : map_of(canvas);
}

static bool current_area(const Canvas* canvas, Area* area) {
    const GroundTool* tool = &canvas->ground;
    const int width = ground_shown_map(canvas)->columns;
    if (tool->start < 0 || tool->end < 0) return false;
    area->column = min(tool->start % width, tool->end % width);
    area->row = min(tool->start / width, tool->end / width);
    area->columns = abs(tool->start % width - tool->end % width) + 1;
    area->rows = abs(tool->start / width - tool->end / width) + 1;
    if (!tool->copying && tool->surface == SURFACE_ROAD) { /* one lane in each direction */
        area->columns = max(2, area->columns);
        area->rows = max(2, area->rows);
    }
    area->columns = min(area->columns, width - area->column);
    area->rows = min(area->rows, ground_shown_map(canvas)->rows - area->row);
    return true;
}

bool ground_area_size(const Canvas* canvas, int* columns, int* rows) {
    Area area;
    if (canvas->drag != DRAG_GROUND || !current_area(canvas, &area)) return false;
    *columns = area.columns;
    *rows = area.rows;
    return true;
}

/* Cell for the stamp's first cell, so that its middle is under the mouse. */
static int stamp_cell(const Canvas* canvas) {
    const Map* map = map_of(canvas);
    const int cell = canvas_cell_under_mouse(canvas);
    if (cell < 0) return -1;
    const int column = cell % map->columns - canvas->ground.stamp.columns / 2;
    const int row = cell / map->columns - canvas->ground.stamp.rows / 2;
    return column < 0 || row < 0 ? -1 : row * map->columns + column;
}

static HBITMAP stamp_picture(const Stamp* stamp) {
    BITMAPINFO info;
    void* data = NULL;
    memset(&info, 0, sizeof info);
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = stamp->width;
    info.bmiHeader.biHeight = -stamp->height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    HBITMAP bitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &data, NULL, 0);
    for (int y = 0; bitmap && y < stamp->height; y++)
        for (int x = 0; x < stamp->width; x++)
            ((uint32_t*)data)[y * stamp->width + x] =
                stamp_coverage(stamp, x, y) > 0.5 ? stamp->pixels[y * stamp->width + x] : 0;
    return bitmap;
}

/* ---- mouse ---- */

void ground_button_down(Canvas* canvas) {
    GroundTool* tool = &canvas->ground;
    if (!ground_prepare(canvas)) return;
    if (tool->stamp_bitmap) {
        const int cell = stamp_cell(canvas);
        if (cell < 0) return;
        GroundEdit edit;
        ground_edit_begin(&edit, map_of(canvas), canvas->document->ground, canvas->document->surfaces);
        ground_paste(&edit, &tool->stamp, cell);
        apply(canvas, &edit, NULL);
        return;
    }
    tool->start = tool->end = canvas_cell_under_mouse(canvas);
    if (tool->start >= 0) canvas_begin_drag(canvas, DRAG_GROUND);
    canvas_refresh(canvas);
}

void ground_mouse_moved(Canvas* canvas) {
    const int cell = canvas_cell_under_mouse(canvas);
    if (canvas->drag == DRAG_GROUND && cell >= 0) canvas->ground.end = cell;
}

void ground_button_up(Canvas* canvas) {
    GroundTool* tool = &canvas->ground;
    const Map* map = ground_shown_map(canvas);
    Area area;
    const bool drawn = current_area(canvas, &area);
    tool->start = tool->end = -1;
    if (!drawn) return;
    const int first = area.row * map->columns + area.column;
    if (tool->copying) {
        const bool other = canvas->scene->other_ground != NULL;
        stamp_take(&tool->stamp, map, other ? tool->other.pixels : canvas->document->ground,
                   other ? tool->other.surfaces : canvas->document->surfaces, first, area.columns, area.rows);
        tool->stamp_bitmap = stamp_picture(&tool->stamp);
        show_other(canvas);
        return;
    }
    bool* marked = calloc(cell_count(canvas), sizeof *marked);
    for (int row = 0; row < area.rows; row++)
        for (int column = 0; column < area.columns; column++) marked[first + row * map->columns + column] = true;
    paint(canvas, marked, tool->surface);
    free(marked);
}

void ground_cancel(Canvas* canvas) {
    drop_stamp(&canvas->ground);
    show_other(canvas);
    canvas_refresh(canvas);
}

/* ---- drawing ---- */

static void draw_area(const Canvas* canvas, HDC dc, const Area* area) {
    const Map* map = ground_shown_map(canvas);
    const int left = area->column, top = area->row, right = left + area->columns - 1, bottom = top + area->rows - 1;
    const int cells[4] = {top * map->columns + left, top * map->columns + right, bottom * map->columns + right,
                          bottom * map->columns + left};
    POINT outline[5];
    for (int i = 0; i < 4; i++) {
        POINT corners[4];
        scene_cell_outline(map, cells[i], corners);
        outline[i] = canvas_to_window(canvas, corners[i].x, corners[i].y);
    }
    outline[4] = outline[0];
    HPEN pen = CreatePen(PS_SOLID, 3, SELECTION_COLOUR);
    HGDIOBJ old = SelectObject(dc, pen);
    Polyline(dc, outline, 5);
    SelectObject(dc, old);
    DeleteObject(pen);
}

void ground_draw(const Canvas* canvas, HDC dc) {
    const GroundTool* tool = &canvas->ground;
    const Map* map = map_of(canvas);
    Area area;
    if (canvas->drag == DRAG_GROUND && current_area(canvas, &area)) {
        draw_area(canvas, dc, &area);
        return;
    }
    if (canvas->drag != DRAG_NONE) return;
    if (tool->stamp_bitmap) {
        const int cell = stamp_cell(canvas);
        if (cell < 0) return;
        const POINT corner = ground_cell_corner(map, cell);
        const POINT a = canvas_to_window(canvas, corner.x + tool->stamp.left, corner.y + tool->stamp.top);
        const POINT b = canvas_to_window(canvas, corner.x + tool->stamp.left + tool->stamp.width,
                                         corner.y + tool->stamp.top + tool->stamp.height);
        HDC source = CreateCompatibleDC(dc);
        HGDIOBJ old = SelectObject(source, tool->stamp_bitmap);
        const BLENDFUNCTION blend = {AC_SRC_OVER, 0, 220, AC_SRC_ALPHA};
        AlphaBlend(dc, a.x, a.y, max(1, b.x - a.x), max(1, b.y - a.y), source, 0, 0, tool->stamp.width, tool->stamp.height,
                   blend);
        SelectObject(source, old);
        DeleteDC(source);
        area = (Area){cell % map->columns, cell / map->columns, tool->stamp.columns, tool->stamp.rows};
        area.columns = min(area.columns, map->columns - area.column);
        area.rows = min(area.rows, map->rows - area.row);
        draw_area(canvas, dc, &area);
        return;
    }
    const int cell = canvas_cell_under_mouse(canvas);
    if (cell < 0) return;
    area = (Area){cell % map->columns, cell / map->columns, 1, 1};
    if (!tool->copying && tool->surface == SURFACE_ROAD && area.column + 1 < map->columns && area.row + 1 < map->rows)
        area.columns = area.rows = 2;
    draw_area(canvas, dc, &area);
}
