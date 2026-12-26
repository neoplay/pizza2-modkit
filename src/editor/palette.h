/* The list of objects to place, grouped by the beginning of their names. */
#ifndef PALETTE_H
#define PALETTE_H

#include "assets.h"

typedef struct {
    Assets* assets;
    HWND group, subgroup, search, list; /* two combo boxes, edit, owner-drawn list box */
    HFONT font;
    int item_height;
} Palette;

void palette_create(Palette* palette, HWND parent, HFONT font, int dpi, int first_id); /* uses four ids */
void palette_show(const Palette* palette, bool visible);
void palette_find(Palette* palette, const wchar_t* search); /* NULL shows the sights */
void palette_refill(Palette* palette);
void palette_group_chosen(Palette* palette);
void palette_subgroup_chosen(Palette* palette);
int palette_selected(const Palette* palette); /* object or NO_OBJECT */
void palette_select(Palette* palette, int object);
void palette_draw_item(const Palette* palette, const DRAWITEMSTRUCT* item);

/* Name of an object for the user, without file extension. */
void object_title(const Assets* assets, int object, wchar_t* out, size_t capacity);

#endif
