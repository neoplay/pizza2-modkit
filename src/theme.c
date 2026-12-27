#include "theme.h"

#include <commctrl.h>
#include <stdlib.h>
#include <string.h>

/* Everything is drawn larger and then shrunk, which makes the edges smooth. */
enum { FINER = 4 };

static bool plain(void) {
    static int answer = -1;
    if (answer < 0) {
        HIGHCONTRASTW contrast = {.cbSize = sizeof contrast};
        answer = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof contrast, &contrast, 0) &&
                 (contrast.dwFlags & HCF_HIGHCONTRASTON);
    }
    return answer;
}

COLORREF theme_colour(ThemeColour colour) {
    static const COLORREF colours[THEME_COLOURS] = {
        [THEME_BACK] = RGB(0xf5, 0xf6, 0xf8),        [THEME_CARD] = RGB(0xff, 0xff, 0xff),
        [THEME_TEXT] = RGB(0x23, 0x27, 0x2e),        [THEME_FAINT] = RGB(0x68, 0x6e, 0x78),
        [THEME_LINE] = RGB(0xc3, 0xc8, 0xd0),        [THEME_HEADER] = RGB(0x2f, 0x6b, 0x3f),
        [THEME_HEADER_TEXT] = RGB(0xff, 0xff, 0xff), [THEME_ACCENT] = RGB(0xd2, 0x41, 0x2b),
        [THEME_ACCENT_TEXT] = RGB(0xff, 0xff, 0xff), [THEME_CHOSEN] = RGB(0xf8, 0xdd, 0xd8),
        [THEME_GOOD] = RGB(0x2c, 0x7a, 0x34),        [THEME_BAD] = RGB(0xb0, 0x2a, 0x17)};
    static const int system[THEME_COLOURS] = {[THEME_BACK] = COLOR_WINDOW,
                                              [THEME_CARD] = COLOR_WINDOW,
                                              [THEME_TEXT] = COLOR_WINDOWTEXT,
                                              [THEME_FAINT] = COLOR_WINDOWTEXT,
                                              [THEME_LINE] = COLOR_WINDOWTEXT,
                                              [THEME_HEADER] = COLOR_WINDOW,
                                              [THEME_HEADER_TEXT] = COLOR_WINDOWTEXT,
                                              [THEME_ACCENT] = COLOR_HIGHLIGHT,
                                              [THEME_ACCENT_TEXT] = COLOR_HIGHLIGHTTEXT,
                                              [THEME_CHOSEN] = COLOR_HIGHLIGHT,
                                              [THEME_GOOD] = COLOR_WINDOWTEXT,
                                              [THEME_BAD] = COLOR_WINDOWTEXT};
    return plain() ? GetSysColor(system[colour]) : colours[colour];
}

HBRUSH theme_brush(ThemeColour colour) {
    static HBRUSH brushes[THEME_COLOURS];
    if (!brushes[colour]) brushes[colour] = CreateSolidBrush(theme_colour(colour));
    return brushes[colour];
}

/* `part` of 100 of `to`, the rest of `from`. */
static COLORREF blend(COLORREF from, COLORREF to, int part) {
    const int r = GetRValue(from) + (GetRValue(to) - GetRValue(from)) * part / 100,
              g = GetGValue(from) + (GetGValue(to) - GetGValue(from)) * part / 100,
              b = GetBValue(from) + (GetBValue(to) - GetBValue(from)) * part / 100;
    return RGB(r, g, b);
}

/* ---- smooth shapes ---- */

typedef struct {
    HDC dc, target;
    HGDIOBJ old;
    HBITMAP bitmap;
    uint32_t* pixels;
    RECT place;
} Shape;

static BITMAPINFO describe_bitmap(int width, int height) {
    BITMAPINFO info;
    memset(&info, 0, sizeof info);
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height; /* from top to bottom */
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    return info;
}

static Shape shape_begin(HDC target, RECT place, COLORREF behind) {
    const int width = max(1, place.right - place.left) * FINER, height = max(1, place.bottom - place.top) * FINER;
    const BITMAPINFO info = describe_bitmap(width, height);
    Shape shape = {.dc = CreateCompatibleDC(target), .target = target, .place = place};
    void* pixels = NULL;
    shape.bitmap = CreateDIBSection(target, &info, DIB_RGB_COLORS, &pixels, NULL, 0);
    shape.pixels = pixels;
    shape.old = SelectObject(shape.dc, shape.bitmap);
    HBRUSH brush = CreateSolidBrush(behind);
    FillRect(shape.dc, &(RECT){0, 0, width, height}, brush);
    DeleteObject(brush);
    return shape;
}

static void shape_end(Shape* shape) {
    const int width = shape->place.right - shape->place.left, height = shape->place.bottom - shape->place.top;
    uint32_t* small =
        shape->pixels && width > 0 && height > 0 ? malloc((size_t)width * (size_t)height * sizeof *small) : NULL;
    GdiFlush();
    if (small) {
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                uint32_t sums[3] = {0};
                for (int i = 0; i < FINER * FINER; i++) {
                    const uint32_t pixel = shape->pixels[(y * FINER + i / FINER) * width * FINER + x * FINER + i % FINER];
                    for (int k = 0; k < 3; k++) sums[k] += pixel >> (8 * k) & 0xff;
                }
                small[y * width + x] =
                    sums[0] / (FINER * FINER) | sums[1] / (FINER * FINER) << 8 | sums[2] / (FINER * FINER) << 16;
            }
        }
        const BITMAPINFO info = describe_bitmap(width, height);
        SetDIBitsToDevice(shape->target, shape->place.left, shape->place.top, (DWORD)width, (DWORD)height, 0, 0, 0,
                          (UINT)height, small, &info, DIB_RGB_COLORS);
        free(small);
    }
    SelectObject(shape->dc, shape->old);
    DeleteObject(shape->bitmap);
    DeleteDC(shape->dc);
}

static void round_box(const Shape* shape, RECT area, int radius, COLORREF fill, COLORREF border) {
    HBRUSH outer = CreateSolidBrush(border), inner = CreateSolidBrush(fill);
    HGDIOBJ old_pen = SelectObject(shape->dc, GetStockObject(NULL_PEN)), old_brush = SelectObject(shape->dc, outer);
    const int line = max(1, radius / 4); /* grows with the resolution like the corners */
    RoundRect(shape->dc, area.left * FINER, area.top * FINER, area.right * FINER + 1, area.bottom * FINER + 1,
              2 * radius * FINER, 2 * radius * FINER);
    SelectObject(shape->dc, inner);
    RoundRect(shape->dc, (area.left + line) * FINER, (area.top + line) * FINER, (area.right - line) * FINER + 1,
              (area.bottom - line) * FINER + 1, 2 * (radius - line) * FINER, 2 * (radius - line) * FINER);
    SelectObject(shape->dc, old_brush);
    SelectObject(shape->dc, old_pen);
    DeleteObject(outer);
    DeleteObject(inner);
}

void theme_box(HDC dc, RECT place, int radius, COLORREF fill, COLORREF border, COLORREF behind) {
    Shape shape = shape_begin(dc, place, behind);
    round_box(&shape, (RECT){0, 0, place.right - place.left, place.bottom - place.top}, radius, fill, border);
    shape_end(&shape);
}

/* ---- buttons ---- */

enum { MAIN = 0x100 }; /* together with the colour behind the button */

static bool shows_focus(HWND button, LRESULT state) {
    return (state & BST_FOCUS) && !(SendMessageW(button, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
}

static void draw_check_box(HWND button, HDC dc, RECT area, LRESULT state, int unit) {
    const bool checked = (state & 3) == BST_CHECKED, enabled = IsWindowEnabled(button);
    const COLORREF card = theme_colour(THEME_CARD), accent = theme_colour(THEME_ACCENT);
    COLORREF fill = checked ? accent : card,
             border = checked ? accent : blend(theme_colour(THEME_LINE), theme_colour(THEME_TEXT), 30);
    if (state & (BST_HOT | BST_PUSHED)) border = checked ? theme_colour(THEME_BAD) : accent;
    if (!enabled) fill = border = blend(fill, card, 60);
    const COLORREF behind = GetPixel(dc, 0, 0);
    const int side = 15 * unit / 4, top = (area.bottom - side) / 2;
    Shape shape = shape_begin(dc, (RECT){0, top, side, top + side}, behind);
    round_box(&shape, (RECT){0, 0, side, side}, max(2, 3 * unit / 4), fill, border);
    if (checked) {
        HPEN pen = CreatePen(PS_SOLID, side * FINER / 7, theme_colour(THEME_ACCENT_TEXT));
        HGDIOBJ old = SelectObject(shape.dc, pen);
        const int s = side * FINER;
        const POINT tick[] = {{s * 25 / 100, s * 52 / 100}, {s * 43 / 100, s * 70 / 100}, {s * 76 / 100, s * 32 / 100}};
        Polyline(shape.dc, tick, 3);
        SelectObject(shape.dc, old);
        DeleteObject(pen);
    }
    shape_end(&shape);
    wchar_t text[200];
    GetWindowTextW(button, text, 200);
    SetTextColor(dc, theme_colour(enabled ? THEME_TEXT : THEME_FAINT));
    RECT place = {side + 7 * unit / 4, 0, area.right, area.bottom};
    RECT size = place;
    DrawTextW(dc, text, -1, &size, DT_SINGLELINE | DT_CALCRECT);
    if (shows_focus(button, state)) {
        const int middle = area.bottom / 2, half = (size.bottom - size.top) / 2 + 1;
        RECT frame = {place.left - 2, middle - half, min(area.right, size.right + 3), middle + half};
        FrameRect(dc, &frame, theme_brush(THEME_ACCENT));
    }
    DrawTextW(dc, text, -1, &place, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
}

static void draw_push_button(HWND button, HDC dc, RECT area, LRESULT state, int unit, bool main) {
    const bool strong = main || (state & 3) == BST_CHECKED, enabled = IsWindowEnabled(button);
    const COLORREF behind = GetPixel(dc, 0, 0), accent = theme_colour(THEME_ACCENT);
    COLORREF fill = theme_colour(strong ? THEME_ACCENT : THEME_CARD),
             text = theme_colour(strong ? THEME_ACCENT_TEXT : THEME_TEXT);
    COLORREF border = strong ? accent : theme_colour(THEME_LINE);
    if (!enabled) {
        fill = strong ? blend(accent, behind, 65) : blend(fill, behind, 60);
        border = strong ? fill : blend(border, behind, 40);
        text = strong ? theme_colour(THEME_ACCENT_TEXT) : blend(text, behind, 55);
    } else if (state & BST_PUSHED) {
        fill = strong ? blend(accent, RGB(0, 0, 0), 22) : theme_colour(THEME_CHOSEN);
        border = strong ? fill : accent;
    } else if (state & BST_HOT) {
        fill = strong ? blend(accent, RGB(0, 0, 0), 10) : blend(fill, theme_colour(THEME_CHOSEN), 45);
        border = strong ? fill : accent;
    }
    Shape shape = shape_begin(dc, area, behind);
    round_box(&shape, area, unit, fill, border);
    if (shows_focus(button, state)) {
        const int inset = max(2, 3 * unit / 4);
        const COLORREF ring = strong ? theme_colour(THEME_ACCENT_TEXT) : accent;
        round_box(&shape, (RECT){inset, inset, area.right - inset, area.bottom - inset}, max(2, unit - 1), fill, ring);
    }
    shape_end(&shape);
    wchar_t label[100];
    GetWindowTextW(button, label, 100);
    SetTextColor(dc, text);
    DrawTextW(dc, label, -1, &area, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS);
}

static void draw_button(HWND button, HDC target, DWORD_PTR look) {
    RECT area;
    GetClientRect(button, &area);
    HDC dc = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, max(1, area.right), max(1, area.bottom));
    HGDIOBJ old_bitmap = SelectObject(dc, bitmap);
    HGDIOBJ old_font = SelectObject(dc, (HFONT)SendMessageW(button, WM_GETFONT, 0, 0));
    FillRect(dc, &area, theme_brush((ThemeColour)(look & 0xff)));
    SetBkMode(dc, TRANSPARENT);
    const LRESULT state = SendMessageW(button, BM_GETSTATE, 0, 0);
    const LONG_PTR style = GetWindowLongPtrW(button, GWL_STYLE);
    const int unit = max(4, MulDiv(4, GetDeviceCaps(target, LOGPIXELSX), 96)); /* radius of the corners */
    if ((style & BS_TYPEMASK) == BS_AUTOCHECKBOX && !(style & BS_PUSHLIKE))
        draw_check_box(button, dc, area, state, unit);
    else
        draw_push_button(button, dc, area, state, unit, (look & MAIN) != 0);
    BitBlt(target, 0, 0, area.right, area.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old_font);
    SelectObject(dc, old_bitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
}

static LRESULT CALLBACK button_proc(HWND button, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR id, DWORD_PTR look) {
    switch (message) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT paint;
            HDC dc = BeginPaint(button, &paint);
            draw_button(button, dc, look);
            EndPaint(button, &paint);
            return 0;
        }
        case WM_NCDESTROY:
            RemoveWindowSubclass(button, button_proc, id);
            break;
        case BM_SETSTATE: /* Windows paints some changes at once and not in WM_PAINT */
        case BM_SETCHECK:
        case BM_SETSTYLE:
        case WM_SETTEXT:
        case WM_ENABLE:
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_UPDATEUISTATE:
        case WM_LBUTTONUP:
        case WM_MOUSELEAVE: {
            const LRESULT result = DefSubclassProc(button, message, wparam, lparam);
            RedrawWindow(button, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
            return result;
        }
    }
    return DefSubclassProc(button, message, wparam, lparam);
}

void theme_button(HWND button, bool main, ThemeColour behind) {
    if (!plain()) SetWindowSubclass(button, button_proc, 1, (DWORD_PTR)behind | (main ? MAIN : 0));
}

HICON theme_icon(int size) { return LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(1), IMAGE_ICON, size, size, 0); }

LRESULT theme_label(HDC dc, ThemeColour text, ThemeColour behind) {
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, theme_colour(text));
    return (LRESULT)theme_brush(behind);
}
