#include "report.h"

#include <commctrl.h>
#include <stdlib.h>
#include <string.h>

#include "../messages.h"
#include "../theme.h"

typedef enum { GOOD, REMARK, LACK, SEVERE, HEADING } Rating;

/* What a row is about, for the double click. */
typedef struct {
    int subject, value; /* REPORT_KIND, REPORT_PROBLEM or -1 */
    Rating rating;
} Row;

enum { MAX_ROWS = 80, COLUMN_WHAT = 0, COLUMN_COUNT, COLUMN_USUAL, COLUMN_RATING, COLUMN_PURPOSE, COLUMNS };

static struct {
    HWND window, owner, list, summary, hint;
    HFONT font;
    int dpi;
    UsualRange usual;
    Row rows[MAX_ROWS];
    int row_count;
} report;

static const struct {
    const wchar_t *name, *purpose;
} TEXTS[MEASURE_COUNT] = {
    [KIND_HOME] = {ED_KIND_HOMES, ED_FOR_HOME},
    [KIND_HOTEL] = {ED_KIND_HOTEL, ED_FOR_HOTEL},
    [KIND_CITY_HALL] = {ED_KIND_CITY_HALL, ED_FOR_CITY_HALL},
    [KIND_PRISON] = {ED_KIND_PRISON, ED_FOR_PRISON},
    [KIND_STATION] = {ED_KIND_STATION, ED_FOR_STATION},
    [KIND_STADIUM] = {ED_KIND_STADIUM, ED_FOR_STADIUM},
    [KIND_SHOP] = {ED_KIND_SHOP, ED_FOR_SHOP},
    [KIND_SCHOOL] = {ED_KIND_SCHOOL, ED_FOR_SCHOOL},
    [KIND_UNIVERSITY] = {ED_KIND_UNIVERSITY, ED_FOR_UNIVERSITY},
    [KIND_OFFICE] = {ED_KIND_OFFICE, ED_FOR_OFFICE},
    [KIND_FACTORY] = {ED_KIND_FACTORY, ED_FOR_FACTORY},
    [KIND_BANK] = {ED_KIND_BANK, ED_FOR_BANK},
    [KIND_CINEMA] = {ED_KIND_CINEMA, ED_FOR_CINEMA},
    [KIND_PUB] = {ED_KIND_PUB, ED_FOR_PUB},
    [KIND_OPERA] = {ED_KIND_OPERA, ED_FOR_OPERA},
    [KIND_RESTAURANT] = {ED_KIND_RESTAURANT, ED_FOR_RESTAURANT},
    [KIND_SUPPLIER] = {ED_KIND_SUPPLIER, ED_FOR_SUPPLIER},
    [KIND_STOREHOUSE] = {ED_KIND_STOREHOUSE, ED_FOR_STOREHOUSE},
    [KIND_SIGHT] = {ED_KIND_SIGHT, ED_FOR_SIGHT},
    [KIND_CHURCH] = {ED_KIND_CHURCH, ED_FOR_CHURCH},
    [KIND_PARK] = {ED_KIND_PARK, ED_FOR_PARK},
    [KIND_PLAYGROUND] = {ED_KIND_PLAYGROUND, ED_FOR_PLAYGROUND},
    [KIND_SUBWAY] = {ED_KIND_SUBWAY, ED_FOR_SUBWAY},
    [MEASURE_ADVERTS] = {ED_MEASURE_ADVERTS, ED_FOR_ADVERTS},
    [MEASURE_DOCKS] = {ED_MEASURE_DOCKS, ED_FOR_DOCKS},
    [MEASURE_LANES] = {ED_MEASURE_LANES, ED_FOR_LANES},
    [MEASURE_FOOTPATHS] = {ED_MEASURE_FOOTPATHS, ED_FOR_FOOTPATHS},
    [MEASURE_CROSSINGS] = {ED_MEASURE_CROSSINGS, ED_FOR_CROSSINGS},
};

static int scaled(int value) { return MulDiv(value, report.dpi, 96); }

/* ---- rows ---- */

static void add_row(Row row, const wchar_t* const texts[COLUMNS]) {
    if (report.row_count == MAX_ROWS) return;
    LVITEMW item;
    memset(&item, 0, sizeof item);
    item.mask = LVIF_TEXT;
    item.iItem = report.row_count;
    for (int column = 0; column < COLUMNS; column++) {
        item.iSubItem = column;
        item.pszText = (wchar_t*)(texts[column] ? texts[column] : L"");
        SendMessageW(report.list, column == 0 ? LVM_INSERTITEMW : LVM_SETITEMW, 0, (LPARAM)&item);
    }
    report.rows[report.row_count++] = row;
}

static void add_heading(const wchar_t* text, const wchar_t* meaning) {
    add_row((Row){-1, 0, HEADING}, (const wchar_t* const[COLUMNS]){[COLUMN_WHAT] = text, [COLUMN_PURPOSE] = meaning});
}

/* Buildings and other things that are counted. */
static void add_measure(const int* values, int measure, bool required) {
    const int value = values[measure], lowest = report.usual.lowest[measure], highest = report.usual.highest[measure];
    const bool missing = value == 0 && lowest > 0;
    const Rating rating = missing && required                   ? SEVERE
                          : value < report.usual.least[measure] ? LACK
                          : value > report.usual.most[measure]  ? REMARK
                                                                : GOOD;
    const wchar_t* verdict = value < lowest || value > highest ? ED_RATING_FAIR : ED_RATING_GOOD;
    if (rating == SEVERE) verdict = ED_RATING_CRASH;
    if (rating == LACK) verdict = missing ? ED_RATING_MISSING : ED_RATING_FEW;
    if (rating == REMARK) verdict = ED_RATING_MANY;
    wchar_t count[20], usual[40];
    format_path(count, 20, L"%d", value);
    format_path(usual, 40, lowest == highest ? L"%d" : ED_REPORT_RANGE, lowest, highest);
    add_row((Row){measure < KIND_COUNT ? REPORT_KIND : -1, measure, rating},
            (const wchar_t* const[COLUMNS]){TEXTS[measure].name, count, usual, verdict, TEXTS[measure].purpose});
}

/* Problems of one kind that can occur in several places. All kinds are listed, so that one sees what was checked. */
static void add_problems(const Problem* problems, int count, ProblemKind kind, const wchar_t* name, const wchar_t* purpose) {
    int found = 0, first = -1;
    for (int i = 0; i < count; i++) {
        if (problems[i].kind != kind) continue;
        found += kind == PROBLEM_NO_CROSSING ? problems[i].value : 1;
        if (first < 0) first = i;
    }
    const bool severe = first >= 0 && problem_is_severe(&problems[first]);
    wchar_t text[20];
    format_path(text, 20, L"%d", found);
    add_row((Row){first < 0 ? -1 : REPORT_PROBLEM, first,
                  found == 0 ? GOOD
                  : severe   ? SEVERE
                             : LACK},
            (const wchar_t* const[COLUMNS]){name, text, L"0",
                                            found == 0 ? ED_RATING_GOOD
                                            : severe   ? ED_RATING_CRASH
                                                       : ED_RATING_CHECK,
                                            purpose});
}

static void add_car_places(const Problem* problems, int count) {
    int places = CARS_WANTED;
    for (int i = 0; i < count; i++)
        if (problems[i].kind == PROBLEM_FEW_LANES) places = problems[i].value;
    wchar_t text[20], wanted[20];
    format_path(text, 20, places < CARS_WANTED ? L"%d" : L"%d+", places);
    format_path(wanted, 20, L"%d", CARS_WANTED);
    add_row((Row){-1, 0, places < CARS_WANTED ? SEVERE : GOOD},
            (const wchar_t* const[COLUMNS]){ED_REPORT_CARS, text, wanted,
                                            places < CARS_WANTED ? ED_RATING_CRASH : ED_RATING_GOOD, ED_FOR_CARS});
}

void report_update(const Map* map, const Problem* problems, int problem_count) {
    if (!report.window) return;
    const int top = (int)SendMessageW(report.list, LVM_GETTOPINDEX, 0, 0);
    int values[MEASURE_COUNT], found[HEADING + 1] = {0};
    wchar_t text[200];
    SendMessageW(report.list, WM_SETREDRAW, FALSE, 0);
    SendMessageW(report.list, LVM_DELETEALLITEMS, 0, 0);
    report.row_count = 0;
    if (map) {
        measure_map(map, values);
        add_heading(ED_REPORT_REQUIRED, ED_REPORT_REQUIRED_MEANING);
        for (int kind = 0; kind < REQUIRED_KINDS; kind++) add_measure(values, kind, true);
        add_car_places(problems, problem_count);
        add_problems(problems, problem_count, PROBLEM_NO_FOOTPATH, ED_REPORT_NO_FOOTPATH, ED_FOR_NO_FOOTPATH);
        add_heading(ED_REPORT_OPTIONAL, ED_REPORT_OPTIONAL_MEANING);
        for (int kind = REQUIRED_KINDS; kind < KIND_COUNT; kind++) add_measure(values, kind, false);
        add_problems(problems, problem_count, PROBLEM_NO_CROSSING, ED_REPORT_NO_CROSSING, ED_FOR_NO_CROSSING);
        add_problems(problems, problem_count, PROBLEM_DEAD_END, ED_REPORT_DEAD_ENDS, ED_FOR_DEAD_ENDS);
        add_problems(problems, problem_count, PROBLEM_TRAP, ED_REPORT_TRAPS, ED_FOR_DEAD_ENDS);
        add_problems(problems, problem_count, PROBLEM_SEPARATE_PART, ED_REPORT_PARTS, ED_FOR_PARTS);
        add_heading(ED_REPORT_RECOMMENDED, ED_REPORT_RECOMMENDED_MEANING);
        for (int measure = KIND_COUNT; measure < MEASURE_COUNT; measure++) add_measure(values, measure, false);
        add_problems(problems, problem_count, PROBLEM_OVERLAP, ED_REPORT_OVERLAPS, ED_FOR_OVERLAPS);
    }
    for (int i = 0; i < report.row_count; i++) found[report.rows[i].rating]++;
    format_path(text, 200, ED_REPORT_SUMMARY, found[SEVERE], found[LACK], found[REMARK], found[GOOD]);
    SetWindowTextW(report.summary, map ? text : L"");
    SendMessageW(report.list, LVM_ENSUREVISIBLE, (WPARAM)max(0, report.row_count - 1), FALSE);
    SendMessageW(report.list, LVM_ENSUREVISIBLE, (WPARAM)top, FALSE); /* scrolls back up to where it was */
    SendMessageW(report.list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(report.list, NULL, TRUE);
}

/* ---- window ---- */

static void layout(void) {
    RECT client;
    GetClientRect(report.window, &client);
    const int gap = scaled(10), line = scaled(20);
    MoveWindow(report.summary, gap, gap, client.right - 2 * gap, line, TRUE);
    MoveWindow(report.list, gap, gap + line + gap / 2, client.right - 2 * gap,
               max(20, client.bottom - 3 * gap - 2 * line - gap / 2), TRUE);
    MoveWindow(report.hint, gap, client.bottom - gap - line, client.right - 2 * gap, line, TRUE);
    int used = GetSystemMetrics(SM_CXVSCROLL) + 6;
    for (int i = 0; i < COLUMN_PURPOSE; i++) used += (int)SendMessageW(report.list, LVM_GETCOLUMNWIDTH, (WPARAM)i, 0);
    SendMessageW(report.list, LVM_SETCOLUMNWIDTH, COLUMN_PURPOSE, max(scaled(100), client.right - 2 * gap - used));
}

static LRESULT draw(NMLVCUSTOMDRAW* info) {
    static const COLORREF colours[] = {
        [GOOD] = RGB(0, 120, 40), [REMARK] = RGB(40, 90, 170), [LACK] = RGB(190, 100, 0), [SEVERE] = RGB(200, 0, 0)};
    if (info->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
    const size_t row = info->nmcd.dwItemSpec;
    if (row >= (size_t)report.row_count) return CDRF_DODEFAULT;
    const Rating rating = report.rows[row].rating;
    if (info->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
        if (rating != HEADING) return CDRF_NOTIFYSUBITEMDRAW;
        info->clrTextBk = theme_colour(THEME_BACK);
        return CDRF_NEWFONT;
    }
    info->clrText = info->iSubItem == COLUMN_RATING ? colours[rating] : GetSysColor(COLOR_WINDOWTEXT);
    return CDRF_NEWFONT;
}

static LRESULT CALLBACK report_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_SIZE:
            if (report.list) layout();
            return 0;
        case WM_NOTIFY: {
            const NMHDR* header = (const NMHDR*)lparam;
            if (header->code == NM_CUSTOMDRAW && header->hwndFrom == report.list) return draw((NMLVCUSTOMDRAW*)lparam);
            if (header->code == NM_DBLCLK || header->code == NM_RETURN) {
                const int row = (int)SendMessageW(report.list, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED);
                if (row >= 0 && row < report.row_count && report.rows[row].subject >= 0)
                    SendMessageW(report.owner, WM_REPORT_SHOW, (WPARAM)report.rows[row].subject, report.rows[row].value);
            }
            return 0;
        }
        case WM_CTLCOLORSTATIC:
            return theme_label((HDC)wparam, THEME_TEXT, THEME_BACK);
        case WM_DESTROY:
            report.window = report.list = NULL;
            return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

static HWND add(const wchar_t* class_name, const wchar_t* text, DWORD style, DWORD extended) {
    HWND control = CreateWindowExW(extended, class_name, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, report.window,
                                   NULL, NULL, NULL);
    SendMessageW(control, WM_SETFONT, (WPARAM)report.font, TRUE);
    return control;
}

bool report_is_open(void) { return report.window != NULL; }
bool report_is_active(void) { return report.window && GetActiveWindow() == report.window; }

void report_open(HWND owner, HFONT font, int dpi, const UsualRange* usual) {
    static const struct {
        const wchar_t* title;
        int width, format;
    } columns[COLUMNS] = {{ED_COLUMN_WHAT, 200, LVCFMT_LEFT},
                          {ED_COLUMN_COUNT, 88, LVCFMT_RIGHT},
                          {ED_COLUMN_USUAL, 105, LVCFMT_RIGHT},
                          {ED_COLUMN_RATING, 130, LVCFMT_LEFT},
                          {ED_COLUMN_PURPOSE, 330, LVCFMT_LEFT}};
    static bool registered;
    if (report.window) {
        if (IsIconic(report.window)) ShowWindow(report.window, SW_RESTORE);
        SetForegroundWindow(report.window);
        return;
    }
    if (!registered) {
        WNDCLASSW info;
        memset(&info, 0, sizeof info);
        info.lpfnWndProc = report_proc;
        info.lpszClassName = L"Pizza2Report";
        info.hbrBackground = theme_brush(THEME_BACK);
        info.hIcon = theme_icon(GetSystemMetrics(SM_CXICON));
        info.hCursor = LoadCursor(NULL, IDC_ARROW);
        registered = RegisterClassW(&info) != 0;
    }
    memset(&report, 0, sizeof report);
    report.owner = owner;
    report.font = font;
    report.dpi = dpi;
    report.usual = *usual;
    RECT place;
    GetWindowRect(owner, &place);
    report.window =
        CreateWindowExW(0, L"Pizza2Report", ED_REPORT_TITLE, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, place.left + scaled(60),
                        place.top + scaled(30), scaled(920), scaled(760), owner, NULL, NULL, NULL);
    report.summary = add(L"STATIC", L"", SS_NOPREFIX, 0);
    report.hint = add(L"STATIC", ED_REPORT_HINT, SS_NOPREFIX, 0);
    HWND list = add(WC_LISTVIEWW, L"", WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOSORTHEADER,
                    WS_EX_CLIENTEDGE);
    SendMessageW(list, LVM_SETEXTENDEDLISTVIEWSTYLE, LVS_EX_FULLROWSELECT, LVS_EX_FULLROWSELECT);
    report.list = list;
    for (int i = 0; i < COLUMNS; i++) {
        LVCOLUMNW column;
        memset(&column, 0, sizeof column);
        column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
        column.fmt = columns[i].format;
        column.cx = scaled(columns[i].width);
        column.pszText = (wchar_t*)columns[i].title;
        SendMessageW(list, LVM_INSERTCOLUMNW, (WPARAM)i, (LPARAM)&column);
    }
    layout();
    ShowWindow(report.window, SW_SHOW);
}
