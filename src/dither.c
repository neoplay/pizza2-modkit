#include "dither.h"

#include <stdlib.h>
#include <string.h>

static int clamp(int value, int low, int high) { return value < low ? low : value > high ? high : value; }

/* Palette entry closest to a colour. `cache` holds the answers for colours rounded to 6 bits per channel, plus 1. */
static int nearest(const uint8_t* palette, int key, const int colour[3], uint16_t* cache) {
    int rounded[3];
    for (int c = 0; c < 3; c++) rounded[c] = clamp(colour[c], 0, 255) >> 2;
    uint16_t* entry = &cache[rounded[0] << 12 | rounded[1] << 6 | rounded[2]];
    if (*entry == 0) {
        int best = -1, best_distance = 0;
        for (int i = 0; i < 256; i++) {
            if (i == key) continue;
            int distance = 0;
            for (int c = 0; c < 3; c++) {
                int difference = palette[i * 3 + c] - (rounded[c] * 4 + 2);
                distance += difference * difference;
            }
            if (best < 0 || distance < best_distance) best = i, best_distance = distance;
        }
        *entry = (uint16_t)(best + 1);
    }
    return *entry - 1;
}

bool dither(const float* image, int width, int height, const uint8_t* palette, int key, int16_t* out, int out_width) {
    const size_t line = (size_t)(width + 2) * 3;
    int* errors = calloc(line * 2, sizeof *errors);
    uint16_t* cache = calloc(1 << 18, sizeof *cache);
    if (!errors || !cache) {
        free(errors);
        free(cache);
        return false;
    }
    for (int y = 0; y < height; y++) {
        int* now = errors + (y & 1 ? line : 0) + 3;
        int* next = errors + (y & 1 ? 0 : line) + 3;
        memset(next - 3, 0, line * sizeof *next);
        for (int x = 0; x < width; x++) {
            int colour[3];
            for (int c = 0; c < 3; c++) colour[c] = (int)(image[(y * width + x) * 3 + c] + 0.5f) + now[x * 3 + c] / 16;
            const int index = nearest(palette, key, colour, cache);
            out[y * out_width + x] = (int16_t)index;
            for (int c = 0; c < 3; c++) {
                const int error = clamp(colour[c], 0, 255) - palette[index * 3 + c];
                now[(x + 1) * 3 + c] += error * 7;
                next[(x - 1) * 3 + c] += error * 3;
                next[x * 3 + c] += error * 5;
                next[(x + 1) * 3 + c] += error;
            }
        }
    }
    free(errors);
    free(cache);
    return true;
}
