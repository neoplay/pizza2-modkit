/* Names of the citizens: levels\<id>.nam, a UTF-8 version of the game's daten\names_<id>.txt. */
#ifndef PEOPLE_H
#define PEOPLE_H

#include "../common.h"

typedef enum { FEMALE_NAMES, MALE_NAMES, FAMILY_NAMES, NAME_LISTS } NameList;
enum { LONGEST_NAME = 7 /* as in all original cities; the game stores 15 letters, but may not have room to show them */ };

typedef struct {
    wchar_t* lists[NAME_LISTS]; /* one name per line, CRLF */
} People;

/* The names of the level: its own ones, or those of the base city. */
bool people_read(const wchar_t* kit_dir, const wchar_t* game_dir, const char* id, const char* base, People* people);
bool people_read_city(const wchar_t* game_dir, const char* base, People* people);
void people_free(People* people);

typedef enum { NAMES_GOOD, NAMES_EMPTY, NAME_TOO_LONG, NAME_BAD_LETTER } NamesProblem;

/* Finds the first name that the game cannot use; `start` and `length` tell where it is. */
NamesProblem people_check(const wchar_t* list, int* start, int* length);
int people_count(const wchar_t* list);

/* Without file if they are the same as those of the base city. */
bool people_save(const wchar_t* kit_dir, const char* id, const People* people, const People* city);

#endif
