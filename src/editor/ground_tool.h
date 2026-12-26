/* Painting the ground with the mouse, and copying pieces of it from this or an original city. */
#ifndef GROUND_TOOL_H
#define GROUND_TOOL_H

#include "document.h"

typedef struct {
    GroundSource source; /* the level's base city, loaded when it is needed */
    GroundSource other;  /* city to copy from, or empty for the level itself */
    Surface surface;
    bool copying;   /* instead of painting */
    int start, end; /* cells at the corners of the area being drawn, or -1 */
    Stamp stamp;
    HBITMAP stamp_bitmap; /* NULL = no stamp yet */
} GroundTool;

struct Canvas;

/* Loads what painting needs. Returns false if that fails. */
bool ground_prepare(struct Canvas* canvas);
void ground_close(struct Canvas* canvas); /* the level is closed */

bool ground_has_surface(const struct Canvas* canvas, Surface surface);
void ground_use_surface(struct Canvas* canvas, Surface surface);
/* Copies from an original city, or from the level itself if `id` is NULL. */
bool ground_use_copying(struct Canvas* canvas, const char* id);
void ground_leave(struct Canvas* canvas); /* another tool is used */

/* Map of the ground on display: the level's, or that of the city to copy from. */
const Map* ground_shown_map(const struct Canvas* canvas);

void ground_button_down(struct Canvas* canvas);
void ground_mouse_moved(struct Canvas* canvas);
void ground_button_up(struct Canvas* canvas);
void ground_cancel(struct Canvas* canvas);
void ground_draw(const struct Canvas* canvas, HDC dc);
bool ground_area_size(const struct Canvas* canvas, int* columns, int* rows); /* false if no area is being drawn */

void ground_fill(struct Canvas* canvas, Surface surface);
void ground_paint_lanes(struct Canvas* canvas); /* roads under all car lanes */

/* Sets or removes zebra crossings in the marked cells. The picture changes where there is road. */
void ground_paint_crossings(struct Canvas* canvas, const bool* marked, bool crossing);

#endif
