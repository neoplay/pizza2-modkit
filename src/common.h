/* Shared helpers: buffers, file access, hashing and the user-visible log. */
#ifndef COMMON_H
#define COMMON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <wchar.h>
#include <windows.h>

#define PATH_CAP 520 /* capacity of absolute path buffers */
#define REL_CAP 160  /* capacity of paths relative to the game folder */
#define LOG_CAP 16384

typedef struct {
    uint8_t* data;
    uint32_t size;
} Buffer;

extern wchar_t log_text[LOG_CAP];
void log_clear(void);
void log_line(const wchar_t* format, ...);

/* wprintf into a fixed buffer, always terminated. */
void format_path(wchar_t* out, size_t capacity, const wchar_t* format, ...);

bool file_exists(const wchar_t* path);
bool read_file(const wchar_t* path, Buffer* out);
/* Writes to a temporary file first, so a failure never leaves a half-written target. */
bool write_file(const wchar_t* path, const void* data, uint32_t size);

/* Both retry for up to a second while another program holds the file. */
bool move_file(const wchar_t* from, const wchar_t* to, bool replace);
bool delete_file(const wchar_t* path);

void buffer_free(Buffer* buffer);
uint64_t hash_bytes(const uint8_t* data, uint32_t size); /* FNV-1a */
uint32_t read_u32(const uint8_t* p);
void write_u32(uint8_t* p, uint32_t value);

#endif
