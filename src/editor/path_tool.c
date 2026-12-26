#include "path_tool.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "canvas.h"
#include "network.h"

/* How close a click has to be, in window pixels. Less than a cell when the view is small. */
static double node_radius(const Canvas* canvas) { return max(3.0, min(9.0, canvas->zoom * 15)); }
static double link_radius(const Canvas* canvas) { return max(2.0, min(6.0, canvas->zoom * 10)); }

static int kind_of(const Canvas* canvas) { return canvas->tool == TOOL_LANES ? CAR_LANES : FOOTPATHS; }
static Map* map_of(const Canvas* canvas) { return &canvas->document->map; }
static Network* network_of(const Canvas* canvas) { return &map_of(canvas)->networks[kind_of(canvas)]; }

/* ---- selection ---- */

static void clear_selection(Canvas* canvas) {
    PathTool* tool = &canvas->path;
    if (tool->selected) memset(tool->selected, 0, (size_t)network_of(canvas)->count * sizeof *tool->selected);
    tool->selected_count = 0;
    tool->link_from = tool->link_to = -1;
}

static void select_node(Canvas* canvas, int node, bool selected) {
    PathTool* tool = &canvas->path;
    if (tool->selected[node] == selected) return;
    tool->selected[node] = selected;
    tool->selected_count += selected ? 1 : -1;
}

void path_reset(Canvas* canvas) {
    PathTool* tool = &canvas->path;
    free(tool->selected);
    memset(tool, 0, sizeof *tool);
    tool->link_from = tool->link_to = tool->chain_cell = tool->grabbed = -1;
    if (canvas->document && canvas_edits_paths(canvas))
        tool->selected = calloc((size_t)network_of(canvas)->count + 1, sizeof *tool->selected);
}

void path_select_cell(Canvas* canvas, int cell) {
    const int node = network_node_at(network_of(canvas), cell);
    canvas->path.chain_cell = -1;
    clear_selection(canvas);
    if (node >= 0) select_node(canvas, node, true);
    canvas_refresh(canvas);
}

/* Hands the changed network over as one step. */
static void apply(Canvas* canvas, Network network) {
    document_apply_network(canvas->document, kind_of(canvas), network);
    path_reset(canvas);
    canvas_changed(canvas);
}

/* ---- what is under the mouse ---- */

static POINT node_position(const Canvas* canvas, const Node* node) {
    return canvas_to_window(canvas, node->x - map_of(canvas)->ground_x, node->y - map_of(canvas)->ground_y);
}

static POINT cell_position(const Canvas* canvas, int cell) {
    Node node;
    Network network = {&node, 1};
    network_move(map_of(canvas), &network, 0, cell);
    return node_position(canvas, &node);
}

static int node_under_mouse(const Canvas* canvas) {
    const Network* network = network_of(canvas);
    int best = -1;
    double best_distance = node_radius(canvas);
    for (int i = 0; i < network->count; i++) {
        const POINT at = node_position(canvas, &network->nodes[i]);
        const double distance = hypot(at.x - canvas->mouse.x, at.y - canvas->mouse.y);
        if (distance <= best_distance) best = i, best_distance = distance;
    }
    return best;
}

static double distance_to_line(POINT p, POINT a, POINT b) {
    const double width = b.x - a.x, height = b.y - a.y, square = width * width + height * height;
    double along = square > 0 ? ((p.x - a.x) * width + (p.y - a.y) * height) / square : 0;
    along = along < 0 ? 0 : along > 1 ? 1 : along;
    return hypot(a.x + along * width - p.x, a.y + along * height - p.y);
}

static bool link_under_mouse(const Canvas* canvas, int* from, int* to) {
    const Network* network = network_of(canvas);
    double best = link_radius(canvas);
    *from = *to = -1;
    for (int i = 0; i < network->count; i++) {
        for (int k = 0; k < MAX_LINKS; k++) {
            const int next = network->nodes[i].links[k];
            if (next < 0) continue;
            const double distance = distance_to_line(canvas->mouse, node_position(canvas, &network->nodes[i]),
                                                     node_position(canvas, &network->nodes[next]));
            if (distance < best) best = distance, *from = i, *to = next;
        }
    }
    return *from >= 0;
}

static bool is_selected_link(const Canvas* canvas, int from, int to) {
    const PathTool* tool = &canvas->path;
    return (from == tool->link_from && to == tool->link_to) ||
           (kind_of(canvas) == FOOTPATHS && from == tool->link_to && to == tool->link_from);
}

/* ---- drawing links one after the other ---- */

/* Cell where the next link would end: the node under the mouse, or the closest cell in an allowed direction. */
static int chain_target(const Canvas* canvas) {
    const int node = node_under_mouse(canvas), start = canvas->path.chain_cell;
    if (node >= 0) return network_of(canvas)->nodes[node].cell;
    const int cell = canvas_cell_under_mouse(canvas);
    return cell < 0 ? -1 : network_snap(map_of(canvas), kind_of(canvas), start, cell);
}

static bool can_chain(const Canvas* canvas, int target) {
    const Map* map = map_of(canvas);
    return network_cell_allowed(map, target) && network_aligned(map, kind_of(canvas), canvas->path.chain_cell, target);
}

static void extend_chain(Canvas* canvas) {
    const Map* map = map_of(canvas);
    const int kind = kind_of(canvas), target = chain_target(canvas), start = canvas->path.chain_cell;
    if (target == start) return;
    if (!can_chain(canvas, target)) {
        MessageBeep(MB_OK);
        return;
    }
    Network network = network_copy(network_of(canvas));
    const int from = network_add(map, &network, kind, start);
    const int to = from < 0 ? -1 : network_add(map, &network, kind, target);
    if (to < 0 || !network_link(&network, kind, from, to)) {
        free(network.nodes);
        MessageBeep(MB_OK);
        return;
    }
    apply(canvas, network);
    canvas->path.chain_cell = target;
}

/* ---- moving nodes ---- */

static int moved_cell(const Canvas* canvas, int cell) {
    const Map* map = map_of(canvas);
    const int from = network_of(canvas)->nodes[canvas->path.grabbed].cell, to = canvas_cell_under_mouse(canvas);
    if (to < 0) return -1;
    const int column = cell % map->columns + to % map->columns - from % map->columns;
    const int row = cell / map->columns + to / map->columns - from / map->columns;
    if (column < 0 || row < 0 || column >= map->columns || row >= map->rows) return -1;
    return row * map->columns + column;
}

/* All links have to stay straight, and no other node may be in the way. */
static bool can_move(const Canvas* canvas) {
    const Map* map = map_of(canvas);
    const Network* network = network_of(canvas);
    const bool* selected = canvas->path.selected;
    for (int i = 0; i < network->count; i++) {
        const Node* node = &network->nodes[i];
        const int cell = selected[i] ? moved_cell(canvas, node->cell) : node->cell;
        if (selected[i]) {
            const int other = cell < 0 ? -1 : network_node_at(network, cell);
            if (!network_cell_allowed(map, cell) || (other >= 0 && !selected[other])) return false;
        }
        for (int k = 0; k < MAX_LINKS; k++) {
            const int next = node->links[k];
            if (next < 0 || selected[i] == selected[next]) continue;
            const int end = network->nodes[next].cell;
            if (!network_aligned(map, kind_of(canvas), cell, selected[next] ? moved_cell(canvas, end) : end)) return false;
        }
    }
    return true;
}

static void drop_nodes(Canvas* canvas) {
    const Map* map = map_of(canvas);
    if (canvas_cell_under_mouse(canvas) == network_of(canvas)->nodes[canvas->path.grabbed].cell) return;
    if (!can_move(canvas)) {
        MessageBeep(MB_OK);
        return;
    }
    Network network = network_copy(network_of(canvas));
    bool* selected = malloc((size_t)network.count * sizeof *selected);
    memcpy(selected, canvas->path.selected, (size_t)network.count * sizeof *selected);
    for (int i = 0; i < network.count; i++)
        if (selected[i]) network_move(map, &network, i, moved_cell(canvas, network.nodes[i].cell));
    const int count = network.count;
    apply(canvas, network);
    for (int i = 0; i < count; i++) select_node(canvas, i, selected[i]);
    free(selected);
}

/* ---- mouse ---- */

void path_button_down(Canvas* canvas, bool add) {
    PathTool* tool = &canvas->path;
    if (tool->chain_cell >= 0) {
        extend_chain(canvas);
        canvas_refresh(canvas);
        return;
    }
    const int node = node_under_mouse(canvas);
    int from, to;
    if (node >= 0) {
        if (!add && !tool->selected[node]) clear_selection(canvas);
        tool->link_from = tool->link_to = -1;
        select_node(canvas, node, add ? !tool->selected[node] : true);
        tool->grabbed = node;
        if (!add) canvas_begin_drag(canvas, DRAG_NODES);
    } else if (link_under_mouse(canvas, &from, &to)) {
        /* the second click on a link starts a branch */
        const int cell = canvas_cell_under_mouse(canvas);
        if (is_selected_link(canvas, from, to) && network_cell_allowed(map_of(canvas), cell)) {
            tool->chain_cell = cell;
        } else {
            clear_selection(canvas);
            tool->link_from = from;
            tool->link_to = to;
        }
    } else {
        if (!add) clear_selection(canvas);
        canvas_begin_drag(canvas, DRAG_FRAME);
    }
    canvas_refresh(canvas);
}

static void select_frame(Canvas* canvas) {
    const Network* network = network_of(canvas);
    const RECT frame = canvas_drag_frame(canvas);
    canvas->path.link_from = canvas->path.link_to = -1;
    for (int i = 0; i < network->count; i++)
        if (PtInRect(&frame, node_position(canvas, &network->nodes[i]))) select_node(canvas, i, true);
}

void path_button_up(Canvas* canvas) {
    PathTool* tool = &canvas->path;
    if (canvas->drag == DRAG_NODES) {
        if (canvas->dragged) {
            drop_nodes(canvas);
        } else {
            const int node = tool->grabbed;
            clear_selection(canvas);
            select_node(canvas, node, true);
            tool->chain_cell = network_of(canvas)->nodes[node].cell;
        }
    } else if (canvas->dragged) {
        select_frame(canvas);
    } else if (tool->selected_count == 0) {
        const int cell = canvas_cell_under_mouse(canvas);
        if (network_cell_allowed(map_of(canvas), cell)) tool->chain_cell = cell;
    }
}

void path_cancel(Canvas* canvas) {
    if (canvas->path.chain_cell < 0) clear_selection(canvas);
    canvas->path.chain_cell = -1;
    canvas_refresh(canvas);
}

/* ---- commands ---- */

void path_delete(Canvas* canvas) {
    const PathTool* tool = &canvas->path;
    const int kind = kind_of(canvas);
    if (tool->selected_count == 0 && tool->link_from < 0) return;
    Network network = network_copy(network_of(canvas));
    if (tool->selected_count == 1) {
        int node = 0;
        while (!tool->selected[node]) node++;
        network_dissolve(map_of(canvas), &network, kind, node);
    } else if (tool->selected_count > 1) {
        network_remove(&network, tool->selected);
    } else {
        network_unlink(&network, kind, tool->link_from, tool->link_to);
        /* points that are left over without any link are of no use */
        bool* lonely = calloc((size_t)network.count + 1, sizeof *lonely);
        lonely[tool->link_from] = lonely[tool->link_to] = true;
        for (int i = 0; i < network.count; i++)
            for (int k = 0; k < MAX_LINKS; k++)
                if (network.nodes[i].links[k] >= 0) lonely[i] = lonely[network.nodes[i].links[k]] = false;
        network_remove(&network, lonely);
        free(lonely);
    }
    apply(canvas, network);
}

void path_reverse(Canvas* canvas) {
    const PathTool* tool = &canvas->path;
    if (kind_of(canvas) != CAR_LANES || (tool->selected_count < 2 && tool->link_from < 0)) return;
    const Network* before = network_of(canvas);
    Network network = network_copy(before);
    const int from = tool->link_from, to = tool->link_to;
    bool* selected = malloc((size_t)network.count * sizeof *selected);
    memcpy(selected, tool->selected, (size_t)network.count * sizeof *selected);
    bool ok = true;
    for (int pass = 0; pass < 2; pass++) { /* remove all first, so that there is room */
        for (int i = 0; i < before->count; i++) {
            for (int k = 0; k < MAX_LINKS; k++) {
                const int next = before->nodes[i].links[k];
                if (next < 0 || !(from >= 0 ? i == from && next == to : selected[i] && selected[next])) continue;
                if (pass == 0)
                    network_unlink(&network, CAR_LANES, i, next);
                else
                    ok &= network_link(&network, CAR_LANES, next, i);
            }
        }
    }
    if (ok) {
        const int count = network.count;
        apply(canvas, network);
        for (int i = 0; i < count; i++) select_node(canvas, i, selected[i]);
        if (from >= 0) canvas->path.link_from = to, canvas->path.link_to = from;
    } else {
        free(network.nodes);
        MessageBeep(MB_OK);
    }
    free(selected);
}

/* ---- drawing ---- */

static void draw_line(HDC dc, POINT from, POINT to, bool arrow) {
    MoveToEx(dc, from.x, from.y, NULL);
    LineTo(dc, to.x, to.y);
    if (arrow) canvas_draw_arrow(dc, from, to);
}

static void draw_point(HDC dc, POINT at) { Ellipse(dc, at.x - 6, at.y - 6, at.x + 7, at.y + 7); }

void path_draw(const Canvas* canvas, HDC dc) {
    const PathTool* tool = &canvas->path;
    const Network* network = network_of(canvas);
    const bool lanes = kind_of(canvas) == CAR_LANES, moving = canvas->drag == DRAG_NODES && canvas->dragged;
    const int target = tool->chain_cell >= 0 ? chain_target(canvas) : -1;
    const bool valid = moving ? can_move(canvas) : target < 0 || target == tool->chain_cell || can_chain(canvas, target);
    const COLORREF colour = valid ? SELECTION_COLOUR : INVALID_COLOUR;
    HPEN pen = CreatePen(PS_SOLID, 3, colour);
    HBRUSH brush = CreateSolidBrush(colour);
    HGDIOBJ old_pen = SelectObject(dc, pen), old_brush = SelectObject(dc, brush);
    if (tool->link_from >= 0)
        draw_line(dc, node_position(canvas, &network->nodes[tool->link_from]),
                  node_position(canvas, &network->nodes[tool->link_to]), lanes);
    for (int i = 0; tool->selected_count > 0 && i < network->count; i++) {
        const int cell = !tool->selected[i] ? -1
                         : moving           ? moved_cell(canvas, network->nodes[i].cell)
                                            : network->nodes[i].cell;
        if (cell >= 0) draw_point(dc, cell_position(canvas, cell));
        for (int k = 0; moving && k < MAX_LINKS; k++) {
            const int next = network->nodes[i].links[k];
            if (next < 0 || (!tool->selected[i] && !tool->selected[next])) continue;
            const int from = tool->selected[i] ? cell : network->nodes[i].cell;
            const int to = tool->selected[next] ? moved_cell(canvas, network->nodes[next].cell) : network->nodes[next].cell;
            if (from >= 0 && to >= 0) draw_line(dc, cell_position(canvas, from), cell_position(canvas, to), lanes);
        }
    }
    if (tool->chain_cell >= 0) {
        const POINT start = cell_position(canvas, tool->chain_cell);
        draw_point(dc, start);
        if (target >= 0 && target != tool->chain_cell) {
            draw_line(dc, start, cell_position(canvas, target), lanes);
            draw_point(dc, cell_position(canvas, target));
        }
    }
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(pen);
    DeleteObject(brush);
}
