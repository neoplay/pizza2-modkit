/* Widescreen versions of pictures that fill the city view: cities on the options page, building sites of restaurants. */
#ifndef PAUSE_H
#define PAUSE_H

#include "common.h"

/* Both keep the picture at the right edge. The new area shows it enlarged, blurred and darkened, with a gradual transition.
 */
bool widen_pause_picture(const Buffer* original, int extra, Buffer* out); /* a sprite */
bool widen_building_site(const Buffer* original, int extra, Buffer* out); /* a TGA file */

#endif
