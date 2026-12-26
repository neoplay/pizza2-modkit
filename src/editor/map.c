#include "map.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { HIGHEST_NUMBER = 110 /* u16 in the header */ };
enum { VERSION = 16, EMPTY_RUN = 1, NODE_SIZE = 34, FILL = 0xcd /* the original files have rubbish behind names */ };
/* Fields of a cell between its index and its objects. They are the same in all city maps, except for the crossing. */
enum { CROSSING_OFFSET = 2, CELL_FIELDS = 26 };
static const uint8_t PLAIN_FIELDS[CELL_FIELDS] = {0xff, 0xff,                                     /* i16 */
                                                  0xff, 0xff, 0xff, 0xff,                         /* 0 = crossing */
                                                  0,    0,    0,    0,    0, 0, 0, 0, 0, 0, 0, 0, /* three numbers */
                                                  0xff, 0xff, 0xff, 0xff,                         /* number */
                                                  0,    0,    0,    0};

/* ---- reading ---- */

typedef struct {
    const uint8_t* data;
    uint32_t size, position;
    bool failed;
} Reader;

static const uint8_t* take(Reader* reader, uint32_t size) {
    static const uint8_t nothing[256];
    if (reader->failed || size > reader->size - reader->position) {
        reader->failed = true;
        return nothing;
    }
    reader->position += size;
    return reader->data + reader->position - size;
}

static int32_t take_i32(Reader* reader) { return (int32_t)read_u32(take(reader, 4)); }
static int16_t read_i16(const uint8_t* p) { return (int16_t)(p[0] | p[1] << 8); }

static void load_network(Reader* reader, Network* network, int count) {
    if (reader->failed || count < 0 || (uint32_t)count > reader->size / NODE_SIZE) {
        reader->failed = true;
        return;
    }
    network->nodes = calloc((size_t)count + 1, sizeof *network->nodes);
    network->count = count;
    for (int i = 0; i < count; i++) {
        const uint8_t* data = take(reader, NODE_SIZE);
        Node* node = &network->nodes[i];
        node->unknown[0] = data[0];
        node->number = read_i16(data + 1);
        node->unknown[1] = data[3];
        node->unknown[2] = data[4];
        node->cell = (int32_t)read_u32(data + 5);
        node->x = (int32_t)read_u32(data + 9);
        node->y = (int32_t)read_u32(data + 13);
        for (int k = 0; k < MAX_LINKS; k++) {
            node->links[k] = read_i16(data + 17 + k * 2);
            if (node->links[k] >= count) reader->failed = true;
        }
        node->unknown[3] = data[33];
    }
}

static void load_tile(Reader* reader, Tile* tile, int cell, const ObjectNames* names) {
    if (take_i32(reader) != cell) reader->failed = true;
    uint8_t fields[CELL_FIELDS];
    memcpy(fields, take(reader, CELL_FIELDS), CELL_FIELDS);
    tile->crossing = read_u32(fields + CROSSING_OFFSET) == 0;
    if (tile->crossing) memset(fields + CROSSING_OFFSET, 0xff, 4);
    if (memcmp(fields, PLAIN_FIELDS, CELL_FIELDS) != 0) reader->failed = true;
    if (take_i32(reader) != NO_OBJECT) reader->failed = true; /* ground layer of restaurants */
    const int32_t object = take_i32(reader);
    if (object == NO_OBJECT) return;
    const char* name = (const char*)take(reader, NAME_SIZE);
    if (object < 0 || object >= names->count || strncmp(names->names[object], name, NAME_SIZE) != 0)
        reader->failed = true;
    else
        tile->object = (int16_t)object;
}

bool map_load(Map* map, const Buffer* file, const ObjectNames* names) {
    Reader reader = {file->data, file->size, 0, false};
    memset(map, 0, sizeof *map);
    memcpy(map->header, take(&reader, sizeof map->header), sizeof map->header);
    const uint8_t* header = map->header;
    map->cell_width = (int)read_u32(header + 8);
    map->cell_height = (int)read_u32(header + 12);
    map->columns = (int)read_u32(header + 24);
    map->rows = (int)read_u32(header + 28);
    map->ground_x = (int)read_u32(header + 40) + 256;
    map->ground_y = (int)read_u32(header + 44) + 128;
    if (read_u32(header) != VERSION || read_u32(header + 4) != 0 || map->cell_width != 64 || map->cell_height != 32 ||
        map->columns < 1 || map->rows < 1 || map->columns > 1024 || map->rows > 1024)
        return false;

    const int footpaths = take_i32(&reader), lanes = take_i32(&reader);
    load_network(&reader, &map->networks[FOOTPATHS], footpaths);
    load_network(&reader, &map->networks[CAR_LANES], lanes);
    const int cells = map->columns * map->rows;
    map->tiles = malloc((size_t)cells * sizeof *map->tiles);
    for (int i = 0; i < cells; i++) map->tiles[i] = (Tile){NO_OBJECT, false};
    for (int cell = 0; !reader.failed && cell < cells;) {
        const int32_t kind = take_i32(&reader);
        if (kind == EMPTY_RUN) {
            const int32_t length = take_i32(&reader);
            if (length < 1 || length > cells - cell) reader.failed = true;
            cell += length;
        } else if (kind == 0) {
            load_tile(&reader, &map->tiles[cell], cell, names);
            cell++;
        } else {
            reader.failed = true;
        }
    }
    if (take_i32(&reader) != 0 || reader.position != reader.size) reader.failed = true;
    if (reader.failed) map_free(map);
    return !reader.failed;
}

void map_free(Map* map) {
    for (int i = 0; i < NETWORK_COUNT; i++) free(map->networks[i].nodes);
    free(map->tiles);
    memset(map, 0, sizeof *map);
}

/* ---- writing ---- */

static uint8_t* put_u32(uint8_t* p, uint32_t value) {
    write_u32(p, value);
    return p + 4;
}

static uint8_t* put_i16(uint8_t* p, int16_t value) {
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)((uint16_t)value >> 8);
    return p + 2;
}

static uint8_t* save_network(uint8_t* p, const Network* network) {
    for (int i = 0; i < network->count; i++) {
        const Node* node = &network->nodes[i];
        *p++ = node->unknown[0];
        p = put_i16(p, node->number);
        *p++ = node->unknown[1];
        *p++ = node->unknown[2];
        p = put_u32(p, (uint32_t)node->cell);
        p = put_u32(p, (uint32_t)node->x);
        p = put_u32(p, (uint32_t)node->y);
        for (int k = 0; k < MAX_LINKS; k++) p = put_i16(p, node->links[k]);
        *p++ = node->unknown[3];
    }
    return p;
}

static uint8_t* save_tile(uint8_t* p, const Tile* tile, int cell, const ObjectNames* names) {
    p = put_u32(p, 0);
    p = put_u32(p, (uint32_t)cell);
    memcpy(p, PLAIN_FIELDS, CELL_FIELDS);
    if (tile->crossing) memset(p + CROSSING_OFFSET, 0, 4);
    p = put_u32(p + CELL_FIELDS, (uint32_t)NO_OBJECT);
    p = put_u32(p, (uint32_t)(int32_t)tile->object);
    if (tile->object == NO_OBJECT) return p;
    memset(p, FILL, NAME_SIZE);
    strcpy((char*)p, names->names[tile->object]);
    return p + NAME_SIZE;
}

bool map_save(const Map* map, const ObjectNames* names, Buffer* out) {
    const int cells = map->columns * map->rows;
    const int nodes = map->networks[FOOTPATHS].count + map->networks[CAR_LANES].count;
    out->size = 0;
    out->data = malloc(sizeof map->header + 12 + (size_t)nodes * NODE_SIZE + (size_t)cells * (CELL_FIELDS + NAME_SIZE + 24));
    if (!out->data) return false;
    uint8_t* p = out->data;
    memcpy(p, map->header, sizeof map->header);
    int highest = 0; /* the game continues counting from here */
    for (int i = 0; i < NETWORK_COUNT; i++)
        for (int k = 0; k < map->networks[i].count; k++) highest = max(highest, map->networks[i].nodes[k].number);
    put_i16(p + HIGHEST_NUMBER, (int16_t)highest);
    p += sizeof map->header;
    p = put_u32(p, (uint32_t)map->networks[FOOTPATHS].count);
    p = put_u32(p, (uint32_t)map->networks[CAR_LANES].count);
    p = save_network(p, &map->networks[FOOTPATHS]);
    p = save_network(p, &map->networks[CAR_LANES]);
    for (int cell = 0, empty = 0; cell <= cells; cell++) {
        const Tile* tile = &map->tiles[cell];
        if (cell < cells && tile->object == NO_OBJECT && !tile->crossing) {
            empty++;
            continue;
        }
        if (empty > 0) p = put_u32(put_u32(p, EMPTY_RUN), (uint32_t)empty);
        empty = 0;
        if (cell < cells) p = save_tile(p, tile, cell, names);
    }
    p = put_u32(p, 0);
    out->size = (uint32_t)(p - out->data);
    return true;
}

/* ---- geometry ---- */

POINT map_cell_position(const Map* map, int cell) {
    const int column = cell % map->columns, row = cell / map->columns;
    return (POINT){(map->rows - row + column) * map->cell_width / 2, (row + column) * map->cell_height / 2};
}

int map_cell_at(const Map* map, int x, int y) {
    const double across = (double)(x - map->cell_width / 2) / (map->cell_width / 2) - map->rows; /* column - row */
    const double down = (double)(y - map->cell_height) / (map->cell_height / 2);                 /* column + row */
    const int column = (int)floor((down + across) / 2), row = (int)floor((down - across) / 2);
    if (column < 0 || row < 0 || column >= map->columns || row >= map->rows) return -1;
    return row * map->columns + column;
}
