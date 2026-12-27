/* The map view: shows the scene with overlays, and handles selecting, moving and placing objects and zebra crossings.
   Footpaths and car lanes are edited in path_tool.c. */
#ifndef CANVAS_H
#define CANVAS_H

#include "document.h"
#include "ground_tool.h"
#include "path_tool.h"
#include "scaled.h"
#include "scene.h"

#define SELECTION_COLOUR RGB(0, 200, 255)
#define INVALID_COLOUR RGB(255, 0, 200)

typedef enum { TOOL_OBJECTS, TOOL_FOOTPATHS, TOOL_LANES, TOOL_CROSSINGS, TOOL_GROUND, TOOL_COUNT } Tool;

enum { LAYER_FOOTPATHS, LAYER_LANES, LAYER_CROSSINGS, LAYER_GRID, LAYER_COUNT };

typedef struct Canvas {
    HWND window;
    Document* document; /* NULL while no level is open */
    Assets* assets;
    Scene* scene;
    Scaled scaled; /* the scene in the size of the view, if that is smaller */
    HDC buffer;    /* the window is painted here first */
    SIZE buffer_size;
    bool layers[LAYER_COUNT];
    bool flat_objects, flat_paths; /* show footprints only: with the tool for objects, and with the others */
    Tool tool;
    PathTool path;
    GroundTool ground;
    const wchar_t* game_dir;
    int brush;         /* object being placed, or NO_OBJECT to select */
    double x, y, zoom; /* top left corner of the view in the ground picture, and scale */

    bool* selected; /* one per cell */
    int selected_count;

    enum { DRAG_NONE, DRAG_VIEW, DRAG_OBJECTS, DRAG_NODES, DRAG_CROSSINGS, DRAG_GROUND, DRAG_FRAME } drag;
    POINT drag_start, mouse; /* in the window */
    int drag_cell;           /* where the grabbed object stands */
    bool dragged;            /* moved far enough to be more than a click */
    bool mouse_inside;
    bool* stroke;         /* cells painted while dragging, or NULL */
    bool stroke_crossing; /* paint or erase crossings */
} Canvas;

/* Notifications to the parent window, sent as WM_COMMAND with the canvas as sender. */
typedef enum { TINT_NONE, TINT_OVERLAP, TINT_BLOCKED } Tint;

enum { CANVAS_CHANGED = 1, CANVAS_POINTED, CANVAS_VIEW_MOVED, CANVAS_BRUSH_CHANGED };

bool canvas_register(HINSTANCE instance);
HWND canvas_create(Canvas* canvas, HWND parent, int id);

void canvas_document_opened(Canvas* canvas); /* resets selection and view */
void canvas_toggle_flat(Canvas* canvas);     /* for the current tool */
void canvas_set_tool(Canvas* canvas, Tool tool);
void canvas_set_brush(Canvas* canvas, int object);
/* Takes the building under the mouse, or else the selected one, to place more of it. Works with every tool. False if there
   is none. */
bool canvas_pick(Canvas* canvas);
void canvas_center(Canvas* canvas, double x, double y);
void canvas_zoom(Canvas* canvas, int steps, POINT around);
void canvas_undo(Canvas* canvas);
void canvas_redo(Canvas* canvas);
void canvas_delete_selection(Canvas* canvas);
void canvas_rotate(Canvas* canvas); /* the brush or the selected objects; reverses selected lanes */
void canvas_cancel(Canvas* canvas); /* ends placing or drawing, or drops the selection */
void canvas_show_cell(Canvas* canvas, int cell);
int canvas_cell_under_mouse(const Canvas* canvas);
RECT canvas_visible_area(const Canvas* canvas); /* in the ground picture */

/* For the tools. */
void canvas_apply_ground(Canvas* canvas, GroundChange ground, Change* changes, int count);
void canvas_redraw_scene(Canvas* canvas);
bool canvas_edits_paths(const Canvas* canvas);
void canvas_changed(Canvas* canvas);
void canvas_refresh(Canvas* canvas); /* repaints and updates the status */
void canvas_begin_drag(Canvas* canvas, int kind);
RECT canvas_drag_frame(const Canvas* canvas);
POINT canvas_to_window(const Canvas* canvas, double x, double y);
void canvas_draw_arrow(HDC dc, POINT from, POINT to); /* in the middle of a line */

/* Cell of an object that overlaps with what is being placed or moved, or -1. */
int canvas_overlapped_cell(const Canvas* canvas);

/* Picture of an object with alpha channel, for AlphaBlend. The caller deletes it. */
HBITMAP canvas_object_bitmap(const Sprite* sprite, int width, int height, Tint tint);

#endif
