#include "pages.h"

#include <stdlib.h>
#include <string.h>

#include "patch.h"

/* The original pictures are bottom-up TGA files with 8 bits per pixel and a palette, the wide ones use 24 bits. */
#define TGA_HEADER 18
#define PALETTE_SIZE 768
#define PIXELS (TGA_HEADER + PALETTE_SIZE)
#define HEIGHT 600
#define BAR_TOP 551

/* A plain part of the table, enlarged and mirrored to cover the new area. */
enum { WOOD_LEFT = 552, WOOD_TOP = 150, WOOD_WIDTH = 34, WOOD_HEIGHT = 65, WOOD_SCALE = 3 };
/* A plain part of the bottom bar. */
enum { BAR_LEFT = 420, BAR_WIDTH = 120 };
/* Clock, date, money and company logo at the left end of the bar, including the divider. */
#define STATUS_WIDTH 294

typedef struct {
    const uint8_t* palette;
    const uint8_t* pixels;
} Picture;

static const uint8_t* colour_at(const Picture* picture, int x, int y) {
    return picture->palette + picture->pixels[(HEIGHT - 1 - y) * ORIGINAL_WIDTH + x] * 3;
}

/* 0, 1, ..., size - 1, size - 1, ..., 1, 0, 0, 1, ... */
static int mirrored(int position, int size) {
    position %= 2 * size;
    return position < size ? position : 2 * size - 1 - position;
}

/* Colour of the enlarged table, interpolated between the original pixels. */
static void wood_colour(const Picture* picture, int x, int y, double brightness, uint8_t* out) {
    double u = (double)mirrored(x, WOOD_WIDTH * WOOD_SCALE) / WOOD_SCALE;
    double v = (double)mirrored(y, WOOD_HEIGHT * WOOD_SCALE) / WOOD_SCALE;
    int left = (int)u, top = (int)v;
    int right = left + 1 < WOOD_WIDTH ? left + 1 : left;
    int bottom = top + 1 < WOOD_HEIGHT ? top + 1 : top;
    double fx = u - left, fy = v - top;
    const uint8_t* top_left = colour_at(picture, WOOD_LEFT + left, WOOD_TOP + top);
    const uint8_t* top_right = colour_at(picture, WOOD_LEFT + right, WOOD_TOP + top);
    const uint8_t* bottom_left = colour_at(picture, WOOD_LEFT + left, WOOD_TOP + bottom);
    const uint8_t* bottom_right = colour_at(picture, WOOD_LEFT + right, WOOD_TOP + bottom);
    for (int c = 0; c < 3; c++) {
        double upper = (1 - fx) * top_left[c] + fx * top_right[c];
        double lower = (1 - fx) * bottom_left[c] + fx * bottom_right[c];
        out[c] = (uint8_t)(((1 - fy) * upper + fy * lower) * brightness + 0.5);
    }
}

/* Original column to show at column x of the wide bar: the status area on the left, the unchanged end on the right and a
   plain part in between. */
static int bar_column(int x, int extra) {
    if (x < STATUS_WIDTH) return x;
    if (x >= extra + STATUS_WIDTH) return x - extra;
    return BAR_LEFT + mirrored(x, BAR_WIDTH);
}

bool widen_recipe_page(const Buffer* original, int width, Buffer* out) {
    static const uint8_t header[TGA_HEADER] = {0, 1, 1, 0, 0, 0, 1, 24, 0, 0, 0, 0, 0x20, 3, 0x58, 2, 8, 8};
    out->data = NULL;
    out->size = 0;
    if (original->size < PIXELS + ORIGINAL_WIDTH * HEIGHT || memcmp(original->data, header, TGA_HEADER) != 0) return false;
    const Picture picture = {original->data + TGA_HEADER, original->data + PIXELS};

    out->size = (uint32_t)(TGA_HEADER + width * HEIGHT * 3);
    out->data = calloc(1, out->size);
    if (!out->data) return false;
    out->data[2] = 2; /* uncompressed true colour */
    out->data[12] = (uint8_t)width;
    out->data[13] = (uint8_t)(width >> 8);
    out->data[14] = (uint8_t)HEIGHT;
    out->data[15] = (uint8_t)(HEIGHT >> 8);
    out->data[16] = 24;

    const int extra = width - ORIGINAL_WIDTH;
    for (int y = 0; y < HEIGHT; y++) {
        uint8_t* row = out->data + TGA_HEADER + (HEIGHT - 1 - y) * width * 3;
        for (int x = 0; x < width; x++) {
            uint8_t* pixel = row + x * 3;
            if (y >= BAR_TOP) {
                memcpy(pixel, colour_at(&picture, bar_column(x, extra), y), 3);
            } else if (x >= extra) {
                memcpy(pixel, colour_at(&picture, x - extra, y), 3);
            } else {
                int distance = extra - 1 - x; /* gets darker away from the page */
                wood_colour(&picture, distance, y, 1 - 0.55 * distance / extra, pixel);
            }
        }
    }
    return true;
}
