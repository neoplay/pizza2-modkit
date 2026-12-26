/* Widescreen versions of the game's full-screen pages, which are 800x600 pictures. */
#ifndef PAGES_H
#define PAGES_H

#include "common.h"

#define RECIPE_PAGE "pictures\\BG002.tga"
#define WIDE_RECIPE_PAGE_PATH L"pictures\\BGP02.tga"
#define LOADING_PICTURE "pictures\\Pe_loading.tga"
#define WIDE_LOADING_PICTURE_PATH L"pictures\\Pw_loading.tga"
#define STATISTICS_PAGE "pictures\\BG003.tga"
#define WIDE_STATISTICS_PAGE_PATH L"pictures\\BGP03.tga"

/* Both place the page at the right edge, continue its table to the left and stretch the bottom bar, with clock and money
   at the left end as in the city view. */
bool widen_recipe_page(const Buffer* original, int width, Buffer* out);
bool widen_statistics_page(const Buffer* original, int width, Buffer* out);

/* The loading picture is drawn at x=0 on top of the last video frame. The wide version has black sides, like the menus. */
bool centre_loading_picture(const Buffer* original, int width, Buffer* out);

#endif
