#include "pause.h"

#include <stdlib.h>
#include <string.h>

#include "dither.h"
#include "sprite.h"
#include "tga.h"

#define TRANSITION 150 /* columns of the original in which it appears gradually */
#define BLUR_RADIUS 6
#define BLUR_PASSES 3

static int clamp(int value, int low, int high) { return value < low ? low : value > high ? high : value; }

/* Averages the 2 * BLUR_RADIUS + 1 neighbours of `count` values that are `step` apart. */
static void blur_line(float* values, int count, int step, float* copy) {
    for (int i = 0; i < count; i++) copy[i] = values[i * step];
    float sum = 0;
    for (int i = -BLUR_RADIUS; i <= BLUR_RADIUS; i++) sum += copy[clamp(i, 0, count - 1)];
    for (int i = 0; i < count; i++) {
        values[i * step] = sum / (2 * BLUR_RADIUS + 1);
        sum += copy[clamp(i + BLUR_RADIUS + 1, 0, count - 1)] - copy[clamp(i - BLUR_RADIUS, 0, count - 1)];
    }
}

static void blur(float* image, int width, int height, float* copy) {
    for (int pass = 0; pass < BLUR_PASSES; pass++)
        for (int c = 0; c < 3; c++) {
            for (int y = 0; y < height; y++) blur_line(image + y * width * 3 + c, width, 3, copy);
            for (int x = 0; x < width; x++) blur_line(image + x * 3 + c, height, width * 3, copy);
        }
}

/* Fills `image` with the left part of the picture, enlarged from width to width + extra and centred vertically. */
static void enlarge(const int16_t* pixels, const uint8_t* palette, int width, int height, int extra, float* image,
                    int image_width) {
    const float step = (float)width / (float)(width + extra);
    const float top = (float)height * (1 - step) / 2;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < image_width; x++) {
            const float u = (float)x * step, v = top + (float)y * step;
            const int u0 = (int)u, v0 = (int)v;
            const float fu = u - (float)u0, fv = v - (float)v0;
            for (int k = 0; k < 4; k++) {
                const int column = clamp(u0 + (k & 1), 0, width - 1), row = clamp(v0 + (k >> 1), 0, height - 1);
                const int index = pixels[row * width + column];
                const float weight = (k & 1 ? fu : 1 - fu) * (k >> 1 ? fv : 1 - fv);
                if (index == CLEAR_PIXEL) continue;
                for (int c = 0; c < 3; c++) image[(y * image_width + x) * 3 + c] += weight * palette[index * 3 + c];
            }
        }
}

/* The new area and the transition as a true-colour image, new_width = extra + TRANSITION columns wide. */
static float* compose(const int16_t* pixels, const uint8_t* palette, int width, int height, int extra) {
    const int new_width = extra + TRANSITION;
    float* image = calloc((size_t)new_width * (size_t)height * 3, sizeof *image);
    float* line = malloc((size_t)(new_width > height ? new_width : height) * sizeof *line);
    if (!image || !line) {
        free(image);
        free(line);
        return NULL;
    }
    enlarge(pixels, palette, width, height, extra, image, new_width);
    blur(image, new_width, height, line);
    free(line);
    for (int y = 0; y < height; y++)
        for (int x = 0; x < new_width; x++) {
            const float brightness = 0.45f + 0.35f * (float)x / (float)new_width;
            float share = x < extra ? 0 : (float)(x - extra + 1) / TRANSITION; /* of the original */
            share = share * share * (3 - 2 * share);
            const int index = x < extra ? CLEAR_PIXEL : pixels[y * width + x - extra];
            float* pixel = image + (y * new_width + x) * 3;
            for (int c = 0; c < 3; c++) {
                pixel[c] *= brightness;
                if (index != CLEAR_PIXEL) pixel[c] += (palette[index * 3 + c] - pixel[c]) * share;
            }
        }
    return image;
}

/* Copies the columns behind the transition. */
static void append_original(const int16_t* pixels, int width, int height, int extra, int16_t* wide) {
    for (int y = 0; y < height; y++)
        memcpy(wide + y * (width + extra) + extra + TRANSITION, pixels + y * width + TRANSITION,
               (size_t)(width - TRANSITION) * sizeof *wide);
}

bool widen_pause_picture(const Buffer* original, int extra, Buffer* out) {
    int width, height;
    out->data = NULL;
    out->size = 0;
    int16_t* pixels = sprite_decode(original, &width, &height);
    const uint8_t* palette = sprite_palette(original);
    if (!pixels || !palette || width <= TRANSITION) {
        free(pixels);
        return false;
    }
    const int wide_width = width + extra, new_width = extra + TRANSITION;
    float* image = compose(pixels, palette, width, height, extra);
    int16_t* wide = malloc((size_t)wide_width * (size_t)height * sizeof *wide);
    bool ok = image && wide && dither(image, new_width, height, palette, sprite_key(original), wide, wide_width);
    if (ok) {
        append_original(pixels, width, height, extra, wide);
        ok = sprite_encode(original, wide, wide_width, out);
    }
    free(wide);
    free(image);
    free(pixels);
    return ok;
}

bool widen_building_site(const Buffer* original, int extra, Buffer* out) {
    int width, height;
    out->data = NULL;
    out->size = 0;
    int16_t* pixels = tga_decode(original, &width, &height);
    if (!pixels || width <= TRANSITION) {
        free(pixels);
        return false;
    }
    const uint8_t* palette = tga_palette(original);
    const int wide_width = width + extra, new_width = extra + TRANSITION;
    float* image = compose(pixels, palette, width, height, extra);
    int16_t* wide = malloc((size_t)wide_width * (size_t)height * sizeof *wide);
    bool ok = image && wide && dither(image, new_width, height, palette, NO_KEY, wide, wide_width);
    if (ok) {
        append_original(pixels, width, height, extra, wide);
        ok = tga_create_indexed(wide_width, height, palette, wide, out);
    }
    free(wide);
    free(image);
    free(pixels);
    return ok;
}
