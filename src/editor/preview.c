#include "preview.h"

#include <stdlib.h>
#include <string.h>

#include "quantize.h"

/* The whole ground picture squeezed into a square. The sprite holds plain palette indices without run-length encoding. */
enum {
    SIDE = PREVIEW_SIDE,
    HEADER_SIZE = 33,
    PALETTE_SIZE = PALETTE_COLOURS * 3,
    FILE_SIZE = HEADER_SIZE + SIDE * SIDE + PALETTE_SIZE
};
enum { STEP_X = GROUND_WIDTH / SIDE, STEP_Y = GROUND_HEIGHT / SIDE };
#define BRIGHTNESS 0.9 /* of the original previews, compared to the map */

static void write_header(uint8_t* header) {
    memset(header, 0, HEADER_SIZE);
    write_u32(header, SIDE * SIDE);
    header[4] = header[6] = 8;                              /* bits */
    header[7] = header[9] = header[19] = header[21] = SIDE; /* width and height, of the picture and its canvas */
    write_u32(header + 25, SIDE * SIDE);
    header[29] = 0xff;
}

static void shrink(const uint32_t* pixels, uint32_t* out) {
    for (int y = 0; y < SIDE; y++) {
        for (int x = 0; x < SIDE; x++) {
            unsigned sum[3] = {0, 0, 0};
            for (int v = 0; v < STEP_Y; v++)
                for (int u = 0; u < STEP_X; u++) {
                    const uint32_t pixel = pixels[(y * STEP_Y + v) * GROUND_WIDTH + x * STEP_X + u];
                    for (int c = 0; c < 3; c++) sum[c] += pixel >> (c * 8) & 0xff;
                }
            uint32_t colour = 0;
            for (int c = 0; c < 3; c++) colour |= (uint32_t)(sum[c] * BRIGHTNESS / (STEP_X * STEP_Y)) << (c * 8);
            out[y * SIDE + x] = colour;
        }
    }
}

bool preview_encode(Scene* scene, const Map* map, Assets* assets, Buffer* out) {
    uint32_t small[SIDE * SIDE];
    int16_t indices[SIDE * SIDE];
    const Scene before = *scene;
    scene->show_ground = scene->show_objects = true;
    scene->flat = false;
    scene->other_ground = NULL;
    scene_draw(scene, map, assets, NULL);
    GdiFlush();
    shrink(scene->pixels, small);
    scene->show_ground = before.show_ground;
    scene->show_objects = before.show_objects;
    scene->flat = before.flat;
    scene->other_ground = before.other_ground;
    if (!before.show_ground || !before.show_objects || before.flat || before.other_ground)
        scene_draw(scene, map, assets, NULL);

    out->size = FILE_SIZE;
    out->data = malloc(FILE_SIZE);
    if (!out->data) return false;
    write_header(out->data);
    quantize(small, SIDE, SIDE, out->data + HEADER_SIZE + SIDE * SIDE, indices);
    for (int i = 0; i < SIDE * SIDE; i++) out->data[HEADER_SIZE + i] = (uint8_t)indices[i];
    return true;
}

bool preview_decode(const Buffer* file, uint32_t pixels[PREVIEW_SIDE * PREVIEW_SIDE]) {
    uint8_t header[HEADER_SIZE];
    write_header(header);
    if (file->size != FILE_SIZE || memcmp(file->data, header, HEADER_SIZE) != 0) return false;
    for (int i = 0; i < SIDE * SIDE; i++) {
        const uint8_t* colour = file->data + HEADER_SIZE + SIDE * SIDE + file->data[HEADER_SIZE + i] * 3;
        pixels[i] = (uint32_t)(colour[2] << 16 | colour[1] << 8 | colour[0]);
    }
    return true;
}

double preview_difference(const Buffer* a, const Buffer* b) {
    if (a->size != FILE_SIZE || b->size != FILE_SIZE || memcmp(a->data, b->data, HEADER_SIZE) != 0) return -1;
    double sum = 0;
    for (int i = 0; i < SIDE * SIDE; i++) {
        const uint8_t* x = a->data + HEADER_SIZE + SIDE * SIDE + a->data[HEADER_SIZE + i] * 3;
        const uint8_t* y = b->data + HEADER_SIZE + SIDE * SIDE + b->data[HEADER_SIZE + i] * 3;
        sum += abs(x[0] + x[1] + x[2] - y[0] - y[1] - y[2]) / 3.0;
    }
    return sum / (SIDE * SIDE);
}
