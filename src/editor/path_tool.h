/* Drawing and changing footpaths and car lanes with the mouse. The canvas passes its events on while the tool is active. */
#ifndef PATH_TOOL_H
#define PATH_TOOL_H

#include "document.h"

typedef struct {
    bool* selected; /* one per node of the edited network */
    int selected_count;
    int link_from, link_to; /* selected link, or -1 */
    int chain_cell;         /* where the next link starts, or -1 */
    int grabbed;            /* node being dragged */
} PathTool;

struct Canvas;

/* Forgets selection and chain. Needed whenever the edited network changes. */
void path_reset(struct Canvas* canvas);

void path_button_down(struct Canvas* canvas, bool add);
void path_button_up(struct Canvas* canvas); /* after a click or drag that began with path_button_down */
void path_cancel(struct Canvas* canvas);    /* ends the chain, or else drops the selection */
void path_delete(struct Canvas* canvas);
void path_reverse(struct Canvas* canvas); /* selected lanes */
void path_select_cell(struct Canvas* canvas, int cell);
void path_draw(const struct Canvas* canvas, HDC dc);

#endif
