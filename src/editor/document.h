/* The level being edited: levels\<id>.txt with its map levels\<id>.iso and, optionally, a ground picture of its own,
   levels\<id>.tga. What is missing comes from the base city. */
#ifndef DOCUMENT_H
#define DOCUMENT_H

#include "assets.h"
#include "map.h"

#define TITLE_SIZE 64

typedef struct {
    int cell;
    Tile before, after;
} Change;

typedef struct {
    Change* changes;
    int count;
} Step; /* what one undo takes back */

typedef struct {
    char id[4], base[4];
    char title[TITLE_SIZE]; /* UTF-8 */
    Map map;
    Step* history;
    int history_count, history_position;
    int saved_position; /* -1 if the saved state cannot be reached any more */
} Document;

/* Writes the description of a new level, a copy of the base city's. */
bool document_create(const wchar_t* kit_dir, const wchar_t* game_dir, const char* base, const char* id, const char* title);

bool document_open(Document* document, Assets* assets, const wchar_t* kit_dir, const wchar_t* game_dir, const char* id,
                   uint32_t* ground);
bool document_save(Document* document, const Assets* assets, const wchar_t* kit_dir);
void document_close(Document* document);
bool document_changed(const Document* document);

/* Applies changes as one step. `changes` needs cell and after; no change at all is not recorded. */
void document_apply(Document* document, Change* changes, int count);

/* Return the step that was taken back or repeated, or NULL. */
const Step* document_undo(Document* document);
const Step* document_redo(Document* document);

#endif
