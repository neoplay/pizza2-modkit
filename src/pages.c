#include "pages.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "patch.h"

/* The original pictures are bottom-up TGA files with 8 bits per pixel and a palette, the wide ones use 24 bits. */
#define TGA_HEADER 18
#define PALETTE_SIZE 768
#define PIXELS (TGA_HEADER + PALETTE_SIZE)
#define HEIGHT 600
#define BAR_TOP 551

/* A plain part of the table, repeated to cover the new area. */
enum { WOOD_LEFT = 552, WOOD_TOP = 150, WOOD_WIDTH = 34, WOOD_HEIGHT = 65 };
/* The original has a bright bevel along its left and top edges. */
#define BEVEL 3
/* The top edge of the table is free of the handle and the frame up to this column. */
#define TABLE_RIGHT 415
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

/* The table at `distance` pixels to the left of the original picture. Mirrored copies of the plain part are bent along
   waves, which hides the repetition and resembles natural grain. */
static const uint8_t* table_colour(const Picture* picture, int distance, int y) {
    double v = y + 25 * sin(distance / 61.0) + 17 * sin(distance / 23.0 + 1);
    double u = distance + 9 * sin(v / 97.0) + 6 * sin(distance / 41.0);
    /* The offsets keep both positive. */
    return colour_at(picture, WOOD_LEFT + mirrored((int)u + 4 * WOOD_WIDTH, WOOD_WIDTH),
                     WOOD_TOP + mirrored((int)v + 2 * WOOD_HEIGHT, WOOD_HEIGHT));
}

/* The original table is not evenly lit. Gives the factors that make the plain part match its left edge around row y. */
static void edge_tone(const Picture* picture, int y, double tone[3]) {
    enum { COLUMNS = 5, ROWS = 24, LAST_ROW = 470 }; /* below that row the whisk covers the edge */
    if (y > LAST_ROW) y = LAST_ROW;
    double plain[3] = {0, 0, 0}, edge[3] = {0, 0, 0};
    int edge_pixels = 0;
    for (int v = y - ROWS; v <= y + ROWS; v++) {
        if (v < BEVEL) continue;
        for (int u = BEVEL; u < BEVEL + COLUMNS; u++, edge_pixels++)
            for (int c = 0; c < 3; c++) edge[c] += colour_at(picture, u, v)[c];
    }
    for (int v = 0; v < WOOD_HEIGHT; v++)
        for (int u = 0; u < WOOD_WIDTH; u++)
            for (int c = 0; c < 3; c++) plain[c] += colour_at(picture, WOOD_LEFT + u, WOOD_TOP + v)[c];
    for (int c = 0; c < 3; c++) {
        tone[c] = plain[c] > 0 ? edge[c] / edge_pixels / (plain[c] / (WOOD_WIDTH * WOOD_HEIGHT)) : 1;
        if (tone[c] < 0.8) tone[c] = 0.8;
        if (tone[c] > 1.25) tone[c] = 1.25;
    }
}

/* Left edge of a round object in row y, or `otherwise` if the row does not touch it. */
static int circle_left(int centre_x, int centre_y, int radius, int y, int otherwise) {
    int rest = radius * radius - (y - centre_y) * (y - centre_y);
    return rest > 0 ? centre_x - (int)sqrt(rest) : otherwise;
}

/* Number of columns next to the seam that mirror the original picture before it gives way to plain table. It is short
   enough not to repeat the pan, the bowl or the flour. The whisk at the bottom is cut in half by the edge of the
   original, mirroring completes it. */
static int blend_width(int y) {
    enum { USUAL = 7, WHISK = 21, WHISK_TOP = 497 };
    int limit = y >= WHISK_TOP ? WHISK : USUAL;
    int pan = circle_left(265, 273, 257, y, 100) - 6;
    int bowl = circle_left(50, 495, 36, y, 100) - BEVEL - 2;
    if (pan < limit) limit = pan;
    if (bowl < limit) limit = bowl;
    return limit > 3 ? limit : 3;
}

/* Colour of the page above the bar, `distance` pixels to the left of the first column behind the bevel. */
static void extended_colour(const Picture* picture, int distance, int y, const double tone[3], double brightness,
                            uint8_t* out) {
    const uint8_t* table = table_colour(picture, distance, y);
    int width = blend_width(y), solid = y >= 497 ? width * 2 / 3 : width / 3;
    double weight = distance < solid ? 1 : distance >= width ? 0 : 1 - (double)(distance - solid) / (width - solid);
    weight = weight * weight * (3 - 2 * weight);
    const uint8_t* mirror = colour_at(picture, BEVEL + (distance < width ? distance : 0), y < BEVEL ? 2 * BEVEL - 1 - y : y);
    const double reach = 160; /* distance over which the tone of the edge fades out */
    double closeness = distance < reach ? 1 - distance / reach : 0;
    closeness = closeness * closeness * (3 - 2 * closeness);
    for (int c = 0; c < 3; c++) {
        double plain = table[c] * (1 + (tone[c] - 1) * closeness);
        double value = (mirror[c] * weight + plain * (1 - weight)) * brightness + 0.5;
        out[c] = (uint8_t)(value > 255 ? 255 : value);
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
        double tone[3];
        edge_tone(&picture, y, tone);
        for (int x = 0; x < width; x++) {
            uint8_t* pixel = row + x * 3;
            if (y >= BAR_TOP) {
                memcpy(pixel, colour_at(&picture, bar_column(x, extra), y), 3);
            } else if (x >= extra + BEVEL) {
                int source_x = x - extra;
                bool bevel = y < BEVEL && source_x < TABLE_RIGHT;
                memcpy(pixel, colour_at(&picture, source_x, bevel ? 2 * BEVEL - 1 - y : y), 3);
            } else {
                int distance = extra + BEVEL - 1 - x; /* gets darker away from the page */
                extended_colour(&picture, distance, y, tone, 1 - 0.55 * distance / (extra + BEVEL), pixel);
            }
        }
    }
    return true;
}
