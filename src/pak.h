/* Reader for the game's resource archives (Resources\*.pak). Format: docs/reverse-engineering.md */
#ifndef PAK_H
#define PAK_H

#include <stdio.h>

#include "common.h"

typedef struct {
    FILE* file;
    uint8_t* directory; /* decoded */
    uint32_t directory_size;
    uint32_t count;
    long file_size;
} Pak;

bool pak_open(Pak* pak, const wchar_t* game_dir, const wchar_t* name);
void pak_close(Pak* pak);
const char* pak_entry_name(const Pak* pak, uint32_t index);
bool pak_read(Pak* pak, uint32_t index, Buffer* out);
bool pak_read_named(Pak* pak, const char* name, Buffer* out); /* case-insensitive, logs if missing */

#endif
