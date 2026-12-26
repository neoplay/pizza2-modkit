#include "pause.h"

#include <stdlib.h>
#include <string.h>

#include "sprite.h"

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

/* Palette entry closest to a colour. `cache` holds the answers for colours rounded to 6 bits per channel, plus 1. */
static int nearest(const uint8_t* palette, uint8_t key, const int colour[3], uint16_t* cache) {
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

/* Reduces the image to the palette with Floyd-Steinberg dithering. */
static void dither(const float* image, int image_width, int height, const uint8_t* palette, uint8_t key, uint16_t* cache,
                   int* errors, int16_t* out, int out_width) {
    const size_t line = (size_t)(image_width + 2) * 3;
    memset(errors, 0, line * 2 * sizeof *errors);
    for (int y = 0; y < height; y++) {
        int* now = errors + (y & 1 ? line : 0) + 3;
        int* next = errors + (y & 1 ? 0 : line) + 3;
        memset(next - 3, 0, line * sizeof *next);
        for (int x = 0; x < image_width; x++) {
            int colour[3];
            for (int c = 0; c < 3; c++) colour[c] = (int)(image[(y * image_width + x) * 3 + c] + 0.5f) + now[x * 3 + c] / 16;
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
    int16_t* wide = malloc((size_t)wide_width * (size_t)height * sizeof *wide);
    float* image = calloc((size_t)new_width * (size_t)height * 3, sizeof *image);
    float* line = malloc((size_t)(new_width > height ? new_width : height) * sizeof *line);
    int* errors = malloc((size_t)(new_width + 2) * 6 * sizeof *errors);
    uint16_t* cache = calloc(1 << 18, sizeof *cache);
    bool ok = wide && image && line && errors && cache;
    if (ok) {
        enlarge(pixels, palette, width, height, extra, image, new_width);
        blur(image, new_width, height, line);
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
        dither(image, new_width, height, palette, sprite_key(original), cache, errors, wide, wide_width);
        for (int y = 0; y < height; y++)
            memcpy(wide + y * wide_width + new_width, pixels + y * width + TRANSITION,
                   (size_t)(width - TRANSITION) * sizeof *wide);
        ok = sprite_encode(original, wide, wide_width, out);
    }
    free(cache);
    free(errors);
    free(line);
    free(image);
    free(wide);
    free(pixels);
    return ok;
}
