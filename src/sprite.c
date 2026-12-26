#include "sprite.h"

#include <stdlib.h>
#include <string.h>

#define HEADER 33
#define PALETTE_SIZE 768

static uint16_t read_u16(const uint8_t* p) { return (uint16_t)(p[0] | p[1] << 8); }

static void write_u16(uint8_t* p, int value) {
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

void sprite_placement(const Buffer* sprite, int* x, int* y, int* canvas_width, int* canvas_height) {
    *x = (int16_t)read_u16(sprite->data + 11);
    *y = (int16_t)read_u16(sprite->data + 13);
    *canvas_width = read_u16(sprite->data + 19);
    *canvas_height = read_u16(sprite->data + 21);
}

void sprite_move(Buffer* sprite, int columns) { write_u16(sprite->data + 11, read_u16(sprite->data + 11) + columns); }

/* Offset behind the run-length data, 0 if the sprite is damaged. */
static uint32_t data_end(const Buffer* sprite) {
    if (sprite->size < HEADER) return 0;
    uint32_t data_size = read_u32(sprite->data);
    return data_size > sprite->size - HEADER ? 0 : HEADER + data_size;
}

uint8_t sprite_key(const Buffer* sprite) { return sprite->data[29]; }

const uint8_t* sprite_palette(const Buffer* sprite) {
    uint32_t end = data_end(sprite);
    return end == 0 || sprite->size - end < PALETTE_SIZE ? NULL : sprite->data + end;
}

int16_t* sprite_decode(const Buffer* sprite, int* width, int* height) {
    const uint32_t end = data_end(sprite);
    if (end == 0) return NULL;
    const uint8_t key = sprite_key(sprite);
    *width = read_u16(sprite->data + 7);
    *height = read_u16(sprite->data + 9);
    if (*width == 0 || *height == 0) return NULL;
    int16_t* pixels = malloc((size_t)*width * (size_t)*height * sizeof *pixels);
    if (!pixels) return NULL;
    uint32_t read = HEADER;
    for (int y = 0; y < *height; y++) {
        int16_t* row = pixels + y * *width;
        for (int x = 0; x < *width;) {
            bool run = read < end && sprite->data[read] == key;
            int length = run && read + 1 < end ? sprite->data[read + 1] : 1;
            if (read + (run ? 2 : 1) > end || x + length > *width) {
                free(pixels);
                return NULL;
            }
            for (int i = 0; i < length; i++) row[x++] = run ? CLEAR_PIXEL : sprite->data[read];
            read += run ? 2 : 1;
        }
    }
    if (read != end) {
        free(pixels);
        return NULL;
    }
    return pixels;
}

static void encode_row(const int16_t* row, int width, uint8_t key, uint8_t** out) {
    for (int x = 0; x < width;) {
        if (row[x] != CLEAR_PIXEL) {
            *(*out)++ = (uint8_t)row[x++];
            continue;
        }
        int run = 1;
        while (x + run < width && row[x + run] == CLEAR_PIXEL && run < 255) run++;
        *(*out)++ = key;
        *(*out)++ = (uint8_t)run;
        x += run;
    }
}

bool sprite_encode(const Buffer* original, const int16_t* pixels, int width, Buffer* out) {
    const uint32_t end = data_end(original);
    out->data = NULL;
    out->size = 0;
    if (end == 0) return false;
    const int height = read_u16(original->data + 9);
    const int extra = width - read_u16(original->data + 7);
    const uint32_t rest = original->size - end;
    uint8_t* result = malloc(HEADER + (size_t)height * (size_t)width * 2 + rest);
    if (!result) return false;
    uint8_t* write = result + HEADER;
    for (int y = 0; y < height; y++) encode_row(pixels + y * width, width, sprite_key(original), &write);

    const uint32_t size = (uint32_t)(write - result) - HEADER;
    memcpy(result, original->data, HEADER);
    memcpy(write, original->data + end, rest);
    write_u32(result, size);
    write_u32(result + 25, size);
    write_u16(result + 7, width);
    write_u16(result + 19, read_u16(original->data + 19) + extra); /* size of the picture it was cut from */
    out->data = result;
    out->size = HEADER + size + rest;
    return true;
}
