#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../pak.h"

const SettingRule SETTING_RULES[SETTING_COUNT] = {[SETTING_RENTS] = {1, 1, 100},
                                                  [SETTING_PATIENCE] = {1, 1, 100},
                                                  [SETTING_PRICES] = {1, 1, 100},
                                                  [SETTING_INCOME] = {1, 1, 100},
                                                  [SETTING_QUALITY] = {1, 1, 100},
                                                  [SETTING_COMFORT] = {1, 1, 100},
                                                  [SETTING_CLIMATE] = {SEASONS, -40, 45},
                                                  [SETTING_CITIZENS] = {GROUPS_OF_CITIZENS, 1, 90},
                                                  [SETTING_VISITORS] = {GROUPS_OF_CITIZENS, 0, 100},
                                                  [SETTING_TASTE] = {INGREDIENTS, -1, 1}};

static const char* const KEYS[SETTING_COUNT] = {"MIETEN",  "GEDULT", "KAUFPREIS", "EINKOMMEN", "QUALITAET",
                                                "KOMFORT", "KLIMA",  "VOLK",      "BESUCHER",  "GESCHMACK"};

/* The value behind the key if the line starts with it, or NULL. */
static const char* value_of_line(const char* line, const char* key) {
    const size_t length = strlen(key);
    if (strncmp(line, key, length) != 0 || (line[length] != ' ' && line[length] != '\t')) return NULL;
    return line + length + strspn(line + length, " \t");
}

/* Reads numbers separated by blanks. Returns the end of the last one, or NULL if there are fewer. */
static const char* read_numbers(const char* text, int* values, int count) {
    for (int i = 0; i < count; i++) {
        char* end;
        text += strspn(text, " \t");
        if (!strchr("+-0123456789", *text) || !*text) return NULL;
        values[i] = (int)strtol(text, &end, 10);
        if (end == text) return NULL;
        text = end;
    }
    return text;
}

static const char* next_line(const char* line) {
    line += strcspn(line, "\n");
    return *line ? line + 1 : line;
}

bool settings_read(const char* text, Settings* settings) {
    bool found[SETTING_COUNT] = {false};
    memset(settings, 0, sizeof *settings);
    for (const char* line = text; *line; line = next_line(line)) {
        for (int i = 0; i < SETTING_COUNT; i++) {
            const char* value = value_of_line(line, KEYS[i]);
            if (value && read_numbers(value, settings->values[i], SETTING_RULES[i].count)) found[i] = true;
        }
    }
    for (int i = 0; i < SETTING_COUNT; i++)
        if (!found[i]) return false;
    return true;
}

static char* put_values(char* out, const int* values, int count) {
    for (int i = 0; i < count; i++) out += sprintf(out, i ? "\t%d" : "%d", values[i]);
    return out;
}

char* settings_write(const char* text, const Settings* settings, const char* name) {
    enum { LONGEST_VALUE = 12 };
    int lines = 1;
    for (const char* c = text; *c; c++) lines += *c == '\n';
    lines += SETTING_COUNT; /* what is missing is added at the end */
    bool found[SETTING_COUNT] = {false};
    char* result = malloc(strlen(text) + (size_t)lines * ((name ? strlen(name) : 0) + (MAX_VALUES + 2) * LONGEST_VALUE) + 1);
    char* out = result;
    for (const char* line = text; *line;) {
        const char *next = next_line(line), *rest = line; /* of the line, still to be copied */
        const char* value = name ? value_of_line(line, "NAME") : NULL;
        const char* quote = value && *value == '"' ? strpbrk(value + 1, "\"\r\n") : NULL;
        if (quote && *quote == '"') {
            out += sprintf(out, "%.*s\"%s\"", (int)(value - line), line, name);
            rest = quote + 1;
        }
        for (int i = 0; i < SETTING_COUNT; i++) {
            int old[MAX_VALUES];
            value = value_of_line(line, KEYS[i]);
            const char* end = value ? read_numbers(value, old, SETTING_RULES[i].count) : NULL;
            if (!end) continue;
            out += sprintf(out, "%.*s", (int)(value - line), line);
            out = put_values(out, settings->values[i], SETTING_RULES[i].count);
            rest = end;
            found[i] = true;
        }
        memcpy(out, rest, (size_t)(next - rest));
        out += next - rest;
        line = next;
    }
    for (int i = 0; i < SETTING_COUNT; i++) {
        if (found[i]) continue;
        out += sprintf(out, "\r\n%s\t", KEYS[i]);
        out = put_values(out, settings->values[i], SETTING_RULES[i].count);
        out += sprintf(out, "\r\n");
    }
    *out = 0;
    return result;
}

bool settings_read_cities(const wchar_t* game_dir, Settings cities[CITY_COUNT]) {
    Pak archive;
    if (!pak_open(&archive, game_dir, L"main.pak")) return false;
    bool ok = true;
    for (int i = 0; ok && i < CITY_COUNT; i++) {
        char path[32];
        Buffer file;
        snprintf(path, sizeof path, "daten\\%s.ini", CITIES[i]);
        ok = pak_read_named(&archive, path, &file);
        if (!ok) break;
        ok = settings_read((const char*)file.data, &cities[i]);
        buffer_free(&file);
    }
    pak_close(&archive);
    return ok;
}
