/* Widescreen versions of the restaurants' surroundings (filiale_<size>_<style>_back.spr). */
#ifndef ROOM_H
#define ROOM_H

#include "common.h"

/* Continues pavement, grass and street on both sides so that the picture covers a view of `view_width` pixels when it is
   centred. *needed is false, and nothing is created, if the picture is wide enough already. */
bool widen_room(const Buffer* original, int view_width, bool* needed, Buffer* out);

#endif
