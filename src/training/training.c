/* modkit_training.dll: loaded by the patched game. On the page for the staff of a restaurant, K (Kur), T (Tempo) and F
   (Fach) train everybody there at once, after a question with the price.

   The rules are those of the buttons of the page: headquarters of level 2, the same prices, vouchers and surcharges, no
   second training while one is running, and no professional training for errand boys. In addition, nobody trains beyond 100
   %.

   The idea comes from PizzaConn2-MOD, https://github.com/Spielhecksler/pc2-train-mod. */
#include <windows.h>

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../messages.h"

#define THISCALL __attribute__((thiscall))

/* Addresses in pizza2.exe, see docs/reverse-engineering.md. */
#define GAME (*(uint8_t**)0x580f08)
#define PAGE_COMPANY (*(uint8_t**)0x58673c)
#define PAGE_BRANCH (*(const int32_t*)0x570104)   /* its id in the list of the company */
#define PAGE_EMPLOYEE (*(const int32_t*)0x570108) /* position in the list of the branch */
#define TEXT_CONFIRM (*(const char**)0x583258)    /* titles of the game's windows */
#define TEXT_NOTICE (*(const char**)0x58380c)
#define TEXT_CURE_BUTTON (*(const char**)0x58312c) /* "Kur %d $" */
#define PAGE_HANDLER_ARGUMENT 0x4e338bu            /* push 497bd0h, where the page is made */
#define KEY_EVENT_CALL 0x47448au                   /* call 475800h in sub_474430(key): nobody else wanted the key */

enum { GAME_CITIES = 4, GAME_PLAYER = 0x224, GAME_PAGE = 0x264, GAME_QUESTION = 0x268 };
enum { CITY_HEADQUARTERS = 0xc20, COMPANY_NUMBER = 0x48, COMPANY_MONEY = 0x108, COMPANY_BRANCHES = 0x148 };
enum { BRANCH_OWNER = 0x30, BRANCH_CITY = 0x34, BRANCH_STAFF = 0x1500, BRANCH_STAFF_COUNT = 0x1514 };
enum { PERSON_SKILL_LEFT = 0x14, PERSON_SPEED_LEFT = 0x18, PERSON_CURE_LEFT = 0x20, PERSON_JOB = 0x824, ERRAND_BOY = 3 };
enum { GUI_FOCUS = 0x230, PAGE_HANDLER = 0x48, CURE_BUTTON = 0x485 };
enum { EVENT_MESSAGE = 0x23, COST_TRAINING = 0xb, MAX_STAFF = 128, MAX_RATING = 100, NEEDED_HEADQUARTERS = 2 };
enum { MESSAGE_ASK = 0x7d0a0000, MESSAGE_START = 0x7d0a0010, MESSAGE_IGNORED = -99921 /* what the game uses for notices */ };

typedef void(__cdecl* PageHandler)(uint8_t* page, int id, int event, int value);
typedef void* THISCALL (*Lookup)(const void* map, int key, int* found);
typedef int THISCALL (*Rating)(const uint8_t* person);
typedef int THISCALL (*Price)(const uint8_t* person, int training);
typedef void THISCALL (*Train)(uint8_t* person, int training);
typedef bool THISCALL (*Pay)(uint8_t* branch, int category, float amount, char deduct, int statistics);
typedef uint8_t* THISCALL (*CompanyOf)(const uint8_t* game, int number);
typedef void THISCALL (*Ask)(uint8_t* game, int id, const char* title, const char* text, int no_id, int, int, char);
typedef void THISCALL (*Notify)(uint8_t* game, int id, const char* title, const char* text, int);
typedef void THISCALL (*Post)(uint8_t* page, int id, int event, int value);
typedef void THISCALL (*SetText)(uint8_t* page, int gadget, const char* text);
typedef void(__cdecl* ShowEmployee)(uint8_t* page, uint8_t* company, int branch, int, int employee);

static const PageHandler page_handler = (PageHandler)0x497bd0;
static const Lookup lookup = (Lookup)0x401570;
static const Price price_of = (Price)0x4113a0;
static const Train train = (Train)0x411410;
static const Pay pay = (Pay)0x4059c0;
static const CompanyOf company_of = (CompanyOf)0x428db0;
static const Ask ask = (Ask)0x422e00;
static const Notify notify = (Notify)0x422d30;
static const Post post = (Post)0x47fe00;
static const SetText set_text = (SetText)0x47f470;
static const ShowEmployee show_employee = (ShowEmployee)0x4c81d0;

typedef struct {
    char key;
    int training; /* number in the game */
    Rating rating;
    int vouchers, surcharges; /* how many are left, in the prizes and punishments of the player */
    const char *question, *partial_question, *nobody;
} Kind;

static const Kind KINDS[] = {
    {'k', 2, (Rating)0x411050, 0xe0, 0x1c4, TRAINING_CURE, TRAINING_CURE_PARTIAL, TRAINING_CURE_NOBODY},
    {'t', 3, (Rating)0x411030, 0xdc, 0x1c0, TRAINING_SPEED, TRAINING_SPEED_PARTIAL, TRAINING_SPEED_NOBODY},
    {'f', 0, (Rating)0x411000, 0xdc, 0x1c0, TRAINING_SKILL, TRAINING_SKILL_PARTIAL, TRAINING_SKILL_NOBODY},
};
enum { KIND_COUNT = sizeof KINDS / sizeof *KINDS };

static int32_t read_int(const uint8_t* object, int offset) { return *(const int32_t*)(object + offset); }

static bool can_train(const uint8_t* person, const Kind* kind) {
    if (kind->rating(person) >= MAX_RATING) return false;
    if (kind->training == 2)
        return read_int(person, PERSON_CURE_LEFT) <= 0 && !read_int(person, PERSON_SKILL_LEFT) &&
               !read_int(person, PERSON_SPEED_LEFT);
    return !read_int(person, PERSON_SKILL_LEFT) && !read_int(person, PERSON_SPEED_LEFT) &&
           (kind->training != 0 || person[PERSON_JOB] != ERRAND_BOY);
}

/* Those who can be trained, the weakest first. */
static int find_staff(const uint8_t* branch, const Kind* kind, uint8_t** staff) {
    int count = 0;
    const int all = read_int(branch, BRANCH_STAFF_COUNT);
    for (int i = 0; i < all && count < MAX_STAFF; i++) {
        uint8_t** entry = lookup(branch + BRANCH_STAFF, i, NULL);
        if (!entry || !*entry || !can_train(*entry, kind)) continue;
        int place = count++;
        for (; place > 0 && kind->rating(staff[place - 1]) > kind->rating(*entry); place--) staff[place] = staff[place - 1];
        staff[place] = *entry;
    }
    return count;
}

/* The branch of the page, or null. */
static uint8_t* shown_branch(void) {
    uint8_t* company = PAGE_COMPANY;
    return company ? lookup(company + COMPANY_BRANCHES, PAGE_BRANCH, NULL) : NULL;
}

static bool headquarters_allow_training(const uint8_t* branch) {
    const uint8_t* city = lookup(GAME + GAME_CITIES, read_int(branch, BRANCH_CITY), NULL);
    return city && read_int(city, CITY_HEADQUARTERS + 4 * read_int(PAGE_COMPANY, COMPANY_NUMBER)) >= NEEDED_HEADQUARTERS;
}

/* Prizes and punishments change the price of the next trainings. */
static int adjusted_price(int price, int vouchers, int surcharges) {
    return vouchers > 0 ? 0 : surcharges > 0 ? price * 15 / 10 : price;
}

static int32_t* effects(int offset) {
    uint8_t* player = *(uint8_t**)(GAME + GAME_PLAYER);
    return (int32_t*)(*(uint8_t**)(player + 0xa8) + offset);
}

/* 12345 becomes 12.345, as in the texts of the game. */
static void format_money(int value, char* out, size_t size) {
    if (value < 1000)
        snprintf(out, size, "%d", value);
    else if (value < 1000000)
        snprintf(out, size, "%d.%03d", value / 1000, value % 1000);
    else
        snprintf(out, size, "%d.%03d.%03d", value / 1000000, value / 1000 % 1000, value % 1000);
}

static void show_notice(const char* text) { notify(GAME, MESSAGE_IGNORED, TEXT_NOTICE, text, 0); }

static void ask_for_training(int number) {
    const Kind* kind = &KINDS[number];
    uint8_t *branch = shown_branch(), *staff[MAX_STAFF];
    if (!branch) return;
    if (!headquarters_allow_training(branch)) {
        show_notice(TRAINING_HEADQUARTERS);
        return;
    }
    const int wanting = find_staff(branch, kind, staff);
    if (!wanting) {
        show_notice(read_int(branch, BRANCH_STAFF_COUNT) ? kind->nobody : TRAINING_NO_STAFF);
        return;
    }
    const uint8_t* company = company_of(GAME, read_int(branch, BRANCH_OWNER));
    const double money = company ? *(const double*)(company + COMPANY_MONEY) : 0;
    int count = 0, sum = 0, vouchers = *effects(kind->vouchers), surcharges = *effects(kind->surcharges);
    for (; count < wanting; count++) {
        const int price = adjusted_price(price_of(staff[count], kind->training), vouchers, surcharges);
        if (sum + price > money) break;
        sum += price;
        if (vouchers > 0)
            vouchers--;
        else if (surcharges > 0)
            surcharges--;
    }
    if (!count) {
        show_notice(TRAINING_NO_MONEY);
        return;
    }
    char text[200], amount[20];
    format_money(sum, amount, sizeof amount);
    if (count == wanting)
        snprintf(text, sizeof text, kind->question, count, amount);
    else
        snprintf(text, sizeof text, kind->partial_question, count, wanting, amount);
    ask(GAME, MESSAGE_START + number, TEXT_CONFIRM, text, -1, 0, -1, 0);
}

/* The game went on during the question, so everything is looked up again. */
static void start_training(uint8_t* page, int number) {
    const Kind* kind = &KINDS[number];
    uint8_t *branch = shown_branch(), *staff[MAX_STAFF];
    if (!branch || !headquarters_allow_training(branch)) return;
    const int count = find_staff(branch, kind, staff);
    int32_t *vouchers = effects(kind->vouchers), *surcharges = effects(kind->surcharges);
    for (int i = 0; i < count; i++) {
        const int price = adjusted_price(price_of(staff[i], kind->training), *vouchers, *surcharges);
        if (!pay(branch, COST_TRAINING, (float)price, 1, -1)) break;
        train(staff[i], kind->training);
        if (*vouchers > 0)
            --*vouchers;
        else if (*surcharges > 0)
            --*surcharges;
    }
    if (PAGE_EMPLOYEE >= 0) show_employee(page, PAGE_COMPANY, PAGE_BRANCH, 0, PAGE_EMPLOYEE);
    if (kind->training == 2) {
        char text[60];
        snprintf(text, sizeof text, TEXT_CURE_BUTTON, adjusted_price(500, *vouchers, *surcharges));
        set_text(page, CURE_BUTTON, text);
    }
}

/* Gets the events of the page instead of its own function. */
static void __cdecl handle_page(uint8_t* page, int id, int event, int value) {
    if (event == EVENT_MESSAGE && id >= MESSAGE_ASK && id < MESSAGE_ASK + KIND_COUNT)
        ask_for_training(id - MESSAGE_ASK);
    else if (event == EVENT_MESSAGE && id >= MESSAGE_START && id < MESSAGE_START + KIND_COUNT)
        start_training(page, id - MESSAGE_START);
    else
        page_handler(page, id, event, value);
}

/* Keys arrive in the thread of the window. The page gets them as an event, like everything else that happens to it. */
static void __cdecl key_pressed(const uint8_t* gui, int key) {
    const uint8_t* game = GAME;
    if (!game || read_int(gui, GUI_FOCUS) || read_int(game, GAME_QUESTION)) return;
    uint8_t* page = *(uint8_t* const*)(game + GAME_PAGE);
    if (!page || *(const PageHandler*)(page + PAGE_HANDLER) != handle_page) return;
    for (int i = 0; i < KIND_COUNT; i++)
        if ((key | 0x20) == KINDS[i].key) post(page, MESSAGE_ASK + i, EVENT_MESSAGE, 1);
}

/* ebx = GUI, ebp = key; called instead of sub_475800, which gets the key afterwards */
__attribute__((naked)) static void key_hook(void) {
    __asm__(
        "pushal\n\t"
        "pushl %%ebp\n\t"
        "pushl %%ebx\n\t"
        "call %P0\n\t"
        "addl $8, %%esp\n\t"
        "popal\n\t"
        "pushl $0x475800\n\t"
        "ret"
        :
        : "i"(key_pressed));
}

static bool write_code(uint32_t address, const char* expected, uint32_t value) {
    enum { SIZE = 5 }; /* one byte for the instruction, then a number */
    DWORD protection;
    if (memcmp((const void*)address, expected, SIZE) != 0 ||
        !VirtualProtect((void*)address, SIZE, PAGE_EXECUTE_READWRITE, &protection))
        return false;
    memcpy((void*)(address + 1), &value, sizeof value);
    VirtualProtect((void*)address, SIZE, protection, &protection);
    FlushInstructionCache(GetCurrentProcess(), (void*)address, SIZE);
    return true;
}

static void install(void) {
    if (IsBadReadPtr((const void*)0x401000, 0x15b000)) return;
    /* Without the page's events, the keys do nothing. */
    if (write_code(PAGE_HANDLER_ARGUMENT, "\x68\xd0\x7b\x49\x00", (uint32_t)handle_page))
        write_code(KEY_EVENT_CALL, "\xe8\x71\x13\x00\x00", (uint32_t)key_hook - (KEY_EVENT_CALL + 5));
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        install();
    }
    return TRUE;
}
