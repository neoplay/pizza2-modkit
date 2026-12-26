#include "names.h"

#include <string.h>
#include <wchar.h>

#include "../messages.h"

static const struct {
    const char* prefix;
    const wchar_t* title;
} TITLES[] = {
#define TITLE(prefix, title) {prefix, title},
    ED_OBJECT_TITLES(TITLE)
#undef TITLE
};

/* The longest prefix counts, so that "H_POLIZEIARM" is not "H_POLIZEI". */
static const wchar_t* find_title(const Assets* assets, int object) {
    const wchar_t* title = NULL;
    size_t longest = 0;
    if (object < 0) return NULL;
    for (size_t i = 0; i < sizeof TITLES / sizeof *TITLES; i++) {
        const size_t length = strlen(TITLES[i].prefix);
        if (length <= longest || _strnicmp(assets->objects.names[object], TITLES[i].prefix, length) != 0) continue;
        title = TITLES[i].title;
        longest = length;
    }
    return title;
}

void object_system_name(const Assets* assets, int object, wchar_t* out, size_t capacity) {
    format_path(out, capacity, L"%hs", object < 0 ? "" : assets->objects.names[object]);
    wchar_t* dot = wcsrchr(out, '.');
    if (dot) *dot = 0;
}

void object_title(const Assets* assets, int object, wchar_t* out, size_t capacity) {
    const wchar_t* title = find_title(assets, object);
    if (title)
        format_path(out, capacity, L"%ls", title);
    else
        object_system_name(assets, object, out, capacity);
}

bool object_has_title(const Assets* assets, int object) { return find_title(assets, object) != NULL; }

bool object_matches(const Assets* assets, int object, const wchar_t* search) {
    wchar_t title[NAME_SIZE], name[NAME_SIZE], words[NAME_SIZE];
    object_title(assets, object, title, NAME_SIZE);
    object_system_name(assets, object, name, NAME_SIZE);
    format_path(words, NAME_SIZE, L"%ls", search);
    CharUpperW(title); /* also umlauts */
    CharUpperW(name);
    CharUpperW(words);
    for (wchar_t* word = words + wcsspn(words, L" "); *word;) {
        const size_t length = wcscspn(word, L" ");
        const bool last = !word[length];
        word[length] = 0;
        const bool found =
            length > 1 && word[1] == '_' ? wcsncmp(name, word, length) == 0 : wcsstr(title, word) || wcsstr(name, word);
        if (!found) return false;
        if (last) break;
        word += length + 1;
        word += wcsspn(word, L" ");
    }
    return true;
}
