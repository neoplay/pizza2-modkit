/* modkit_speed.dll: loaded by the patched game. Keys 1 to 4 let the game run 1, 2, 4 or 8 times as fast.

   Four things drive the game, and all of them have to change together:
   - the clock: a thread that waits 3125 ms for every five minutes of the game;
   - the citizens: a timer that lets a fifth of them decide what to do every 200 ms;
   - the computer opponents: a thread that lets one of six players think every 100 ms;
   - movement and animation, which ask for the time whenever they are drawn. They get a clock that runs faster, and never
     jumps when the speed changes. Everything else, such as the mouse and sounds, keeps the real time.

   The idea comes from pc2fix by mallgrab, https://github.com/mallgrab/pc2fix. */
#include <windows.h>

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/* Addresses in pizza2.exe, see docs/reverse-engineering.md. */
#define IMPORT_TIME 0x55d2a0u /* timeGetTime */
#define GAME_OBJECT 0x580f08u
#define CITIZEN_TICK 0x421330u /* function of the timer */
#define KEY_HOOK 0x474477u     /* end of sub_474430(key): neither a text field nor a shortcut wanted the key */

enum { GAME_CLOCK = 0x94, CLOCK_STEP = 0x14, GAME_TIMERS = 0x2d1c, FIRST_TIMER = 0xc, GUI_FOCUS = 0x230 };
enum { CLOCK_MS = 3125, CITIZEN_MS = 200, OPPONENT_MS = 100 };

typedef struct Timer {
    uint32_t function, argument;
    int32_t interval, remaining;
    uint32_t id;
    struct Timer* next;
} Timer;

static CRITICAL_SECTION lock;
static DWORD real_start, game_start; /* when the speed changed last: real time, and that of movement */
static int speed = 1;

static DWORD real_time(void) { return (*(DWORD(WINAPI**)(void))IMPORT_TIME)(); }

static DWORD WINAPI movement_time(void) {
    EnterCriticalSection(&lock);
    const DWORD time = game_start + (real_time() - real_start) * (DWORD)speed;
    LeaveCriticalSection(&lock);
    return time;
}

/* The opponents' thread has its 100 ms as constants in the code. */
static void set_opponents(int factor) {
    static const uint32_t constants[] = {0x431ca4, 0x431cb1, 0x431cb5};
    for (size_t i = 0; i < sizeof constants / sizeof *constants; i++)
        *(volatile uint8_t*)constants[i] = (uint8_t)(OPPONENT_MS / factor);
    FlushInstructionCache(GetCurrentProcess(), (void*)constants[0], constants[2] - constants[0] + 1);
}

static void set_speed(int factor) {
    if (factor == speed) return;
    const DWORD now = movement_time();
    EnterCriticalSection(&lock);
    game_start = now;
    real_start = real_time();
    speed = factor;
    LeaveCriticalSection(&lock);
    set_opponents(factor);
}

/* Runs in the thread of the timers, which locks their list. */
static void adjust_timers(void) {
    static int32_t written = CLOCK_MS;
    const uint32_t game = *(const uint32_t*)GAME_OBJECT;
    const uint32_t clock = game ? *(const uint32_t*)(game + GAME_CLOCK) : 0;
    if (!clock) return;
    volatile int32_t* step = (volatile int32_t*)(clock + CLOCK_STEP);
    if (*step != written) set_speed(1); /* the game has set it: another one was started or loaded */
    *step = written = CLOCK_MS / speed;
    for (Timer* timer = *(Timer**)(game + GAME_TIMERS + FIRST_TIMER); timer; timer = timer->next) {
        if (timer->function != CITIZEN_TICK) continue;
        timer->interval = CITIZEN_MS / speed;
        if (timer->remaining > timer->interval) timer->remaining = timer->interval;
    }
}

/* Called once for each picture of the city. */
static DWORD WINAPI drawing_time(void) {
    adjust_timers();
    return movement_time();
}

static void __cdecl key_pressed(const uint8_t* gui, int key) {
    if (*(const uint32_t*)(gui + GUI_FOCUS)) return; /* somebody is typing */
    if (key >= '1' && key <= '4') set_speed(1 << (key - '1'));
}

/* ebx = GUI, ebp = key; replaces mov eax, [ebx+8304h] */
__attribute__((naked)) static void key_hook(void) {
    __asm__(
        "pushal\n\t"
        "pushl %%ebp\n\t"
        "pushl %%ebx\n\t"
        "call %P0\n\t"
        "addl $8, %%esp\n\t"
        "popal\n\t"
        "movl 0x8304(%%ebx), %%eax\n\t"
        "ret"
        :
        : "i"(key_pressed));
}

static DWORD(WINAPI* const movement_time_pointer)(void) = movement_time;
static DWORD(WINAPI* const drawing_time_pointer)(void) = drawing_time;

/* Calls of timeGetTime for movement and animation. */
static const uint32_t MOVEMENT_CALLS[] = {0x41062b, 0x44b54a, 0x44b697, 0x44b755, 0x463dab, 0x463e1b};
#define DRAWING_CALL 0x548e81u

static bool holds(uint32_t address, const char* bytes, size_t size) {
    return memcmp((const void*)address, bytes, size) == 0;
}

static bool is_time_call(uint32_t address) { return holds(address, "\xff\x15\xa0\xd2\x55\x00", 6); }

static bool is_expected_program(void) {
    for (size_t i = 0; i < sizeof MOVEMENT_CALLS / sizeof *MOVEMENT_CALLS; i++)
        if (!is_time_call(MOVEMENT_CALLS[i])) return false;
    return is_time_call(DRAWING_CALL) && holds(KEY_HOOK, "\x8b\x83\x04\x83\x00\x00", 6) &&
           holds(0x431ca2, "\x83\xc7\x64", 3) && holds(0x431caf, "\x83\xf8\x64", 3) &&
           holds(0x431cb4, "\xb8\x64\x00\x00\x00", 5);
}

static void install(void) {
    enum { CODE = 0x401000, CODE_SIZE = 0x15b000 };
    DWORD protection;
    if (IsBadReadPtr((const void*)CODE, CODE_SIZE) || !is_expected_program() ||
        !VirtualProtect((void*)CODE, CODE_SIZE, PAGE_EXECUTE_READWRITE, &protection))
        return;
    InitializeCriticalSection(&lock);
    real_start = game_start = real_time();
    for (size_t i = 0; i < sizeof MOVEMENT_CALLS / sizeof *MOVEMENT_CALLS; i++)
        *(uint32_t*)(MOVEMENT_CALLS[i] + 2) = (uint32_t)&movement_time_pointer;
    *(uint32_t*)(DRAWING_CALL + 2) = (uint32_t)&drawing_time_pointer;
    *(uint8_t*)KEY_HOOK = 0xe8; /* call key_hook; nop */
    *(uint32_t*)(KEY_HOOK + 1) = (uint32_t)key_hook - (KEY_HOOK + 5);
    *(uint8_t*)(KEY_HOOK + 5) = 0x90;
    FlushInstructionCache(GetCurrentProcess(), (void*)CODE, CODE_SIZE);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        install();
    }
    return TRUE;
}
