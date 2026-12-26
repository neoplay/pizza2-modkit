/* Widescreen versions of the game's full-screen pages, which are 800x600 pictures. */
#ifndef PAGES_H
#define PAGES_H

#include "common.h"

#define RECIPE_PAGE "pictures\\BG002.tga"
#define WIDE_RECIPE_PAGE_PATH L"pictures\\BGP02.tga"

/* Places the recipe page at the right edge, continues its wooden table to the left and stretches the bottom bar, with
   clock and money at the left end as in the city view. */
bool widen_recipe_page(const Buffer* original, int width, Buffer* out);

#endif
