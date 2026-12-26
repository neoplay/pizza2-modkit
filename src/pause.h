/* Widescreen versions of the city pictures on the options page. */
#ifndef PAUSE_H
#define PAUSE_H

#include "common.h"

/* Keeps the picture at the right edge. The new area shows it enlarged, blurred and darkened, with a gradual transition. */
bool widen_pause_picture(const Buffer* original, int extra, Buffer* out);

#endif
