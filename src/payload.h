/* Builds everything the mod wants to place in the game folder, in memory only. */
#ifndef PAYLOAD_H
#define PAYLOAD_H

#include "common.h"

#define MOD_EXE L"pizza2_modkit.exe"

typedef struct {
    bool texts;
    bool levels;
    bool widescreen; /* needs scaling: monitors do not offer the wide display modes */
    bool scaling;
    bool reverse_drag; /* right-button drag moves the map instead of the view */
    bool crash_log;
    bool smooth;     /* more pictures per second */
    bool speed_keys; /* keys 1 to 4 change the speed of the game */
    int screen_width;
    int screen_height;
} Options;

typedef struct {
    wchar_t path[REL_CAP]; /* relative to the game folder */
    Buffer content;
    uint64_t hash;
} PayloadFile;

typedef struct {
    PayloadFile* files;
    int count;
} Payload;

bool payload_build(Payload* payload, const wchar_t* game_dir, const wchar_t* kit_dir, const Options* options);
bool payload_contains(const Payload* payload, const wchar_t* path);
void payload_free(Payload* payload);

#endif
