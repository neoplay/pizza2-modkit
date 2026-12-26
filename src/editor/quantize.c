#include "quantize.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { COLOURS = PALETTE_COLOURS, CUBE = 32, CUBE_SIZE = CUBE * CUBE * CUBE };

static int cube_index(uint32_t colour) {
    return (int)((colour >> 19 & 31) << 10 | (colour >> 11 & 31) << 5 | (colour >> 3 & 31));
}

/* Collects the colours in the order of a hash table. Returns their number, or COLOURS + 1 if there are more. */
static int exact_palette(const uint32_t* pixels, int count_pixels, uint8_t* palette, int16_t* indices) {
    enum { SLOTS = 1024 };
    uint32_t keys[SLOTS];
    int16_t values[SLOTS];
    int count = 0;
    memset(keys, 0, sizeof keys);
    for (int i = 0; i < count_pixels; i++) {
        const uint32_t colour = pixels[i] | 0xff000000u;
        uint32_t slot = (colour * 2654435761u) >> 22;
        while (keys[slot] && keys[slot] != colour) slot = (slot + 1) % SLOTS;
        if (!keys[slot]) {
            if (count == COLOURS) return COLOURS + 1;
            keys[slot] = colour;
            values[slot] = (int16_t)count;
            palette[count * 3] = (uint8_t)colour;
            palette[count * 3 + 1] = (uint8_t)(colour >> 8);
            palette[count * 3 + 2] = (uint8_t)(colour >> 16);
            count++;
        }
        indices[i] = values[slot];
    }
    return count;
}

typedef struct {
    int low[3], high[3]; /* cube coordinates, inclusive: blue, green, red */
    double weight;
} ColourBox;

static void shrink_box(const uint32_t* histogram, ColourBox* box) {
    ColourBox found = {{CUBE, CUBE, CUBE}, {-1, -1, -1}, 0};
    int c[3];
    for (c[2] = box->low[2]; c[2] <= box->high[2]; c[2]++)
        for (c[1] = box->low[1]; c[1] <= box->high[1]; c[1]++)
            for (c[0] = box->low[0]; c[0] <= box->high[0]; c[0]++) {
                const uint32_t amount = histogram[c[2] << 10 | c[1] << 5 | c[0]];
                if (!amount) continue;
                found.weight += amount;
                for (int i = 0; i < 3; i++) {
                    found.low[i] = min(found.low[i], c[i]);
                    found.high[i] = max(found.high[i], c[i]);
                }
            }
    *box = found;
}

/* Divides the box at the middle of its colours along the longest side. */
static void split_box(const uint32_t* histogram, ColourBox* box, ColourBox* other) {
    int side = 0;
    for (int i = 1; i < 3; i++)
        if (box->high[i] - box->low[i] > box->high[side] - box->low[side]) side = i;
    double sum = 0;
    int cut = box->low[side], c[3];
    for (; cut < box->high[side] - 1; cut++) {
        ColourBox slice = *box;
        slice.low[side] = slice.high[side] = cut;
        for (c[2] = slice.low[2]; c[2] <= slice.high[2]; c[2]++)
            for (c[1] = slice.low[1]; c[1] <= slice.high[1]; c[1]++)
                for (c[0] = slice.low[0]; c[0] <= slice.high[0]; c[0]++) sum += histogram[c[2] << 10 | c[1] << 5 | c[0]];
        if (sum * 2 >= box->weight) break;
    }
    *other = *box;
    box->high[side] = cut;
    other->low[side] = cut + 1;
    shrink_box(histogram, box);
    shrink_box(histogram, other);
}

/* Colours of several cities: median cut and an ordered pattern, like in the original pictures. */
static void mixed_palette(const uint32_t* pixels, int width, int height, uint8_t* palette, int16_t* indices) {
    static const int pattern[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    uint32_t* histogram = calloc(CUBE_SIZE, sizeof *histogram);
    int16_t* nearest = malloc(CUBE_SIZE * sizeof *nearest);
    ColourBox boxes[COLOURS];
    int count = 1;
    for (int i = 0; i < width * height; i++) histogram[cube_index(pixels[i])]++;
    boxes[0] = (ColourBox){{0, 0, 0}, {CUBE - 1, CUBE - 1, CUBE - 1}, 0};
    shrink_box(histogram, &boxes[0]);
    while (count < COLOURS) {
        int largest = -1;
        double most = 0;
        for (int i = 0; i < count; i++) {
            int size = 0;
            for (int k = 0; k < 3; k++) size = max(size, boxes[i].high[k] - boxes[i].low[k]);
            const double score = size * sqrt(boxes[i].weight); /* rare colours count as well */
            if (size > 0 && score > most) largest = i, most = score;
        }
        if (largest < 0) break;
        split_box(histogram, &boxes[largest], &boxes[count++]);
    }
    for (int i = 0; i < count; i++) {
        double sum[3] = {0, 0, 0};
        int c[3];
        for (c[2] = boxes[i].low[2]; c[2] <= boxes[i].high[2]; c[2]++)
            for (c[1] = boxes[i].low[1]; c[1] <= boxes[i].high[1]; c[1]++)
                for (c[0] = boxes[i].low[0]; c[0] <= boxes[i].high[0]; c[0]++)
                    for (int k = 0; k < 3; k++) sum[k] += (c[k] * 8 + 4) * (double)histogram[c[2] << 10 | c[1] << 5 | c[0]];
        for (int k = 0; k < 3; k++) palette[i * 3 + k] = (uint8_t)(sum[k] / max(1.0, boxes[i].weight));
    }
    for (int i = 0; i < CUBE_SIZE; i++) {
        const int colour[3] = {(i & 31) * 8 + 4, (i >> 5 & 31) * 8 + 4, (i >> 10) * 8 + 4};
        int best = INT_MAX;
        for (int k = 0; k < count; k++) {
            int distance = 0;
            for (int j = 0; j < 3; j++) distance += (colour[j] - palette[k * 3 + j]) * (colour[j] - palette[k * 3 + j]);
            if (distance < best) best = distance, nearest[i] = (int16_t)k;
        }
    }
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            const int shift = pattern[y & 3][x & 3] / 2 - 4;
            const uint32_t colour = pixels[y * width + x];
            uint32_t shifted = 0;
            for (int k = 0; k < 24; k += 8) shifted |= (uint32_t)min(255, max(0, (int)(colour >> k & 0xff) + shift)) << k;
            indices[y * width + x] = nearest[cube_index(shifted)];
        }
    }
    free(histogram);
    free(nearest);
}

void quantize(const uint32_t* pixels, int width, int height, uint8_t palette[PALETTE_COLOURS * 3], int16_t* indices) {
    memset(palette, 0, PALETTE_COLOURS * 3);
    if (exact_palette(pixels, width * height, palette, indices) > COLOURS)
        mixed_palette(pixels, width, height, palette, indices);
}
