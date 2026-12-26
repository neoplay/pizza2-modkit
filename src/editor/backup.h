/* Earlier versions of a level: levels\backup\<id>\<date and time>\, each with all files of the level. */
#ifndef BACKUP_H
#define BACKUP_H

#include "../common.h"

enum { STAMP_SIZE = 20, MAX_BACKUPS = 400 }; /* "2026-12-26 21.40.15" */

/* Copies the files of the level as they are now, unless the newest version is the same, and removes versions that are not
   kept any longer. False if the copy could not be made. */
bool backup_create(const wchar_t* kit_dir, const char* id);

/* The same, but asks the user whether to go on if it fails. */
bool backup_before_saving(HWND owner, const wchar_t* kit_dir, const char* id);

/* Newest first. Returns the number. */
int backup_list(const wchar_t* kit_dir, const char* id, wchar_t stamps[MAX_BACKUPS][STAMP_SIZE]);
void backup_path(wchar_t* path, const wchar_t* kit_dir, const char* id, const wchar_t* stamp, const wchar_t* extension);

/* Makes this version the current one, after copying the current one. */
bool backup_restore(const wchar_t* kit_dir, const char* id, const wchar_t* stamp);

/* Is there anything of a level with this id, which may not exist any more? */
bool backup_exists(const wchar_t* kit_dir, const char* id);

/* The newest ones are kept, and the last one of each day for two weeks. `stamps` as from backup_list. */
bool backup_is_kept(wchar_t stamps[][STAMP_SIZE], int index, const SYSTEMTIME* now);

/* Creates levels\backup\<id>\<name>. */
bool backup_make_folder(const wchar_t* kit_dir, const char* id, const wchar_t* name);

#endif
