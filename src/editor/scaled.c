#include "scaled.h"

#include <stdlib.h>
#include <string.h>

/* Pixel i of the copy is the average of `count` pixels from `first` on. The weights of each add up to 256. */
struct Weights {
    int* first;
    int* count;
    uint16_t* weights; /* `most` for each pixel */
    int most;
};

static void free_weights(struct Weights* w) {
    if (!w) return;
    free(w->first);
    free(w->count);
    free(w->weights);
    free(w);
}

static struct Weights* make_weights(int from, int to) {
    struct Weights* w = calloc(1, sizeof *w);
    if (!w) return NULL;
    w->most = from / to + 2;
    w->first = malloc((size_t)to * sizeof *w->first);
    w->count = malloc((size_t)to * sizeof *w->count);
    w->weights = calloc((size_t)(to * w->most), sizeof *w->weights);
    if (!w->first || !w->count || !w->weights) {
        free_weights(w);
        return NULL;
    }
    for (int i = 0; i < to; i++) { /* in units of 1/to pixel of the scene */
        const int start = i * from, end = start + from;
        uint16_t* weights = w->weights + i * w->most;
        int given = 0;
        w->first[i] = start / to;
        w->count[i] = (end - 1) / to - w->first[i] + 1;
        for (int k = 0; k < w->count[i]; k++) { /* rounding the sum so far keeps the total at 256 */
            const int covered = min(end, (w->first[i] + k + 1) * to) - start;
            const int sum = (int)(((int64_t)covered * 256 + from / 2) / from);
            weights[k] = (uint16_t)(sum - given);
            given = sum;
        }
    }
    return w;
}

void scaled_destroy(Scaled* scaled) {
    if (scaled->dc) DeleteDC(scaled->dc);
    if (scaled->bitmap) DeleteObject(scaled->bitmap);
    free_weights(scaled->columns);
    free_weights(scaled->rows);
    memset(scaled, 0, sizeof *scaled);
}

static bool create(Scaled* scaled, int width, int height) {
    scaled_destroy(scaled);
    BITMAPINFO info;
    memset(&info, 0, sizeof info);
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height; /* top-down */
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* pixels = NULL;
    scaled->dc = CreateCompatibleDC(NULL);
    scaled->bitmap = CreateDIBSection(scaled->dc, &info, DIB_RGB_COLORS, &pixels, NULL, 0);
    scaled->columns = make_weights(GROUND_WIDTH, width);
    scaled->rows = make_weights(GROUND_HEIGHT, height);
    if (!scaled->dc || !scaled->bitmap || !scaled->columns || !scaled->rows) {
        scaled_destroy(scaled);
        return false;
    }
    SelectObject(scaled->dc, scaled->bitmap);
    scaled->pixels = pixels;
    scaled->width = width;
    scaled->height = height;
    return true;
}

/* Two colours are added up in one number, with 16 bits for each. */
#define RED_BLUE 0x00ff00ffu
#define ROUND 0x00800080u

static void shrink(Scaled* scaled, const Scene* scene, const RECT* target) {
    static uint32_t red_blue[GROUND_WIDTH], green[GROUND_WIDTH];
    const struct Weights *columns = scaled->columns, *rows = scaled->rows;
    const int left = columns->first[target->left],
              right = columns->first[target->right - 1] + columns->count[target->right - 1];
    for (int y = target->top; y < target->bottom; y++) {
        for (int x = left; x < right; x++) red_blue[x] = ROUND, green[x] = 0x80;
        for (int k = 0; k < rows->count[y]; k++) {
            const uint32_t weight = rows->weights[y * rows->most + k];
            const uint32_t* source = scene->pixels + (rows->first[y] + k) * GROUND_WIDTH;
            for (int x = left; x < right; x++) {
                red_blue[x] += (source[x] & RED_BLUE) * weight;
                green[x] += (source[x] >> 8 & 0xff) * weight;
            }
        }
        uint32_t* out = scaled->pixels + y * scaled->width;
        for (int x = target->left; x < target->right; x++) {
            const uint16_t* weights = columns->weights + x * columns->most;
            const int first = columns->first[x], count = columns->count[x];
            uint32_t both = ROUND, middle = 0x80;
            for (int k = 0; k < count; k++) {
                both += (red_blue[first + k] >> 8 & RED_BLUE) * weights[k];
                middle += (green[first + k] >> 8) * weights[k];
            }
            out[x] = 0xff000000u | (both >> 8 & RED_BLUE) | (middle & 0xff00);
        }
    }
}

bool scaled_update(Scaled* scaled, const Scene* scene, int width, int height, const RECT* part) {
    const RECT all = {0, 0, GROUND_WIDTH, GROUND_HEIGHT};
    RECT needed = all;
    if ((scaled->width != width || scaled->height != height) && !create(scaled, width, height)) return false;
    if (part && !IntersectRect(&needed, part, &all)) return true;
    GdiFlush();
    for (int row = needed.top / SCENE_TILE; row <= (needed.bottom - 1) / SCENE_TILE; row++) {
        for (int column = needed.left / SCENE_TILE; column <= (needed.right - 1) / SCENE_TILE; column++) {
            if (scaled->seen[row][column] == scene->changes[row][column]) continue;
            scaled->seen[row][column] = scene->changes[row][column];
            /* Pixels on the border belong to both tiles. */
            const RECT target = {column * SCENE_TILE * width / GROUND_WIDTH, row * SCENE_TILE * height / GROUND_HEIGHT,
                                 min(width, (column + 1) * SCENE_TILE * width / GROUND_WIDTH + 1),
                                 min(height, (row + 1) * SCENE_TILE * height / GROUND_HEIGHT + 1)};
            shrink(scaled, scene, &target);
        }
    }
    return true;
}
