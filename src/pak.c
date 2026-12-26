#include "pak.h"

#include <stdlib.h>
#include <string.h>

#include "messages.h"

#define HEADER_SIZE 0x6c
#define ENTRY_SIZE 20 /* file time (8), size, data offset, name offset */
#define MAX_DIRECTORY_SIZE 0x1000000

static const char MAGIC[] = "ResourceFile-ID-7654\n\r";

static bool load_directory(Pak* pak) {
    uint8_t header[HEADER_SIZE];
    if (fread(header, 1, HEADER_SIZE, pak->file) != HEADER_SIZE) return false;
    if (memcmp(header, MAGIC, sizeof MAGIC - 1) != 0) return false;
    pak->directory_size = read_u32(header + 0x60);
    if (pak->directory_size < 4 || pak->directory_size > MAX_DIRECTORY_SIZE) return false;
    pak->directory = calloc(1, pak->directory_size + 1);
    if (!pak->directory) return false;
    if (fread(pak->directory, 1, pak->directory_size, pak->file) != pak->directory_size) return false;
    if (read_u32(header + 0x68) != 0) { /* obfuscated */
        for (uint32_t i = 0; i < pak->directory_size; i++) pak->directory[i] = (uint8_t)(pak->directory[i] - i) ^ 0xaa;
    }
    pak->count = read_u32(pak->directory);
    return pak->count <= (pak->directory_size - 4) / ENTRY_SIZE;
}

bool pak_open(Pak* pak, const wchar_t* game_dir, const wchar_t* name) {
    wchar_t path[PATH_CAP];
    memset(pak, 0, sizeof *pak);
    format_path(path, PATH_CAP, L"%ls\\Resources\\%ls", game_dir, name);
    pak->file = _wfopen(path, L"rb");
    if (!pak->file) {
        log_line(MSG_PAK_MISSING, name);
        return false;
    }
    fseek(pak->file, 0, SEEK_END);
    pak->file_size = ftell(pak->file);
    rewind(pak->file);
    if (!load_directory(pak)) {
        log_line(MSG_PAK_UNKNOWN, name);
        pak_close(pak);
        return false;
    }
    return true;
}

void pak_close(Pak* pak) {
    if (pak->file) fclose(pak->file);
    free(pak->directory);
    memset(pak, 0, sizeof *pak);
}

static const uint8_t* entry_at(const Pak* pak, uint32_t index) { return pak->directory + 4 + index * ENTRY_SIZE; }

const char* pak_entry_name(const Pak* pak, uint32_t index) {
    uint32_t names = 4 + pak->count * ENTRY_SIZE;
    uint32_t offset = read_u32(entry_at(pak, index) + 16);
    return offset < pak->directory_size - names ? (const char*)pak->directory + names + offset : "";
}

bool pak_read(Pak* pak, uint32_t index, Buffer* out) {
    uint32_t size = read_u32(entry_at(pak, index) + 8);
    uint32_t offset = read_u32(entry_at(pak, index) + 12);
    out->data = NULL;
    out->size = 0;
    if ((uint64_t)HEADER_SIZE + offset + size > (uint64_t)pak->file_size) return false;
    out->data = calloc(1, (size_t)size + 2);
    if (!out->data) return false;
    out->size = size;
    fseek(pak->file, (long)(HEADER_SIZE + offset), SEEK_SET);
    if (fread(out->data, 1, size, pak->file) != size) {
        buffer_free(out);
        return false;
    }
    return true;
}

bool pak_read_named(Pak* pak, const char* name, Buffer* out) {
    for (uint32_t i = 0; i < pak->count; i++)
        if (_stricmp(pak_entry_name(pak, i), name) == 0) return pak_read(pak, i, out);
    log_line(MSG_ENTRY_MISSING, name);
    out->data = NULL;
    out->size = 0;
    return false;
}
