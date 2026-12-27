/* The look of the windows of the mod-kit and the map editor. Buttons and check boxes stay those of Windows and are only
   painted here, so keys and screen readers work as usual. With high contrast turned on in Windows, nothing is painted. */
#ifndef THEME_H
#define THEME_H

#include "common.h"

typedef enum {
    THEME_BACK, /* of windows */
    THEME_CARD, /* of lists and groups of controls */
    THEME_TEXT,
    THEME_FAINT, /* text of less importance */
    THEME_LINE,
    THEME_HEADER, /* the bar on top of the mod-kit */
    THEME_HEADER_TEXT,
    THEME_ACCENT, /* the main button and what is chosen */
    THEME_ACCENT_TEXT,
    THEME_CHOSEN, /* behind the chosen row of a list */
    THEME_GOOD,
    THEME_BAD,
    THEME_COLOURS
} ThemeColour;

COLORREF theme_colour(ThemeColour colour);
HBRUSH theme_brush(ThemeColour colour);

/* Paints a button from now on, whatever its style is. `main` stands out. `behind` is the colour around it. */
void theme_button(HWND button, bool main, ThemeColour behind);

/* A box with round corners. */
void theme_box(HDC dc, RECT place, int radius, COLORREF fill, COLORREF border, COLORREF behind);

/* The icon of both programs in the wanted size. */
HICON theme_icon(int size);

/* For WM_CTLCOLORSTATIC: transparent text on the background. */
LRESULT theme_label(HDC dc, ThemeColour text, ThemeColour behind);

#endif
