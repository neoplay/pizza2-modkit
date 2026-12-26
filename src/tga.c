#include "tga.h"

#include <stdlib.h>
#include <string.h>

#define HEADER 18
#define PALETTE_SIZE 768

static int read_u16(const uint8_t* p) { return p[0] | p[1] << 8; }

const uint8_t* tga_palette(const Buffer* file) { return file->data + HEADER; }

int16_t* tga_decode(const Buffer* file, int* width, int* height) {
    static const uint8_t palette_info[] = {0, 0, 0, 1, 24}; /* first entry 0, 256 entries of 24 bits */
    const uint8_t* data = file->data;
    if (file->size < HEADER + PALETTE_SIZE || data[0] != 0 || data[1] != 1 || (data[2] != 1 && data[2] != 9) ||
        memcmp(data + 3, palette_info, sizeof palette_info) != 0 || data[16] != 8)
        return NULL;
    const bool compressed = data[2] == 9, top_down = data[17] & 0x20;
    *width = read_u16(data + 12);
    *height = read_u16(data + 14);
    const int count = *width * *height;
    int16_t* pixels = count > 0 ? malloc((size_t)count * sizeof *pixels) : NULL;
    if (!pixels) return NULL;
    uint32_t read = HEADER + PALETTE_SIZE;
    for (int done = 0; done < count;) {
        int length = count;
        bool repeat = false;
        if (compressed) {
            if (read >= file->size) break;
            repeat = data[read] & 0x80;
            length = (data[read++] & 0x7f) + 1;
        }
        const uint32_t needed = repeat ? 1 : (uint32_t)length;
        if (length > count - done || needed > file->size - read) break;
        for (int i = 0; i < length; i++, done++) {
            const int y = done / *width;
            pixels[(top_down ? y : *height - 1 - y) * *width + done % *width] = data[read + (repeat ? 0 : (uint32_t)i)];
        }
        read += needed;
        if (done == count) return pixels;
    }
    free(pixels);
    return NULL;
}

static void write_size(uint8_t* header, int width, int height) {
    header[12] = (uint8_t)width;
    header[13] = (uint8_t)(width >> 8);
    header[14] = (uint8_t)height;
    header[15] = (uint8_t)(height >> 8);
}

bool tga_create(int width, int height, Buffer* out) {
    out->size = (uint32_t)(HEADER + width * height * 3);
    out->data = calloc(1, out->size);
    if (!out->data) {
        out->size = 0;
        return false;
    }
    out->data[2] = 2; /* uncompressed true colour, bottom-up */
    write_size(out->data, width, height);
    out->data[16] = 24;
    return true;
}

bool tga_create_indexed(int width, int height, const uint8_t* palette, const int16_t* pixels, Buffer* out) {
    out->size = (uint32_t)(HEADER + PALETTE_SIZE + width * height);
    out->data = calloc(1, out->size);
    if (!out->data) {
        out->size = 0;
        return false;
    }
    out->data[1] = 1; /* has a palette: 256 entries of 24 bits */
    out->data[2] = 1; /* uncompressed palette indices, bottom-up */
    out->data[6] = 1;
    out->data[7] = 24;
    write_size(out->data, width, height);
    out->data[16] = 8;
    memcpy(out->data + HEADER, palette, PALETTE_SIZE);
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++)
            out->data[HEADER + PALETTE_SIZE + (height - 1 - y) * width + x] = (uint8_t)pixels[y * width + x];
    return true;
}

uint8_t* tga_row(const Buffer* file, int y) {
    const int width = read_u16(file->data + 12), height = read_u16(file->data + 14);
    return file->data + HEADER + (height - 1 - y) * width * 3;
}
