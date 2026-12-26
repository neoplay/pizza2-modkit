#include "room.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "dither.h"
#include "sprite.h"

/* The ground is a pattern of paving stones that repeats after (88, 44) and (88, -44). All edges in the picture run in one
   of these two directions, so shifted copies continue them exactly. */
enum { STEP_X = 88, STEP_Y = 44 };
enum { KERB_HEIGHT = 48, /* including its shadow */ SPARE = 16, HEDGE_END = 15, BLEND = 60 };

/* Heights at which things meet the left or right edge of the picture. */
typedef struct {
    int far_edge;  /* lower edge of the grass (left) or of the far kerb (right) */
    int wall;      /* top of the wall */
    int hedge_top; /* hedge in front of the wall, including the stones */
    int hedge_bottom;
    int near_kerb; /* upper edge of the near kerb, below the picture on the left */
} Edge;

typedef struct {
    int width;
    Edge left, right;
} Layout;

static const Layout LAYOUTS[] = {
    {799, {92, 166, 284, 326, 9999}, {147, 224, 335, 381, 490}},
    {927, {136, 192, 308, 352, 9999}, {168, 257, 368, 418, 522}},
    {1055, {195, 258, 370, 414, 9999}, {157, 258, 383, 421, 527}},
};

typedef struct {
    const int16_t* pixels;
    const uint8_t* palette;
    int width, height;
    bool mirror; /* the right side is handled like the left one, counting columns from the right */
} Side;

static int index_at(const Side* side, int x, int y) {
    return side->pixels[y * side->width + (side->mirror ? side->width - 1 - x : x)];
}

/* 0, 1, ..., size - 1, size - 1, ..., 0, 0, 1, ... */
static int mirrored(int position, int size) {
    position %= 2 * size;
    return position < size ? position : 2 * size - 1 - position;
}

static double smooth_step(double t) {
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return t * t * (3 - 2 * t);
}

/* Ground behind the restaurant. Above the picture there is only grass or asphalt, which has no pattern. */
static int far_index(const Side* side, int x, int y, int steps) {
    y -= STEP_Y * steps;
    return index_at(side, x, y < 0 ? mirrored(-y - 1, 40) : y);
}

/* Ground in front of the restaurant. */
static int near_index(const Side* side, const Edge* edge, int x, int y, int distance, int steps) {
    const int height_at_edge = y + distance / 2;         /* where the line through this point meets the original picture */
    if (height_at_edge >= edge->near_kerb + KERB_HEIGHT) /* asphalt looks the same everywhere, take it from the far side */
        return index_at(side, mirrored(distance - 1, STEP_X), mirrored(y, 60));
    if (height_at_edge >= edge->near_kerb - 3) {
        int length = 2 * (side->height - 1 - height_at_edge); /* of the part of this line that is in the picture */
        if (length > STEP_X) length = STEP_X;
        const int along = mirrored(distance - 1, length);
        return index_at(side, along, height_at_edge + along / 2);
    }
    y += STEP_Y * steps;
    const int top = edge->hedge_bottom + x / 2 + 12; /* clear of the stones, and not on a joint */
    int bottom = edge->near_kerb + x / 2 - 4;
    if (bottom > side->height) bottom = side->height;
    while (y < top) y += 2 * STEP_Y;
    while (y >= bottom) y -= 2 * STEP_Y;
    return index_at(side, x, y);
}

/* The hedge ends in a half ellipse. Returns its pixel or CLEAR_PIXEL. */
static int hedge_index(const Side* side, const Edge* edge, int y, int distance) {
    const double half = (edge->hedge_bottom - edge->hedge_top) / 2.0;
    const double t = (y - (edge->hedge_top + half - distance / 2.0)) / half;
    if (distance > HEDGE_END || fabs(t) >= 1 || distance >= HEDGE_END * sqrt(1 - t * t)) return CLEAR_PIXEL;
    return index_at(side, STEP_X - distance, y + STEP_Y);
}

/* Colours the pixel `distance` columns outside the picture. */
static void ground_colour(const Side* side, const Edge* edge, int y, int distance, double brightness, float* out) {
    const int steps = (distance + STEP_X - 1) / STEP_X, x = STEP_X * steps - distance;
    const int hedge = hedge_index(side, edge, y, distance);
    double far_share = 0;
    if (hedge == CLEAR_PIXEL) {
        /* Both parts show the same stones, only the light differs. */
        far_share = smooth_step((edge->wall + distance / 2.0 - y) / BLEND);
        if (y < edge->far_edge + distance / 2 + 8) far_share = 1;
        if (y >= edge->near_kerb - distance / 2 - 3) far_share = 0;
    }
    const int front = hedge != CLEAR_PIXEL ? hedge : far_share < 1 ? near_index(side, edge, x, y, distance, steps) : 0;
    const int back = far_share > 0 ? far_index(side, x, y, steps) : 0;
    for (int c = 0; c < 3; c++)
        out[c] =
            (float)((side->palette[front * 3 + c] * (1 - far_share) + side->palette[back * 3 + c] * far_share) * brightness);
}

bool widen_room(const Buffer* original, int view_width, bool* needed, Buffer* out) {
    out->data = NULL;
    out->size = 0;
    int width, height;
    int16_t* pixels = sprite_decode(original, &width, &height);
    const uint8_t* palette = sprite_palette(original);
    const Layout* layout = NULL;
    for (size_t i = 0; pixels && palette && i < sizeof LAYOUTS / sizeof *LAYOUTS; i++)
        if (LAYOUTS[i].width == width) layout = &LAYOUTS[i];
    *needed = layout && view_width > width;
    if (!*needed) {
        free(pixels);
        return layout != NULL;
    }
    const int added = (view_width - width + 1) / 2 + SPARE, wide_width = width + 2 * added;
    int16_t* wide = malloc((size_t)wide_width * (size_t)height * sizeof *wide);
    float* image = malloc((size_t)added * (size_t)height * 3 * sizeof *image);
    bool ok = wide && image;
    for (int right = 0; ok && right < 2; right++) {
        const Side side = {pixels, palette, width, height, right};
        const Edge* edge = right ? &layout->right : &layout->left;
        for (int y = 0; y < height; y++)
            for (int x = 0; x < added; x++) {
                const int distance = right ? x + 1 : added - x;
                const double brightness = 1 - 0.72 * smooth_step((double)distance / (added > 150 ? added : 150));
                ground_colour(&side, edge, y, distance, brightness, image + (y * added + x) * 3);
            }
        ok = dither(image, added, height, palette, sprite_key(original), wide + (right ? added + width : 0), wide_width);
    }
    for (int y = 0; ok && y < height; y++)
        memcpy(wide + y * wide_width + added, pixels + y * width, (size_t)width * sizeof *wide);
    ok = ok && sprite_encode(original, wide, wide_width, out);
    if (ok) sprite_move(out, -added);
    free(image);
    free(wide);
    free(pixels);
    return ok;
}
