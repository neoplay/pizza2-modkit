/* Level descriptions: levels\\<id>.txt in the mod-kit, a UTF-8 version of the game's daten\\<id>.ini. */
#ifndef LEVEL_H
#define LEVEL_H

#include "common.h"

#define CODEPAGE_GAME 1252
enum { CITY_COUNT = 10 };
extern const char* const CITIES[CITY_COUNT]; /* ids in the order of the game */

bool is_original_city(const char* id);

/* Reads the quoted value of a line such as: NAME "Berlin" */
bool level_read_field(const char* text, const char* key, char* out, size_t capacity);

/* Reads the city id of the "// BASE ber" line. */
bool level_read_base(const char* text, char base[4]);

/* Adds the number of the base city to the encoded description, for the sounds. See use_sounds_of_base_city in patch.c. */
enum { LEVEL_BASE_MARK = 100 };
void level_mark_base(Buffer* description, const char* base);

/* Converts UTF-8 to the game's code page with CRLF line ends. */
bool level_encode(const char* text, int size, Buffer* out);

#endif
