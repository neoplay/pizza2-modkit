/* Binary patches for pizza2.exe and the matching HUD frame sprite. */
#ifndef PATCH_H
#define PATCH_H

#include "common.h"

#define ORIGINAL_WIDTH 800
#define CRASH_LOG_LIBRARY "modkit_crashlog.dll"
#define SPEED_LIBRARY "modkit_speed.dll"
#define TRAINING_LIBRARY "modkit_training.dll"
#define GUESTS_LIBRARY "modkit_guests.dll"
#define ORIGINAL_VIEW_WIDTH 596 /* of the city or restaurant, the rest is covered by the panel on the right */
#define FRAME_SPRITE "sprites\\BG001.spr"
#define WIDE_FRAME_PATH L"sprites\\BGW01.spr"

/* Width of the 600-pixel-high game picture that matches the monitor's aspect ratio. */
int picture_width(int screen_width, int screen_height);

/* What to change in the executable. */
typedef struct {
    int width; /* of the game picture */
    bool crash_log;
    bool level_sounds; /* own levels sound like their base cities */
    bool smooth;       /* draws the city up to 60 times a second instead of 12 */
    bool speed_keys;
    bool training;
    bool guests;
    bool fixed_ratings; /* corrects two mistakes in how citizens rate restaurants */
    bool windowed;      /* the mouse can leave the game */
} Patches;

/* Patches the executable in memory. Returns false, without a usable
 * result, for unknown versions. */
bool patch_executable(Buffer* exe, const Patches* patches);

/* Builds a frame sprite of the given width from the original 800x600 one. */
bool widen_frame_sprite(const Buffer* sprite, int width, Buffer* out);

#endif
