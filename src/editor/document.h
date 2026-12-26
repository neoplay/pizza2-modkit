/* The level being edited: levels\<id>.txt with its map levels\<id>.iso and, optionally, a ground picture of its own,
   levels\<id>.tga, with a list of its surfaces, levels\<id>.sfc. levels\<id>.spr is the small map. What is missing comes
   from the base city. */
#ifndef DOCUMENT_H
#define DOCUMENT_H

#include "assets.h"
#include "ground.h"
#include "map.h"

#define TITLE_SIZE 64

typedef struct {
    int cell;
    Tile before, after;
} Change;

typedef struct {
    Change* changes;
    int count;
    int kind;        /* of the network that the step changed, or -1 */
    Network network; /* its other state: the one before the step, or after it once it was taken back */
    GroundChange ground;
} Step; /* what one undo takes back */

typedef struct {
    char id[4], base[4];
    char title[TITLE_SIZE]; /* UTF-8 */
    Map map;
    uint32_t* ground;  /* the picture, belongs to the scene */
    uint8_t* surfaces; /* one Surface per cell, or NULL until document_find_surfaces */
    bool own_ground;   /* the level does not use the picture of the base city any more */
    Step* history;
    int history_count, history_position;
    int saved_position; /* -1 if the saved state cannot be reached any more */
} Document;

/* Writes the description of a new level, a copy of the base city's. */
bool document_create(const wchar_t* kit_dir, const wchar_t* game_dir, const char* base, const char* id, const char* title);

bool document_open(Document* document, Assets* assets, const wchar_t* kit_dir, const wchar_t* game_dir, const char* id,
                   uint32_t* ground);
/* `preview` is the small map for the game. */
bool document_save(Document* document, const Assets* assets, const wchar_t* kit_dir, const Buffer* preview);
void document_close(Document* document);
bool document_changed(const Document* document);

/* Puts another map, which now belongs to the document, and ground (NULL: stays) in the place of the present ones. This
   cannot be taken back, and the document counts as changed. */
void document_replace(Document* document, Map map, const uint32_t* ground);

/* Reads the list of surfaces if there is a valid one. */
void document_load_surfaces(Document* document, const wchar_t* path);

/* Applies changes as one step. `changes` needs cell and after; no change at all is not recorded. */
void document_apply(Document* document, Change* changes, int count);

/* Takes away all objects, crossings, footpaths and lanes. This cannot be undone. */
void document_clear(Document* document);

/* Replaces a network as one step and takes over its memory. */
void document_apply_network(Document* document, int kind, Network network);

/* Fills `surfaces`. `source` is the base city. */
void document_find_surfaces(Document* document, const GroundSource* source);

/* Records a change of the ground, which was made already, together with changes of tiles. Takes over its memory. */
void document_apply_ground(Document* document, GroundChange ground, Change* changes, int count);

/* Return the step that was taken back or repeated, or NULL. */
const Step* document_undo(Document* document);
const Step* document_redo(Document* document);

#endif
