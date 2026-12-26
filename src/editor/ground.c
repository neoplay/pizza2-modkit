#include "ground.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../tga.h"
#include "quantize.h"

enum { CELL_WIDTH = 64, CELL_HEIGHT = 32, SEAM = 3 /* pixels in which two cells blend */ };
enum { BOX_LEFT = 2 * SEAM, BOX_TOP = SEAM, BOX_WIDTH = CELL_WIDTH + 2 * BOX_LEFT, BOX_HEIGHT = CELL_HEIGHT + 2 * BOX_TOP };
enum { PATCH_COLUMNS = GROUND_WIDTH / PATCH_WIDTH, PATCH_ROWS = GROUND_HEIGHT / PATCH_HEIGHT };

static uint32_t random_state;
static uint32_t next_random(void) {
    random_state = random_state * 1664525u + 1013904223u;
    return random_state >> 8;
}

/* Fixed noise between 0 and 1. Seams mix the pixels of both sides instead of their colours, so that the picture keeps to
   the 256 colours of its city. */
static double noise(int x, int y) {
    uint32_t value = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    value = (value ^ value >> 13) * 1274126177u;
    return (double)((value ^ value >> 16) & 0xffff) / 65536;
}

/* ---- source ---- */

static bool fully_visible(const Map* map, int cell) {
    const POINT corner = ground_cell_corner(map, cell);
    return corner.x >= BOX_LEFT && corner.y >= BOX_TOP && corner.x + CELL_WIDTH + BOX_LEFT <= GROUND_WIDTH &&
           corner.y + CELL_HEIGHT + BOX_TOP <= GROUND_HEIGHT;
}

static bool visible(const Map* map, int cell) {
    const POINT corner = ground_cell_corner(map, cell);
    return corner.x > -CELL_WIDTH && corner.y > -CELL_HEIGHT && corner.x < GROUND_WIDTH && corner.y < GROUND_HEIGHT;
}

static bool has_surroundings(const Map* map, int cell) {
    const int column = cell % map->columns, row = cell / map->columns;
    return column >= 2 && row >= 2 && column < map->columns - 2 && row < map->rows - 2;
}

bool source_open(GroundSource* source, Assets* assets, const wchar_t* game_dir, const char* id) {
    wchar_t path[PATH_CAP];
    char name[32];
    Buffer file;
    memset(source, 0, sizeof *source);
    format_path(path, PATH_CAP, L"%ls\\Isokarten\\%hs.iso", game_dir, id);
    if (!read_file(path, &file)) return false;
    const bool loaded = map_load(&source->map, &file, &assets->objects);
    buffer_free(&file);
    if (!loaded) return false;
    snprintf(name, sizeof name, "backgrounds\\%s.tga", id);
    source->pixels = malloc(GROUND_WIDTH * GROUND_HEIGHT * sizeof *source->pixels);
    bool ok = source->pixels && pak_read_named(&assets->archive, name, &file);
    if (ok) {
        ok = ground_decode(&file, source->pixels);
        buffer_free(&file);
    }
    if (!ok) {
        source_close(source);
        return false;
    }
    const int cells = source->map.columns * source->map.rows;
    source->surfaces = malloc((size_t)cells);
    source->cells = malloc((size_t)cells * sizeof *source->cells);
    surfaces_find(&source->map, source->pixels, source->surfaces);
    for (int cell = 0; cell < cells; cell++)
        if (source->surfaces[cell] != SURFACE_OTHER && has_surroundings(&source->map, cell) &&
            fully_visible(&source->map, cell))
            source->cells[source->cell_count++] = cell;
    snprintf(source->id, sizeof source->id, "%s", id);
    return true;
}

void source_close(GroundSource* source) {
    if (source->map.tiles) map_free(&source->map);
    free(source->pixels);
    free(source->surfaces);
    free(source->cells);
    memset(source, 0, sizeof *source);
}

/* ---- changes ---- */

void ground_edit_begin(GroundEdit* edit, const Map* map, uint32_t* pixels, uint8_t* surfaces) {
    memset(edit, 0, sizeof *edit);
    edit->map = map;
    edit->pixels = pixels;
    edit->surfaces = surfaces;
    edit->touched = calloc(PATCH_COLUMNS * PATCH_ROWS, sizeof *edit->touched);
    edit->change.cells = map->columns * map->rows;
    edit->change.surfaces = malloc((size_t)edit->change.cells);
    memcpy(edit->change.surfaces, surfaces, (size_t)edit->change.cells);
}

GroundChange ground_edit_end(GroundEdit* edit) {
    free(edit->touched);
    return edit->change;
}

static void copy_patch(uint32_t* target, int target_width, const uint32_t* from, int from_width) {
    for (int y = 0; y < PATCH_HEIGHT; y++)
        memcpy(target + y * target_width, from + y * from_width, PATCH_WIDTH * sizeof *target);
}

/* Remembers the picture before it is changed inside this area. */
static void remember(GroundEdit* edit, int left, int top, int right, int bottom) {
    left = max(0, left) / PATCH_WIDTH;
    top = max(0, top) / PATCH_HEIGHT;
    right = (min(GROUND_WIDTH, right) + PATCH_WIDTH - 1) / PATCH_WIDTH;
    bottom = (min(GROUND_HEIGHT, bottom) + PATCH_HEIGHT - 1) / PATCH_HEIGHT;
    for (int y = top; y < bottom; y++) {
        for (int x = left; x < right; x++) {
            if (edit->touched[y * PATCH_COLUMNS + x]) continue;
            edit->touched[y * PATCH_COLUMNS + x] = true;
            GroundChange* change = &edit->change;
            if (change->count % 64 == 0)
                change->patches = realloc(change->patches, (size_t)(change->count + 64) * sizeof *change->patches);
            GroundPatch* patch = malloc(sizeof *patch);
            patch->x = x * PATCH_WIDTH;
            patch->y = y * PATCH_HEIGHT;
            copy_patch(patch->pixels, PATCH_WIDTH, edit->pixels + patch->y * GROUND_WIDTH + patch->x, GROUND_WIDTH);
            change->patches[change->count++] = patch;
        }
    }
}

void ground_change_swap(GroundChange* change, uint32_t* pixels, uint8_t* surfaces) {
    GroundPatch other;
    if (!change->surfaces) return;
    for (int i = 0; i < change->count; i++) {
        GroundPatch* patch = change->patches[i];
        uint32_t* place = pixels + patch->y * GROUND_WIDTH + patch->x;
        copy_patch(other.pixels, PATCH_WIDTH, place, GROUND_WIDTH);
        copy_patch(place, GROUND_WIDTH, patch->pixels, PATCH_WIDTH);
        copy_patch(patch->pixels, PATCH_WIDTH, other.pixels, PATCH_WIDTH);
    }
    for (int i = 0; i < change->cells; i++) {
        const uint8_t surface = surfaces[i];
        surfaces[i] = change->surfaces[i];
        change->surfaces[i] = surface;
    }
}

void ground_change_free(GroundChange* change) {
    for (int i = 0; i < change->count; i++) free(change->patches[i]);
    free(change->patches);
    free(change->surfaces);
    memset(change, 0, sizeof *change);
}

RECT ground_change_area(const GroundChange* change) {
    RECT area = {0, 0, 0, 0};
    for (int i = 0; i < change->count; i++) {
        const GroundPatch* patch = change->patches[i];
        const RECT place = {patch->x, patch->y, patch->x + PATCH_WIDTH, patch->y + PATCH_HEIGHT};
        UnionRect(&area, &area, &place);
    }
    return area;
}

/* ---- painting ---- */

/* Importance of the surfaces around a cell. Those next to it decide about kerbs, the others about road markings. */
enum { REACH = 2, SURROUNDINGS = (2 * REACH + 1) * (2 * REACH + 1) };
static const int WEIGHTS[SURROUNDINGS] = {1, 1, 2, 1, 1, 1, 6, 14, 6, 1, 2, 14, 0, 14, 2, 1, 6, 14, 6, 1, 1, 1, 2, 1, 1};
enum { NO_MATCH = 100000, TOLERANCE = 6, MAX_CANDIDATES = 200, MISMATCH_COST = 3 /* halves of a brightness step */ };

/* Pixels of a cell's box with their distance to the edge of the diamond: positive inside. */
static double inside_distance(int x, int y) {
    return (1 - (fabs(x - BOX_LEFT - 31.5) / 32 + fabs(y - BOX_TOP - 15.5) / 16)) * 14.4;
}

typedef struct {
    int x, y;
} Pixel;

typedef struct {
    const GroundSource* source;
    GroundEdit* edit;
    uint8_t* contexts;                      /* SURROUNDINGS surfaces for each source cell */
    int* index;                             /* of source cells, by cell; -1 if it cannot be copied */
    uint8_t wanted[SURROUNDINGS];           /* those that the mismatches belong to */
    int *mismatches, least;                 /* of all source cells; often the same for many cells in a row */
    int* picks;                             /* source cell of each painted cell, or -1 */
    Pixel seams[4][BOX_WIDTH * BOX_HEIGHT]; /* outside the diamond, by the neighbour they lie in */
    int seam_counts[4];
} Painter;

static const int SIDES[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}}; /* column, row */

static void prepare(Painter* painter, GroundEdit* edit, const GroundSource* source) {
    const Map* map = &source->map;
    painter->source = source;
    painter->edit = edit;
    painter->contexts = malloc((size_t)source->cell_count * SURROUNDINGS);
    painter->index = malloc((size_t)(map->columns * map->rows) * sizeof *painter->index);
    painter->mismatches = malloc((size_t)source->cell_count * sizeof *painter->mismatches);
    painter->least = -1;
    painter->picks = malloc((size_t)(edit->map->columns * edit->map->rows) * sizeof *painter->picks);
    for (int i = 0; i < map->columns * map->rows; i++) painter->index[i] = -1;
    for (int i = 0; i < edit->map->columns * edit->map->rows; i++) painter->picks[i] = -1;
    for (int i = 0; i < source->cell_count; i++) {
        painter->index[source->cells[i]] = i;
        for (int k = 0; k < SURROUNDINGS; k++) {
            const int column = k % (2 * REACH + 1) - REACH, row = k / (2 * REACH + 1) - REACH;
            painter->contexts[i * SURROUNDINGS + k] = source->surfaces[source->cells[i] + row * map->columns + column];
        }
    }
    for (int y = 0; y < BOX_HEIGHT; y++) {
        for (int x = 0; x < BOX_WIDTH; x++) {
            const double distance = inside_distance(x, y);
            if (distance > 0 || distance <= -SEAM) continue;
            const bool right = x >= BOX_LEFT + 32, lower = y >= BOX_TOP + 16;
            const int side = right ? (lower ? 1 : 0) : (lower ? 2 : 3);
            painter->seams[side][painter->seam_counts[side]++] = (Pixel){x, y};
        }
    }
}

static void finish(Painter* painter) {
    free(painter->contexts);
    free(painter->index);
    free(painter->mismatches);
    free(painter->picks);
}

static int context_mismatch(const uint8_t* context, const uint8_t* wanted) {
    if (context[SURROUNDINGS / 2] != wanted[SURROUNDINGS / 2]) return NO_MATCH;
    int mismatch = 0;
    for (int k = 0; k < SURROUNDINGS; k++) {
        if (context[k] == wanted[k]) continue;
        /* Unknown things must not be copied, but it is hard to find a cell that fits next to them. */
        mismatch += wanted[k] == SURFACE_OTHER ? WEIGHTS[k] * 3 / 10 : WEIGHTS[k];
        if (context[k] == SURFACE_OTHER) mismatch += WEIGHTS[k] * 3 / 2;
    }
    return mismatch;
}

/* Average difference between the picture around a cell and the surroundings of a source cell. Gives up early if it is
   certainly above `limit`. */
static double seam_cost(const Painter* painter, POINT target, int source_cell, const bool sides[4], double limit) {
    const POINT from = ground_cell_corner(&painter->source->map, source_cell);
    long sum = 0, most = 0;
    int count = 0;
    for (int side = 0; side < 4; side++) most += sides[side] ? painter->seam_counts[side] : 0;
    most = limit * 3 * (double)most > 1e9 ? 1000000000 : (long)(limit * 3 * (double)most) + 1;
    for (int side = 0; side < 4; side++) {
        if (!sides[side]) continue;
        for (int i = 0; i < painter->seam_counts[side]; i++) {
            const int x = painter->seams[side][i].x - BOX_LEFT, y = painter->seams[side][i].y - BOX_TOP;
            const int u = target.x + x, v = target.y + y;
            if (u < 0 || v < 0 || u >= GROUND_WIDTH || v >= GROUND_HEIGHT) continue;
            const uint32_t a = painter->edit->pixels[v * GROUND_WIDTH + u];
            const uint32_t b = painter->source->pixels[(from.y + y) * GROUND_WIDTH + from.x + x];
            sum += abs((int)(a >> 16 & 0xff) - (int)(b >> 16 & 0xff)) + abs((int)(a >> 8 & 0xff) - (int)(b >> 8 & 0xff)) +
                   abs((int)(a & 0xff) - (int)(b & 0xff));
            count++;
        }
        if (sum > most) return 1e9;
    }
    return count ? (double)sum / count / 3 : 0;
}

static void copy_cell(const Painter* painter, POINT target, int source_cell) {
    const POINT from = ground_cell_corner(&painter->source->map, source_cell);
    remember(painter->edit, target.x - BOX_LEFT, target.y - BOX_TOP, target.x + CELL_WIDTH + BOX_LEFT,
             target.y + CELL_HEIGHT + BOX_TOP);
    for (int y = 0; y < BOX_HEIGHT; y++) {
        for (int x = 0; x < BOX_WIDTH; x++) {
            const int u = target.x + x - BOX_LEFT, v = target.y + y - BOX_TOP;
            if (u < 0 || v < 0 || u >= GROUND_WIDTH || v >= GROUND_HEIGHT) continue;
            const double distance = inside_distance(x, y);
            if (distance < 0 && 1 + distance / SEAM <= noise(u, v)) continue;
            painter->edit->pixels[v * GROUND_WIDTH + u] =
                painter->source->pixels[(from.y + y - BOX_TOP) * GROUND_WIDTH + from.x + x - BOX_LEFT];
        }
    }
}

/* `pending` marks cells that still show the old ground. */
static void paint_cell(Painter* painter, int cell, const bool* pending) {
    const Map* map = painter->edit->map;
    const GroundSource* source = painter->source;
    const POINT corner = ground_cell_corner(map, cell);
    uint8_t wanted[SURROUNDINGS];
    bool sides[4];
    for (int k = 0; k < SURROUNDINGS; k++) {
        const int column = k % (2 * REACH + 1) - REACH, row = k / (2 * REACH + 1) - REACH;
        wanted[k] = painter->edit->surfaces[cell + row * map->columns + column];
        /* outside the picture everything goes on as at its edge */
        if (!visible(map, cell + row * map->columns + column)) wanted[k] = wanted[SURROUNDINGS / 2];
    }
    wanted[SURROUNDINGS / 2] = painter->edit->surfaces[cell];
    for (int side = 0; side < 4; side++) sides[side] = !pending[cell + SIDES[side][0] + SIDES[side][1] * map->columns];

    if (painter->least < 0 || memcmp(wanted, painter->wanted, sizeof wanted) != 0) {
        memcpy(painter->wanted, wanted, sizeof wanted);
        painter->least = NO_MATCH;
        for (int i = 0; i < source->cell_count; i++) {
            painter->mismatches[i] = context_mismatch(painter->contexts + i * SURROUNDINGS, wanted);
            painter->least = min(painter->least, painter->mismatches[i]);
        }
    }
    const int *mismatches = painter->mismatches, least = painter->least;
    int candidates[MAX_CANDIDATES + 4], count = 0, seen = 0;
    for (int i = 0; least < NO_MATCH && i < source->cell_count; i++) {
        if (mismatches[i] > least + TOLERANCE) continue;
        /* keep a random choice */
        const int place = seen < MAX_CANDIDATES ? seen : (int)(next_random() % (uint32_t)(seen + 1));
        if (place < MAX_CANDIDATES) candidates[place] = i;
        seen++;
    }
    count = min(seen, MAX_CANDIDATES);
    for (int side = 0; side < 4; side++) { /* going on where a neighbour came from gives no seam at all */
        const int pick = painter->picks[cell + SIDES[side][0] + SIDES[side][1] * map->columns];
        if (pick < 0) continue;
        const int next = painter->index[pick - SIDES[side][0] - SIDES[side][1] * source->map.columns];
        if (next >= 0 && mismatches[next] <= least + TOLERANCE) candidates[count++] = next;
    }
    double best_cost = 1e9;
    int best = -1;
    for (int i = count - 1; i >= 0; i--) { /* the seamless ones are last, and make the others give up early */
        const int from = source->cells[candidates[i]];
        const double extra = mismatches[candidates[i]] * MISMATCH_COST / 2.0;
        if (extra >= best_cost) continue;
        const double cost = extra + seam_cost(painter, corner, from, sides, best_cost - extra);
        if (cost < best_cost) best = from, best_cost = cost;
    }
    if (best < 0) return;
    painter->picks[cell] = best;
    copy_cell(painter, corner, best);
}

void ground_paint(GroundEdit* edit, const GroundSource* source, const bool* marked, Surface surface) {
    const Map* map = edit->map;
    const int cells = map->columns * map->rows;
    bool *affected = calloc((size_t)cells, sizeof *affected), *pending = malloc((size_t)cells);
    for (int cell = 0; cell < cells; cell++) {
        if (!marked[cell] || !visible(map, cell) || !has_surroundings(map, cell)) continue;
        affected[cell] = true;
        if (edit->surfaces[cell] == surface) continue;
        edit->surfaces[cell] = (uint8_t)surface;
        for (int row = -1; row <= 1; row++)
            for (int column = -1; column <= 1; column++) affected[cell + row * map->columns + column] = true;
    }
    for (int cell = 0; cell < cells; cell++) /* unknown things are left alone */
        affected[cell] =
            affected[cell] && edit->surfaces[cell] != SURFACE_OTHER && visible(map, cell) && has_surroundings(map, cell);
    Painter* painter = calloc(1, sizeof *painter);
    prepare(painter, edit, source);
    random_state = 1;
    memcpy(pending, affected, (size_t)cells);
    for (int pass = 0; pass < 2; pass++) { /* the second time all neighbours are known */
        for (int depth = 0; depth < map->columns + map->rows - 1; depth++) {
            for (int column = max(0, depth - map->rows + 1); column <= min(depth, map->columns - 1); column++) {
                const int cell = (depth - column) * map->columns + column;
                if (!affected[cell]) continue;
                paint_cell(painter, cell, pending);
                pending[cell] = false;
            }
        }
    }
    finish(painter);
    free(painter);
    free(affected);
    free(pending);
}

/* ---- stamps ---- */

double stamp_coverage(const Stamp* stamp, int x, int y) {
    /* position in cells, seen from the back corner of the first cell */
    const double across = (x + stamp->left + 0.5 - 32) / 32, down = (y + stamp->top + 0.5) / 16;
    const double column = (down + across) / 2, row = (down - across) / 2;
    const double outside = max(max(-column, column - stamp->columns), max(-row, row - stamp->rows)) * 28; /* pixels */
    return outside <= 0 ? 1 : outside >= SEAM ? 0 : 1 - outside / SEAM;
}

void stamp_take(Stamp* stamp, const Map* map, const uint32_t* pixels, const uint8_t* surfaces, int cell, int columns,
                int rows) {
    stamp->columns = columns;
    stamp->rows = rows;
    stamp->left = -(rows - 1) * CELL_WIDTH / 2 - BOX_LEFT;
    stamp->top = -BOX_TOP;
    stamp->width = (columns + rows) * CELL_WIDTH / 2 + 2 * BOX_LEFT;
    stamp->height = (columns + rows) * CELL_HEIGHT / 2 + 2 * BOX_TOP;
    stamp->pixels = calloc((size_t)stamp->width * stamp->height, sizeof *stamp->pixels);
    stamp->surfaces = malloc((size_t)columns * rows);
    const POINT corner = ground_cell_corner(map, cell);
    for (int y = 0; y < stamp->height; y++) {
        for (int x = 0; x < stamp->width; x++) {
            const int u = corner.x + stamp->left + x, v = corner.y + stamp->top + y;
            if (u >= 0 && v >= 0 && u < GROUND_WIDTH && v < GROUND_HEIGHT)
                stamp->pixels[y * stamp->width + x] = pixels[v * GROUND_WIDTH + u];
        }
    }
    for (int row = 0; row < rows; row++)
        for (int column = 0; column < columns; column++)
            stamp->surfaces[row * columns + column] = surfaces[cell + row * map->columns + column];
}

void stamp_free(Stamp* stamp) {
    free(stamp->pixels);
    free(stamp->surfaces);
    memset(stamp, 0, sizeof *stamp);
}

void ground_paste(GroundEdit* edit, const Stamp* stamp, int cell) {
    const Map* map = edit->map;
    const POINT corner = ground_cell_corner(map, cell);
    const int left = corner.x + stamp->left, top = corner.y + stamp->top;
    remember(edit, left, top, left + stamp->width, top + stamp->height);
    for (int y = 0; y < stamp->height; y++) {
        for (int x = 0; x < stamp->width; x++) {
            const int u = left + x, v = top + y;
            const uint32_t pixel = stamp->pixels[y * stamp->width + x];
            if (!pixel || u < 0 || v < 0 || u >= GROUND_WIDTH || v >= GROUND_HEIGHT) continue;
            if (stamp_coverage(stamp, x, y) > noise(u, v)) edit->pixels[v * GROUND_WIDTH + u] = pixel;
        }
    }
    for (int row = 0; row < stamp->rows; row++) {
        for (int column = 0; column < stamp->columns; column++) {
            const int u = cell % map->columns + column, v = cell / map->columns + row;
            if (u < map->columns && v < map->rows)
                edit->surfaces[v * map->columns + u] = stamp->surfaces[row * stamp->columns + column];
        }
    }
}

/* ---- file ---- */

bool ground_encode(const uint32_t* pixels, Buffer* out) {
    uint8_t palette[PALETTE_COLOURS * 3];
    int16_t* indices = malloc(GROUND_WIDTH * GROUND_HEIGHT * sizeof *indices);
    if (!indices) return false;
    quantize(pixels, GROUND_WIDTH, GROUND_HEIGHT, palette, indices);
    const bool ok = tga_create_indexed(GROUND_WIDTH, GROUND_HEIGHT, palette, indices, out);
    free(indices);
    return ok;
}
