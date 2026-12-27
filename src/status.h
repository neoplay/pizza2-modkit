/* What the window has to know before it offers anything. */
#ifndef STATUS_H
#define STATUS_H

#include "payload.h"

typedef enum {
    GAME_NOT_CHOSEN,
    GAME_NOT_FOUND,
    GAME_INCOMPLETE,    /* its archives are missing */
    GAME_OTHER_VERSION, /* pizza2.exe cannot be patched */
    GAME_ORIGINAL,      /* the first state in which the mod can be installed */
    GAME_MODDED
} GameStatus;

GameStatus game_status(const wchar_t* game_dir);

/* Whether the game runs, with or without the mod, from whatever folder. */
bool game_running(void);

/* Changes with everything the user can change between two installations: options, levels, and the mod-kit itself. */
uint64_t setup_fingerprint(const wchar_t* kit_dir, const Options* options);

#endif
