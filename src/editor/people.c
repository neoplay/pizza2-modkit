#include "people.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../level.h"
#include "../pak.h"

/* What the game calls surnames are first names. */
static const wchar_t* const SECTIONS[NAME_LISTS] = {L"[SURNAME-FEMALE]", L"[SURNAME-MALE]", L"[NAME]"};
#define BLANKS L" \t"
#define LINE_END L"\r\n"

/* Next line with something in it, without blanks around. Returns false at the end. */
static bool next_name(const wchar_t** text, const wchar_t** name, int* length) {
    while (**text) {
        const wchar_t* line = *text + wcsspn(*text, BLANKS);
        const size_t size = wcscspn(*text, LINE_END);
        const wchar_t* end = *text + size;
        *text = end + wcsspn(end, LINE_END);
        while (end > line && (end[-1] == ' ' || end[-1] == '\t')) end--;
        if (end <= line) continue;
        *name = line;
        *length = (int)(end - line);
        return true;
    }
    return false;
}

static void parse(const wchar_t* text, People* people) {
    const wchar_t* name;
    int length, list = -1;
    wchar_t* ends[NAME_LISTS];
    for (int i = 0; i < NAME_LISTS; i++) {
        ends[i] = people->lists[i] = malloc((2 * wcslen(text) + 1) * sizeof *text);
        *ends[i] = 0;
    }
    while (next_name(&text, &name, &length)) {
        if (*name == '/' || *name == '\\') continue; /* comments */
        if (*name == '[') {
            list = -1;
            for (int i = 0; i < NAME_LISTS; i++)
                if (wcslen(SECTIONS[i]) == (size_t)length && wcsncmp(name, SECTIONS[i], (size_t)length) == 0) list = i;
        } else if (list >= 0) {
            wmemcpy(ends[list], name, (size_t)length);
            wcscpy(ends[list] + length, LINE_END);
            ends[list] += length + 2;
        }
    }
}

static bool parse_file(const Buffer* file, UINT code_page, People* people) {
    const int size = MultiByteToWideChar(code_page, 0, (const char*)file->data, (int)file->size, NULL, 0);
    wchar_t* text = calloc((size_t)size + 1, sizeof *text);
    MultiByteToWideChar(code_page, 0, (const char*)file->data, (int)file->size, text, size);
    parse(text, people);
    free(text);
    for (int i = 0; i < NAME_LISTS; i++)
        if (!*people->lists[i]) {
            people_free(people);
            return false;
        }
    return true;
}

static void own_path(wchar_t* path, const wchar_t* kit_dir, const char* id) {
    format_path(path, PATH_CAP, L"%ls\\levels\\%hs.nam", kit_dir, id);
}

bool people_read_city(const wchar_t* game_dir, const char* base, People* people) {
    Pak archive;
    Buffer file;
    char name[32];
    memset(people, 0, sizeof *people);
    snprintf(name, sizeof name, "daten\\names_%s.txt", base);
    if (!pak_open(&archive, game_dir, L"main.pak")) return false;
    const bool found = pak_read_named(&archive, name, &file);
    pak_close(&archive);
    if (!found) return false;
    const bool ok = parse_file(&file, CODEPAGE_GAME, people);
    buffer_free(&file);
    return ok;
}

bool people_read(const wchar_t* kit_dir, const wchar_t* game_dir, const char* id, const char* base, People* people) {
    wchar_t path[PATH_CAP];
    Buffer file;
    own_path(path, kit_dir, id);
    if (file_exists(path) && read_file(path, &file)) {
        const bool ok = parse_file(&file, CP_UTF8, people);
        buffer_free(&file);
        if (ok) return true;
    }
    return people_read_city(game_dir, base, people);
}

void people_free(People* people) {
    for (int i = 0; i < NAME_LISTS; i++) free(people->lists[i]);
    memset(people, 0, sizeof *people);
}

int people_count(const wchar_t* list) {
    const wchar_t* name;
    int length, count = 0;
    while (next_name(&list, &name, &length)) count++;
    return count;
}

NamesProblem people_check(const wchar_t* list, int* start, int* length) {
    const wchar_t *text = list, *name;
    *start = *length = 0;
    if (people_count(list) == 0) return NAMES_EMPTY;
    while (next_name(&text, &name, length)) {
        BOOL replaced = FALSE;
        char letters[2 * LONGEST_NAME];
        *start = (int)(name - list);
        if (*length > LONGEST_NAME) return NAME_TOO_LONG;
        /* the game takes these at the beginning for something else, and has no other letters than those of its code page */
        WideCharToMultiByte(CODEPAGE_GAME, WC_NO_BEST_FIT_CHARS, name, *length, letters, sizeof letters, NULL, &replaced);
        if (replaced || wcschr(L"/\\[", *name)) return NAME_BAD_LETTER;
    }
    return NAMES_GOOD;
}

static bool same_names(const wchar_t* a, const wchar_t* b) {
    const wchar_t *first, *second;
    int first_length, second_length;
    for (;;) {
        const bool more = next_name(&a, &first, &first_length);
        if (more != next_name(&b, &second, &second_length)) return false;
        if (!more) return true;
        if (first_length != second_length || wcsncmp(first, second, (size_t)first_length) != 0) return false;
    }
}

bool people_save(const wchar_t* kit_dir, const char* id, const People* people, const People* city) {
    wchar_t path[PATH_CAP];
    size_t capacity = 100;
    bool same = true;
    own_path(path, kit_dir, id);
    for (int i = 0; i < NAME_LISTS; i++) {
        capacity += 2 * wcslen(people->lists[i]) + 2; /* a line end may be a single character */
        same = same && same_names(people->lists[i], city->lists[i]);
    }
    if (same) return !file_exists(path) || delete_file(path);

    wchar_t *text = malloc(capacity * sizeof *text), *out = text;
    for (int i = 0; i < NAME_LISTS; i++) {
        const wchar_t *list = people->lists[i], *name;
        int length;
        out += swprintf(out, 40, L"%ls" LINE_END, SECTIONS[i]);
        while (next_name(&list, &name, &length)) {
            wmemcpy(out, name, (size_t)length);
            wcscpy(out + length, LINE_END);
            out += length + 2;
        }
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, text, (int)(out - text), NULL, 0, NULL, NULL);
    char* bytes = malloc((size_t)size + 1);
    WideCharToMultiByte(CP_UTF8, 0, text, (int)(out - text), bytes, size, NULL, NULL);
    const bool ok = write_file(path, bytes, (uint32_t)size);
    free(text);
    free(bytes);
    return ok;
}
