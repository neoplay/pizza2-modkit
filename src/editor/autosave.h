/* Protects changes that were not saved yet: levels\backup\<id>\unsaved\ exists while there are some. If the editor finds it
   when opening the level, the last run did not end normally. */
#ifndef AUTOSAVE_H
#define AUTOSAVE_H

#include "document.h"

/* Writes the document if it changed since the last time. False if that failed. */
bool autosave_write(const Document* document, const Assets* assets, const wchar_t* kit_dir);

/* The changes were saved or given up. */
void autosave_remove(const wchar_t* kit_dir, const char* id);

/* Is there something left, and when was it written? */
bool autosave_found(const wchar_t* kit_dir, const char* id, SYSTEMTIME* written);

/* Puts it into the opened document, which then counts as changed. Leaves the document as it is on failure. */
bool autosave_recover(Document* document, const Assets* assets, const wchar_t* kit_dir);

#endif
