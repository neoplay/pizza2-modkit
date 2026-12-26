#include "network.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    int columns, rows;
} Offset;

static Offset offset_between(const Map* map, int from, int to) {
    return (Offset){to % map->columns - from % map->columns, to / map->columns - from / map->columns};
}

static int sign(int value) { return (value > 0) - (value < 0); }

Network network_copy(const Network* network) {
    Network copy = {malloc(((size_t)network->count + 1) * sizeof(Node)), network->count};
    memcpy(copy.nodes, network->nodes, (size_t)network->count * sizeof(Node));
    return copy;
}

int network_node_at(const Network* network, int cell) {
    for (int i = 0; i < network->count; i++)
        if (network->nodes[i].cell == cell) return i;
    return -1;
}

bool network_cell_allowed(const Map* map, int cell) {
    if (cell < 0) return false;
    const int column = cell % map->columns, row = cell / map->columns;
    return column >= NETWORK_MARGIN && row >= NETWORK_MARGIN && column < map->columns - NETWORK_MARGIN &&
           row < map->rows - NETWORK_MARGIN;
}

bool network_aligned(const Map* map, int kind, int from, int to) {
    const Offset offset = offset_between(map, from, to);
    if (from == to) return false;
    return offset.columns == 0 || offset.rows == 0 || (kind == FOOTPATHS && abs(offset.columns) == abs(offset.rows));
}

int network_snap(const Map* map, int kind, int from, int to) {
    const Offset wanted = offset_between(map, from, to);
    const int column = from % map->columns, row = from / map->columns;
    int best = from, best_distance = wanted.columns * wanted.columns + wanted.rows * wanted.rows;
    for (int x = -1; x <= 1; x++) {
        for (int y = -1; y <= 1; y++) {
            const bool diagonal = x != 0 && y != 0;
            if ((x == 0 && y == 0) || (diagonal && kind != FOOTPATHS)) continue;
            /* length of the wanted way in this direction, rounded */
            const int along = wanted.columns * x + wanted.rows * y;
            const int length = diagonal ? (along + 1) / 2 : along;
            const int new_column = column + x * length, new_row = row + y * length;
            if (length <= 0 || new_column < 0 || new_row < 0 || new_column >= map->columns || new_row >= map->rows) continue;
            const int dx = wanted.columns - x * length, dy = wanted.rows - y * length;
            if (dx * dx + dy * dy >= best_distance) continue;
            best_distance = dx * dx + dy * dy;
            best = new_row * map->columns + new_column;
        }
    }
    return best;
}

bool network_linked(const Network* network, int from, int to) {
    for (int k = 0; k < MAX_LINKS; k++)
        if (network->nodes[from].links[k] == to) return true;
    return false;
}

static bool link_one_way(Network* network, int from, int to) {
    if (network_linked(network, from, to)) return true;
    for (int k = 0; k < MAX_LINKS; k++) {
        if (network->nodes[from].links[k] >= 0) continue;
        network->nodes[from].links[k] = (int16_t)to;
        return true;
    }
    return false;
}

static void unlink_one_way(Network* network, int from, int to) {
    for (int k = 0; k < MAX_LINKS; k++)
        if (network->nodes[from].links[k] == to) network->nodes[from].links[k] = -1;
}

bool network_link(Network* network, int kind, int from, int to) {
    if (from == to || !link_one_way(network, from, to)) return false;
    if (kind != FOOTPATHS || link_one_way(network, to, from)) return true;
    unlink_one_way(network, from, to);
    return false;
}

void network_unlink(Network* network, int kind, int from, int to) {
    unlink_one_way(network, from, to);
    if (kind == FOOTPATHS) unlink_one_way(network, to, from);
}

static bool lies_between(const Map* map, int cell, int from, int to) {
    const Offset whole = offset_between(map, from, to), part = offset_between(map, from, cell);
    const int length = max(abs(whole.columns), abs(whole.rows)), at = max(abs(part.columns), abs(part.rows));
    if (whole.columns != 0 && whole.rows != 0 && abs(whole.columns) != abs(whole.rows)) return false;
    return at > 0 && at < length && part.columns == sign(whole.columns) * at && part.rows == sign(whole.rows) * at;
}

static int16_t free_number(const Map* map, const Network* network) {
    int highest = 0;
    for (int i = 0; i < NETWORK_COUNT; i++)
        for (int k = 0; k < map->networks[i].count; k++) highest = max(highest, map->networks[i].nodes[k].number);
    for (int k = 0; k < network->count; k++) highest = max(highest, network->nodes[k].number);
    return (int16_t)(highest + 1);
}

void network_move(const Map* map, Network* network, int node, int cell) {
    const POINT corner = map_cell_position(map, cell);
    network->nodes[node].cell = cell;
    network->nodes[node].x = corner.x + map->cell_width / 2;
    network->nodes[node].y = corner.y + map->cell_height * 3 / 2;
}

int network_add(const Map* map, Network* network, int kind, int cell) {
    const int existing = network_node_at(network, cell);
    if (existing >= 0) return existing;
    if (network->count >= MAX_NODES) return -1;
    const int added = network->count++;
    network->nodes = realloc(network->nodes, ((size_t)network->count + 1) * sizeof(Node));
    Node* node = &network->nodes[added];
    memset(node, 0, sizeof *node);
    for (int k = 0; k < MAX_LINKS; k++) node->links[k] = -1;
    network->count--; /* the new node has no number yet */
    node->number = free_number(map, network);
    network->count++;
    network_move(map, network, added, cell);
    for (int from = 0; from < added; from++) {
        for (int k = 0; k < MAX_LINKS; k++) {
            const int to = network->nodes[from].links[k];
            if (to < 0 || to == added || !lies_between(map, cell, network->nodes[from].cell, network->nodes[to].cell))
                continue;
            network_unlink(network, kind, from, to);
            network_link(network, kind, from, added);
            network_link(network, kind, added, to);
        }
    }
    return added;
}

void network_remove(Network* network, const bool* marked) {
    int16_t* new_index = malloc(((size_t)network->count + 1) * sizeof *new_index);
    int kept = 0;
    for (int i = 0; i < network->count; i++) new_index[i] = (int16_t)(marked[i] ? -1 : kept++);
    for (int i = 0; i < network->count; i++) {
        Node* node = &network->nodes[i];
        for (int k = 0; k < MAX_LINKS; k++)
            if (node->links[k] >= 0) node->links[k] = new_index[node->links[k]];
        if (!marked[i]) network->nodes[new_index[i]] = *node;
    }
    network->count = kept;
    free(new_index);
}

void network_dissolve(const Map* map, Network* network, int kind, int node) {
    int before = -1, after = -1, incoming = 0, outgoing = 0;
    for (int i = 0; i < network->count; i++) {
        const bool leads_to = network_linked(network, node, i), comes_from = network_linked(network, i, node);
        if (kind == FOOTPATHS && leads_to && before < 0) {
            before = i, incoming++; /* the first of two neighbours */
            continue;
        }
        if (leads_to) after = i, outgoing++;
        if (kind == CAR_LANES && comes_from) before = i, incoming++;
    }
    if (incoming == 1 && outgoing == 1 && before != after &&
        lies_between(map, network->nodes[node].cell, network->nodes[before].cell, network->nodes[after].cell)) {
        network_unlink(network, kind, before, node);
        network_unlink(network, kind, node, after);
        network_link(network, kind, before, after);
    }
    bool* marked = calloc((size_t)network->count + 1, sizeof *marked);
    marked[node] = true;
    network_remove(network, marked);
    free(marked);
}

Network network_with_all_nodes(const Map* map, const Network* lanes) {
    Network result = network_copy(lanes);
    const size_t cells = (size_t)map->columns * map->rows;
    uint8_t* uses = calloc(cells, 1); /* links that pass through a cell or end there, up to 2 */
    int16_t number = free_number(map, lanes);
    for (int pass = 0; pass < 2; pass++) { /* count first, then divide links where no other lane is */
        for (int from = 0; from < lanes->count; from++) {
            const int start = lanes->nodes[from].cell;
            uses[start] = 2;
            for (int k = 0; k < MAX_LINKS; k++) {
                const int to = lanes->nodes[from].links[k];
                if (to < 0) continue;
                const Offset offset = offset_between(map, start, lanes->nodes[to].cell);
                const int length = max(abs(offset.columns), abs(offset.rows));
                const int step = sign(offset.columns) + sign(offset.rows) * map->columns;
                int last = from, slot = k;
                for (int i = 1; i < length; i++) {
                    const int cell = start + i * step;
                    if (pass == 0) uses[cell] = (uint8_t)min(2, uses[cell] + 1);
                    if (pass == 0 || uses[cell] != 1 || result.count >= MAX_NODES) continue;
                    result.nodes = realloc(result.nodes, ((size_t)result.count + 2) * sizeof(Node));
                    Node* node = &result.nodes[result.count];
                    memset(node, 0, sizeof *node);
                    for (int n = 0; n < MAX_LINKS; n++) node->links[n] = -1;
                    node->number = number++;
                    network_move(map, &result, result.count, cell);
                    node->links[0] = (int16_t)to;
                    result.nodes[last].links[slot] = (int16_t)result.count;
                    last = result.count++;
                    slot = 0;
                }
            }
        }
    }
    free(uses);
    return result;
}
