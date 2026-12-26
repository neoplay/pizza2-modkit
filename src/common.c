#include "common.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

wchar_t log_text[LOG_CAP];

void log_clear(void) { log_text[0] = 0; }

void log_line(const wchar_t* format, ...) {
    wchar_t line[1200];
    va_list args;
    va_start(args, format);
    _vsnwprintf(line, 1199, format, args);
    line[1199] = 0;
    va_end(args);
    if (wcslen(log_text) + wcslen(line) + 3 <= LOG_CAP) {
        wcscat(log_text, line);
        wcscat(log_text, L"\r\n");
    }
}

void format_path(wchar_t* out, size_t capacity, const wchar_t* format, ...) {
    va_list args;
    va_start(args, format);
    _vsnwprintf(out, capacity - 1, format, args);
    out[capacity - 1] = 0;
    va_end(args);
}

bool file_exists(const wchar_t* path) { return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES; }

bool read_file(const wchar_t* path, Buffer* out) {
    out->data = NULL;
    out->size = 0;
    FILE* file = _wfopen(path, L"rb");
    if (!file) return false;
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);
    bool ok = false;
    if (size >= 0 && (out->data = calloc(1, (size_t)size + 2)) != NULL) {
        out->size = (uint32_t)size;
        ok = fread(out->data, 1, out->size, file) == out->size;
    }
    fclose(file);
    if (!ok) buffer_free(out);
    return ok;
}

/* Virus scanners and indexers briefly lock files that were just written. */
static bool wait_if_locked(int attempt) {
    DWORD error = GetLastError();
    if (attempt >= 20 || (error != ERROR_SHARING_VIOLATION && error != ERROR_ACCESS_DENIED)) return false;
    Sleep(50);
    return true;
}

bool move_file(const wchar_t* from, const wchar_t* to, bool replace) {
    for (int attempt = 0; !MoveFileExW(from, to, replace ? MOVEFILE_REPLACE_EXISTING : 0); attempt++)
        if (!wait_if_locked(attempt)) return false;
    return true;
}

bool delete_file(const wchar_t* path) {
    for (int attempt = 0; !DeleteFileW(path); attempt++)
        if (!wait_if_locked(attempt)) return false;
    return true;
}

bool write_file(const wchar_t* path, const void* data, uint32_t size) {
    wchar_t temp[PATH_CAP];
    format_path(temp, PATH_CAP, L"%ls.tmp-modkit", path);
    FILE* file = _wfopen(temp, L"wb");
    if (!file) return false;
    bool ok = fwrite(data, 1, size, file) == size;
    if (fclose(file) != 0) ok = false;
    if (ok) ok = move_file(temp, path, true);
    if (!ok) DeleteFileW(temp);
    return ok;
}

void buffer_free(Buffer* buffer) {
    free(buffer->data);
    buffer->data = NULL;
    buffer->size = 0;
}

uint64_t hash_bytes(const uint8_t* data, uint32_t size) {
    uint64_t hash = 14695981039346656037ULL;
    for (uint32_t i = 0; i < size; i++) hash = (hash ^ data[i]) * 1099511628211ULL;
    return hash;
}

uint32_t read_u32(const uint8_t* p) {
    uint32_t value;
    memcpy(&value, p, 4);
    return value;
}

void write_u32(uint8_t* p, uint32_t value) { memcpy(p, &value, 4); }
