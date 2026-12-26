#include "pages.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "patch.h"
#include "tga.h"

/* The original pictures are bottom-up TGA files with 8 bits per pixel and a palette, the wide ones use 24 bits. */
#define TGA_HEADER 18
#define PALETTE_SIZE 768
#define PIXELS (TGA_HEADER + PALETTE_SIZE)
#define HEIGHT 600
#define BAR_TOP 551

/* Recipe page: a plain part of the table, repeated to cover the new area. */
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

/* Colours one row of the area above the bar. */
typedef void (*TableRow)(const Picture* picture, int y, int width, uint8_t* row);

static void recipe_row(const Picture* picture, int y, int width, uint8_t* row) {
    const int extra = width - ORIGINAL_WIDTH;
    double tone[3];
    edge_tone(picture, y, tone);
    for (int x = 0; x < width; x++) {
        if (x >= extra + BEVEL) {
            int source_x = x - extra;
            bool bevel = y < BEVEL && source_x < TABLE_RIGHT;
            memcpy(row + x * 3, colour_at(picture, source_x, bevel ? 2 * BEVEL - 1 - y : y), 3);
        } else {
            int distance = extra + BEVEL - 1 - x; /* gets darker away from the page */
            extended_colour(picture, distance, y, tone, 1 - 0.55 * distance / (extra + BEVEL), row + x * 3);
        }
    }
}

/* ---- statistics page ---- */

/* Only a narrow strip of the desk is visible to the left of the papers. Its grain is horizontal, so it can be drawn out
   to any length. Between COVERED_TOP and COVERED_BOTTOM the binding and the papers reach the edge of the picture; below
   DESK_TOP the strip is free. */
enum { DESK_WIDTH = 4, DESK_TOP = 135, DESK_BOTTOM = 545, COVERED_TOP = 48, COVERED_BOTTOM = 114 };

static double smooth_step(double t) {
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return t * t * (3 - 2 * t);
}

static int desk_source_row(int y) {
    const int size = DESK_BOTTOM - DESK_TOP;
    return DESK_TOP + mirrored(y - DESK_TOP + 2 * size, size);
}

/* Factors that make the rows shown around row y match the brightness of the original there. */
static void desk_tone(const Picture* picture, int y, double tone[3]) {
    enum { ROWS = 40 };
    double edge[3] = {0, 0, 0}, shown[3] = {0, 0, 0};
    for (int v = y - ROWS; v <= y + ROWS; v++) {
        if (v < 0 || v >= BAR_TOP || (v >= COVERED_TOP && v < COVERED_BOTTOM)) continue;
        for (int u = 0; u < DESK_WIDTH; u++)
            for (int c = 0; c < 3; c++) {
                edge[c] += colour_at(picture, u, v)[c];
                shown[c] += colour_at(picture, u, desk_source_row(v))[c];
            }
    }
    for (int c = 0; c < 3; c++) tone[c] = shown[c] > 0 ? edge[c] / shown[c] : 1;
}

/* The binding casts a shadow that the edge of the picture cuts off. Gives the colour of that shadow around row y,
   without the bright wire in it. */
static void shadow_colour(const Picture* picture, int y, double shadow[3]) {
    enum { ROWS = 5 };
    for (int c = 0; c < 3; c++) {
        shadow[c] = 0;
        for (int middle = y - ROWS; middle <= y + ROWS; middle++) {
            int darkest = 255;
            for (int v = middle - ROWS; v <= middle + ROWS; v++) {
                int value = colour_at(picture, 0, v)[c];
                if (value < darkest) darkest = value;
            }
            shadow[c] += darkest / (2.0 * ROWS + 1);
        }
    }
}

static void statistics_row(const Picture* picture, int y, int width, uint8_t* row) {
    const int extra = width - ORIGINAL_WIDTH;
    const bool covered = y >= COVERED_TOP && y < COVERED_BOTTOM;
    double tone[3];
    desk_tone(picture, y, tone);
    /* The shadow ends softly in all directions. */
    const double depth = smooth_step((y - COVERED_TOP) / 20.0) * smooth_step((COVERED_BOTTOM - 8 - y) / 20.0);
    double shadow[3] = {0, 0, 0};
    if (covered) shadow_colour(picture, y, shadow);
    for (int x = 0; x < width; x++) {
        if (x >= extra) {
            memcpy(row + x * 3, colour_at(picture, x - extra, y), 3);
            continue;
        }
        const int distance = extra - 1 - x;
        const int u = mirrored(distance, DESK_WIDTH);
        /* The grain starts straight and then bends in long waves. */
        const double wave = 10 * sin(distance / 170.0 + y / 200.0) + 4 * sin(distance / 71.0 + 1 + y / 90.0);
        const uint8_t* desk =
            colour_at(picture, u, desk_source_row((int)floor(y + wave * smooth_step(distance / 150.0) + 0.5)));
        const uint8_t* edge = colour_at(picture, u, y);
        const double edge_share = covered ? 0 : 1 - smooth_step(distance / 60.0);
        const double tone_share = 1 - smooth_step(distance / 250.0);
        const double brightness = 1 - 0.45 * distance / extra;
        for (int c = 0; c < 3; c++) {
            double value = desk[c] * (1 + (tone[c] - 1) * tone_share);
            if (covered && shadow[c] < value)
                value += (shadow[c] - value) * depth * (1 - smooth_step(distance / (4 + 24 * depth)));
            value = (value + (edge[c] - value) * edge_share) * brightness + 0.5;
            row[x * 3 + c] = (uint8_t)(value > 255 ? 255 : value);
        }
    }
}

static bool widen_page(const Buffer* original, int width, TableRow table_row, Buffer* out) {
    static const uint8_t header[TGA_HEADER] = {0, 1, 1, 0, 0, 0, 1, 24, 0, 0, 0, 0, 0x20, 3, 0x58, 2, 8, 8};
    out->data = NULL;
    out->size = 0;
    if (original->size < PIXELS + ORIGINAL_WIDTH * HEIGHT || memcmp(original->data, header, TGA_HEADER) != 0) return false;
    const Picture picture = {original->data + TGA_HEADER, original->data + PIXELS};

    if (!tga_create(width, HEIGHT, out)) return false;
    for (int y = 0; y < HEIGHT; y++) {
        uint8_t* row = tga_row(out, y);
        if (y < BAR_TOP) {
            table_row(&picture, y, width, row);
            continue;
        }
        for (int x = 0; x < width; x++)
            memcpy(row + x * 3, colour_at(&picture, bar_column(x, width - ORIGINAL_WIDTH), y), 3);
    }
    return true;
}

bool widen_recipe_page(const Buffer* original, int width, Buffer* out) {
    return widen_page(original, width, recipe_row, out);
}

bool widen_statistics_page(const Buffer* original, int width, Buffer* out) {
    return widen_page(original, width, statistics_row, out);
}

bool centre_loading_picture(const Buffer* original, int width, Buffer* out) {
    int original_width, height;
    int16_t* pixels = tga_decode(original, &original_width, &height);
    int16_t* wide = pixels ? malloc((size_t)width * (size_t)height * sizeof *wide) : NULL;
    bool ok = wide && original_width <= width;
    if (ok) {
        uint8_t palette[PALETTE_SIZE];
        memcpy(palette, tga_palette(original), sizeof palette);
        int black = 0;
        for (int i = 1; i < 256; i++)
            if (palette[i * 3] + palette[i * 3 + 1] + palette[i * 3 + 2] <
                palette[black * 3] + palette[black * 3 + 1] + palette[black * 3 + 2])
                black = i;
        memset(palette + black * 3, 0, 3); /* the darkest colour is not quite black */
        for (int i = 0; i < width * height; i++) wide[i] = (int16_t)black;
        for (int y = 0; y < height; y++)
            memcpy(wide + y * width + (width - original_width) / 2, pixels + y * original_width,
                   (size_t)original_width * sizeof *wide);
        ok = tga_create_indexed(width, height, palette, wide, out);
    }
    free(wide);
    free(pixels);
    return ok;
}
