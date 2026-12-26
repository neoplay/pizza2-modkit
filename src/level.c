#include "level.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char* const CITIES[CITY_COUNT] = {"ber", "lon", "mad", "mos", "par", "rio", "rom", "syd", "tok", "yor"};

bool is_original_city(const char* id) {
    for (size_t i = 0; i < CITY_COUNT; i++)
        if (strcmp(id, CITIES[i]) == 0) return true;
    return false;
}

/* Reads the quoted value of a line such as: NAME "Berlin" */
bool level_read_field(const char* text, const char* key, char* out, size_t capacity) {
    size_t key_length = strlen(key);
    for (const char* line = text; line; line = strchr(line, '\n')) {
        if (*line == '\n') line++;
        if (strncmp(line, key, key_length) != 0 || (line[key_length] != ' ' && line[key_length] != '\t')) continue;
        size_t line_length = strcspn(line, "\r\n");
        const char* start = memchr(line, '"', line_length);
        if (!start) return false;
        start++;
        const char* stop = memchr(start, '"', line_length - (size_t)(start - line));
        if (!stop || (size_t)(stop - start) >= capacity) return false;
        memcpy(out, start, (size_t)(stop - start));
        out[stop - start] = 0;
        return true;
    }
    return false;
}

/* Reads the city id of the "// BASE ber" line. "BASIS" was used by the first releases. */
bool level_read_base(const char* text, char base[4]) {
    const char* line = strstr(text, "// BASE ");
    size_t skip = 8;
    if (!line) {
        line = strstr(text, "// BASIS ");
        skip = 9;
    }
    if (!line) return false;
    strncpy(base, line + skip, 3);
    base[3] = 0;
    return is_original_city(base);
}

void level_mark_base(Buffer* description, const char* base) {
    char line[40];
    int city = 0;
    while (city < CITY_COUNT - 1 && strcmp(CITIES[city], base) != 0) city++;
    /* the last line with a key counts */
    const int length = snprintf(line, sizeof line, "\r\nBESONDERHEIT\t%d\r\n", LEVEL_BASE_MARK + city);
    description->data = realloc(description->data, description->size + (uint32_t)length);
    memcpy(description->data + description->size, line, (size_t)length);
    description->size += (uint32_t)length;
}

/* Converts UTF-8 to the game's code page with CRLF line ends. */
bool level_encode(const char* text, int size, Buffer* out) {
    int wide_size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, size, NULL, 0);
    if (wide_size == 0) return false;
    wchar_t* wide = malloc((size_t)wide_size * sizeof *wide);
    MultiByteToWideChar(CP_UTF8, 0, text, size, wide, wide_size);
    int narrow_size = WideCharToMultiByte(CODEPAGE_GAME, 0, wide, wide_size, NULL, 0, NULL, NULL);
    char* narrow = malloc((size_t)narrow_size);
    WideCharToMultiByte(CODEPAGE_GAME, 0, wide, wide_size, narrow, narrow_size, NULL, NULL);
    free(wide);
    out->data = malloc((size_t)narrow_size * 2);
    out->size = 0;
    for (int i = 0; i < narrow_size; i++) {
        if (narrow[i] == '\r') continue;
        if (narrow[i] == '\n') out->data[out->size++] = '\r';
        out->data[out->size++] = (uint8_t)narrow[i];
    }
    free(narrow);
    return true;
}
