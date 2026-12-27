/* Builds everything the mod wants to place in the game folder, in memory only. */
#ifndef PAYLOAD_H
#define PAYLOAD_H

#include "common.h"

#define MOD_EXE L"pizza2_modkit.exe"

typedef struct {
    bool texts;
    bool levels;
    bool widescreen;
    bool windowed; /* instead of the whole screen */
    bool crash_log;
    bool smooth;     /* more pictures per second */
    bool speed_keys; /* keys 1 to 4 change the speed of the game */
    bool training;   /* keys to train the whole staff of a restaurant */
    bool guests;     /* a key shows what guests dislike */
    bool fixed_ratings;
    int screen_width;
    int screen_height;
} Options;

typedef struct {
    wchar_t path[REL_CAP]; /* relative to the game folder */
    Buffer content;
    uint64_t hash;
} PayloadFile;

/* Settings of cnc-ddraw, which writes the place of the window into them. Never an edit of the user. */
#define DISPLAY_CONFIG_PATH L"ddraw.ini"

typedef struct {
    PayloadFile* files;
    int count;
} Payload;

bool payload_build(Payload* payload, const wchar_t* game_dir, const wchar_t* kit_dir, const Options* options);
bool payload_contains(const Payload* payload, const wchar_t* path);
void payload_free(Payload* payload);

#endif
