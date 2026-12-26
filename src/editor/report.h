/* Window with the extended check: everything that matters for playing, compared to the original cities. */
#ifndef REPORT_H
#define REPORT_H

#include "measures.h"

/* Sent to the owner on a double click. wparam: REPORT_KIND or REPORT_PROBLEM, lparam: BuildingKind or index of the problem.
 */
enum { WM_REPORT_SHOW = WM_APP + 1, REPORT_KIND = 0, REPORT_PROBLEM };

/* Opens the window, or brings it to the front. */
void report_open(HWND owner, HFONT font, int dpi, const UsualRange* usual);
bool report_is_open(void);
bool report_is_active(void); /* keys are meant for this window */

/* `map` is NULL while no level is open. The problems are those of check_map. */
void report_update(const Map* map, const Problem* problems, int problem_count);

#endif
