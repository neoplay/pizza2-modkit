/* What the modal windows of the editor have in common. Sizes are given for 96 dpi. */
#ifndef DIALOG_H
#define DIALOG_H

#include "../common.h"

/* Creates the hidden window in the middle of its owner. */
HWND dialog_create(HWND owner, const wchar_t* class_name, const wchar_t* title, WNDPROC proc, int width, int height,
                   int dpi);
HWND dialog_add(HWND window, const wchar_t* class_name, const wchar_t* text, DWORD style, RECT place, int id, HFONT font,
                int dpi);

/* Shows the window until `done`, then destroys it. */
void dialog_run(HWND window, HWND owner, HWND focus, const bool* done);

/* Transparent labels on the background of a window. */
LRESULT dialog_label_colour(HDC dc);

#endif
