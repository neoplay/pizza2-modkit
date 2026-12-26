/* Pictures and names from the user's copy of the game. */
#ifndef ASSETS_H
#define ASSETS_H

#include "../pak.h"
#include "map.h"

/* Ground an object stands on, in cells. 0, 0 is the middle of its cell; a whole cell reaches from -0.5 to 0.5. */
typedef struct {
    double column_min, row_min, column_max, row_max;
} Footprint;

/* Pixels are 0xffRRGGBB, or 0 where transparent. */
typedef struct {
    int width, height;
    int x, y; /* position in the canvas */
    int canvas_width, canvas_height;
    uint32_t* pixels;
    Footprint footprint;
} Sprite;

typedef struct {
    Pak archive; /* iso.pak */
    ObjectNames objects;
    Sprite* sprites; /* loaded on demand, one per object */
    bool* loaded;
    Sprite* pictures; /* of whole buildings, made on demand */
} Assets;

enum { GROUND_WIDTH = 4096, GROUND_HEIGHT = 2048 };

bool assets_open(Assets* assets, const wchar_t* game_dir);
void assets_close(Assets* assets);

typedef enum { CLASS_BUILDING, CLASS_PLANT, CLASS_OTHER } ObjectClass;
ObjectClass assets_class(const Assets* assets, int object);

/* False for what does not belong on a city map: furniture, and what the game puts there itself, such as building sites and
   the roofs of the players' buildings. */
bool assets_placeable(const Assets* assets, int object);

/* The landmarks of the cities. Other objects that start with S_ are signs. */
bool is_sight(int object);

/* NULL if the object has no picture. */
const Sprite* assets_sprite(Assets* assets, int object);

/* The whole building if it consists of several objects, else like assets_sprite. Only size and pixels are filled in. */
const Sprite* assets_picture(Assets* assets, int object);

/* Fills GROUND_WIDTH * GROUND_HEIGHT pixels from a ground picture (8-bit TGA). */
bool ground_decode(const Buffer* file, uint32_t* pixels);

/* The same object facing another way: the digit at the end of the name is the direction. Returns `object` if there is none.
 */
int assets_rotated(const Assets* assets, int object);

#endif
