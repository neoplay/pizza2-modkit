/* modkit_crashlog.dll: loaded by the patched game. When the game crashes, it appends a report to modkit-crash.txt next to
   the executable. It also keeps the last messages of the game's own error log, which the release version discards.
   Runs in a process that is already broken: static buffers only, and every pointer is checked before it is read. */
#include <windows.h>

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <tlhelp32.h>

#ifndef MODKIT_VERSION
#define MODKIT_VERSION "unknown"
#endif

#define REPORT_NAME "modkit-crash.txt"
#define MAX_REPORT_FILE (512 * 1024) /* start over when it gets longer */

/* Addresses in pizza2.exe, see docs/reverse-engineering.md. */
#define GAME_IMAGE 0x400000u
#define GAME_LOG 0x482e80u  /* void log(const char* format, ...), empty in the release version */
#define GAME_DATA 0x55d000u /* constants and variables, where all message texts are */
#define GAME_DATA_END 0x58a000u
#define GAME_OBJECT 0x580f08u /* pointer to the game state */
#define GAME_VIEW 0x577180u   /* width and height of the city view */

enum { MESSAGES = 40, MESSAGE_LENGTH = 200, CALLS = 60, STACK_SCAN = 0x6000 };

static char messages[MESSAGES][MESSAGE_LENGTH];
static DWORD message_time[MESSAGES];
static LONG message_count;
static char report_path[MAX_PATH + 32];
static HANDLE report = INVALID_HANDLE_VALUE;
static LONG crashed;

/* ---- reading memory that may be gone ---- */

static bool readable(const void* address, size_t size) {
    const uint8_t* position = address;
    const uint8_t* end = position + size;
    if (end < position) return false;
    while (position < end) {
        MEMORY_BASIC_INFORMATION info;
        if (!VirtualQuery(position, &info, sizeof info) || info.State != MEM_COMMIT ||
            (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
            return false;
        position = (const uint8_t*)info.BaseAddress + info.RegionSize;
    }
    return true;
}

static uint32_t read_or(uint32_t address, uint32_t fallback) {
    return readable((const void*)address, 4) ? *(const uint32_t*)address : fallback;
}

/* ---- messages of the game ---- */

/* Formats like printf, but survives wrong arguments: some of the discarded calls were never tested. */
static void __cdecl keep_message(const char* format, ...) {
    char text[MESSAGE_LENGTH];
    int length = 0;
    va_list arguments;
    /* The linker merged other empty functions with this one, so some calls have nothing to do with messages. */
    if ((uint32_t)format < GAME_DATA || (uint32_t)format >= GAME_DATA_END || (uint8_t)*format < ' ') return;
    va_start(arguments, format);
    while (*format && length < MESSAGE_LENGTH - 1) {
        if (*format != '%') {
            char c = *format++;
            text[length++] = c == '\r' || c == '\n' ? ' ' : c;
            continue;
        }
        format++;
        while (*format && strchr("-+ #0123456789.lh", *format)) format++;
        const char type = *format ? *format++ : '%';
        char part[MESSAGE_LENGTH] = "%";
        if (type == 's') {
            const char* string = va_arg(arguments, const char*);
            if (string && !IsBadStringPtrA(string, 100))
                snprintf(part, sizeof part, "%.100s", string);
            else
                snprintf(part, sizeof part, "<%p>", (const void*)string);
        } else if (strchr("feg", type)) {
            snprintf(part, sizeof part, "%g", va_arg(arguments, double));
        } else if (type != '%') {
            const int value = va_arg(arguments, int);
            snprintf(part, sizeof part, type == 'd' || type == 'i' ? "%d" : type == 'u' ? "%u" : "0x%x", value);
        }
        for (const char* c = part; *c && length < MESSAGE_LENGTH - 1; c++) text[length++] = *c;
    }
    va_end(arguments);
    text[length] = 0;
    const LONG index = (InterlockedIncrement(&message_count) - 1) % MESSAGES;
    memcpy(messages[index], text, sizeof text);
    message_time[index] = GetTickCount();
}

/* The function is a single RET followed by padding. */
static void hook_game_log(void) {
    uint8_t* function = (uint8_t*)GAME_LOG;
    DWORD protection;
    if ((uint32_t)GetModuleHandleA(NULL) != GAME_IMAGE || !readable(function, 5)) return;
    if (memcmp(function, "\xc3\x90\x90\x90\x90", 5) != 0) return;
    if (!VirtualProtect(function, 5, PAGE_EXECUTE_READWRITE, &protection)) return;
    const uint32_t distance = (uint32_t)&keep_message - (GAME_LOG + 5);
    memcpy(function + 1, &distance, 4);
    function[0] = 0xe9;
    VirtualProtect(function, 5, protection, &protection);
    FlushInstructionCache(GetCurrentProcess(), function, 5);
}

/* ---- report ---- */

static void print(const char* format, ...) {
    static char text[1024];
    va_list arguments;
    va_start(arguments, format);
    int length = vsnprintf(text, sizeof text, format, arguments);
    va_end(arguments);
    if (length > (int)sizeof text - 1) length = (int)sizeof text - 1;
    DWORD written;
    if (length > 0) WriteFile(report, text, (DWORD)length, &written, NULL);
}

/* Prints an address in the game as such, others as module+offset. */
static void print_address(uint32_t address) {
    MEMORY_BASIC_INFORMATION info;
    char path[MAX_PATH];
    if (VirtualQuery((const void*)address, &info, sizeof info) && info.State == MEM_COMMIT && info.AllocationBase) {
        const uint32_t base = (uint32_t)info.AllocationBase;
        if (base != GAME_IMAGE && GetModuleFileNameA((HMODULE)base, path, sizeof path)) {
            const char* name = strrchr(path, '\\');
            print("%s+0x%x", name ? name + 1 : path, address - base);
            return;
        }
    }
    print("0x%08x", address);
}

static bool follows_call(uint32_t address) {
    MEMORY_BASIC_INFORMATION info;
    if (address < 0x10000 || !VirtualQuery((const void*)address, &info, sizeof info) || info.State != MEM_COMMIT ||
        !(info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) ||
        address - (uint32_t)info.BaseAddress < 7)
        return false;
    const uint8_t* code = (const uint8_t*)address;
    if (code[-5] == 0xe8) return true;
    /* call [memory] or call register, with the operand lengths 2, 3, 4, 6 and 7 */
    static const int lengths[] = {2, 3, 4, 6, 7};
    for (size_t i = 0; i < sizeof lengths / sizeof *lengths; i++)
        if (code[-lengths[i]] == 0xff && (code[1 - lengths[i]] & 0x38) == 0x10) return true;
    return false;
}

static void print_exception(const EXCEPTION_RECORD* record) {
    print("Exception 0x%08x at ", (unsigned)record->ExceptionCode);
    print_address((uint32_t)record->ExceptionAddress);
    if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2)
        print(", %s 0x%08x",
              record->ExceptionInformation[0] == 0   ? "reading"
              : record->ExceptionInformation[0] == 1 ? "writing"
                                                     : "executing",
              (unsigned)record->ExceptionInformation[1]);
    print("\r\n");
}

static void print_registers(const CONTEXT* context) {
    const struct {
        const char* name;
        DWORD value;
    } registers[] = {{"eax", context->Eax}, {"ebx", context->Ebx}, {"ecx", context->Ecx}, {"edx", context->Edx},
                     {"esi", context->Esi}, {"edi", context->Edi}, {"ebp", context->Ebp}, {"esp", context->Esp}};
    print("\r\nRegisters, and the memory they point to\r\n");
    for (size_t i = 0; i < sizeof registers / sizeof *registers; i++) {
        print("  %s %08x", registers[i].name, (unsigned)registers[i].value);
        const uint32_t* memory = (const uint32_t*)registers[i].value;
        if (registers[i].value >= 0x10000 && readable(memory, 32)) {
            print(" ->");
            for (int k = 0; k < 8; k++) print(" %08x", (unsigned)memory[k]);
        }
        print("\r\n");
    }
    print("  flags %08x, code", (unsigned)context->EFlags);
    const uint8_t* code = (const uint8_t*)context->Eip;
    if (readable(code, 16))
        for (int i = 0; i < 16; i++) print(" %02x", code[i]);
    print("\r\n");
}

/* The game has no frame pointers, so this lists everything on the stack that looks like a return address. */
static void print_calls(uint32_t stack) {
    print("\r\nPossible callers, innermost first\r\n");
    int count = 0;
    for (uint32_t offset = 0; offset < STACK_SCAN && count < CALLS; offset += 4) {
        if (!readable((const void*)(stack + offset), 4)) break;
        const uint32_t value = *(const uint32_t*)(stack + offset);
        if (!follows_call(value)) continue;
        print("  [esp+%04x] ", (unsigned)offset);
        print_address(value);
        print("\r\n");
        count++;
    }
}

static void print_game_state(void) {
    POINT mouse = {0, 0};
    HWND window = GetForegroundWindow();
    const uint32_t game = read_or(GAME_OBJECT, 0);
    GetCursorPos(&mouse);
    if (window) ScreenToClient(window, &mouse);
    print("\r\nGame\r\n  view %ux%u, mouse %ld,%ld\r\n", (unsigned)read_or(GAME_VIEW, 0),
          (unsigned)read_or(GAME_VIEW + 4, 0), mouse.x, mouse.y);
    if (!game || !readable((const void*)game, 0x360)) {
        print("  no game running\r\n");
        return;
    }
    const uint32_t page = read_or(game + 0x290, 0), map = read_or(game + 0x2fc, 0), clock = read_or(game + 0x94, 0);
    print("  page %u, sub page %u, mode %u, furniture %d\r\n", (unsigned)page,
          (unsigned)(page < 32 ? read_or(game + 0x298 + page * 4, 0) : 0), (unsigned)read_or(game + 0x2d8, 0),
          (int)read_or(game + 0x344, 0));
    if (clock && readable((const void*)clock, 8))
        print("  time %02u:%02u\r\n", ((const uint8_t*)clock)[7], ((const uint8_t*)clock)[6] * 5u);
    if (map && readable((const void*)map, 0x50))
        print("  map: cells %ux%u, size %u, view at %d,%d\r\n", (unsigned)read_or(map + 0x1c, 0),
              (unsigned)read_or(map + 0x20, 0), (unsigned)read_or(map + 0x0c, 0), (int)read_or(map + 0x24, 0),
              (int)read_or(map + 0x28, 0));
}

static void print_messages(void) {
    const LONG total = message_count;
    const DWORD now = GetTickCount();
    print("\r\nLast messages of the game (%ld in total)\r\n", total);
    for (LONG i = total > MESSAGES ? total - MESSAGES : 0; i < total; i++)
        print("  %8.1f s ago: %s\r\n", (now - message_time[i % MESSAGES]) / 1000.0, messages[i % MESSAGES]);
}

static void print_system(void) {
    MEMORYSTATUS memory;
    OSVERSIONINFOW system;
    memset(&system, 0, sizeof system);
    system.dwOSVersionInfoSize = sizeof system;
    memory.dwLength = sizeof memory;
    GlobalMemoryStatus(&memory);
    /* Unlike GetVersionEx this one does not pretend to be Windows 8. */
    LONG(WINAPI * get_version)(OSVERSIONINFOW*) = (void*)GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlGetVersion");
    if (get_version) get_version(&system);
    print("\r\nSystem\r\n  Windows %lu.%lu.%lu, screen %dx%d, free address space %lu MB\r\n", system.dwMajorVersion,
          system.dwMinorVersion, system.dwBuildNumber, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
          (unsigned long)(memory.dwAvailVirtual >> 20));
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0);
    MODULEENTRY32 module;
    module.dwSize = sizeof module;
    if (snapshot == INVALID_HANDLE_VALUE) return;
    for (BOOL more = Module32First(snapshot, &module); more; more = Module32Next(snapshot, &module))
        print("  %08x %s\r\n", (unsigned)(uintptr_t)module.modBaseAddr, module.szModule); /* no paths: they contain names */
    CloseHandle(snapshot);
}

/* The most important parts come first in case writing the report fails halfway. */
static LONG WINAPI write_report(EXCEPTION_POINTERS* exception) {
    if (InterlockedExchange(&crashed, 1)) return EXCEPTION_CONTINUE_SEARCH;
    report = CreateFileA(report_path, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (report == INVALID_HANDLE_VALUE) return EXCEPTION_CONTINUE_SEARCH;
    if (GetFileSize(report, NULL) > MAX_REPORT_FILE) SetEndOfFile(report);
    SetFilePointer(report, 0, NULL, FILE_END);

    SYSTEMTIME now;
    GetLocalTime(&now);
    print("==== %04u-%02u-%02u %02u:%02u:%02u, mod-kit %s, running for %lu s\r\n", now.wYear, now.wMonth, now.wDay,
          now.wHour, now.wMinute, now.wSecond, MODKIT_VERSION, clock() / CLOCKS_PER_SEC);
    print_exception(exception->ExceptionRecord);
    print_registers(exception->ContextRecord);
    print_calls(exception->ContextRecord->Esp);
    FlushFileBuffers(report);
    print_game_state();
    print_messages();
    print_system();
    print("\r\n");
    CloseHandle(report);
    return EXCEPTION_CONTINUE_SEARCH; /* Windows shows its usual message */
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(instance);
    const DWORD length = GetModuleFileNameA(NULL, report_path, MAX_PATH);
    char* name = length > 0 && length < MAX_PATH ? strrchr(report_path, '\\') : NULL;
    strcpy(name ? name + 1 : report_path, REPORT_NAME);
    SetUnhandledExceptionFilter(write_report);
    hook_game_log();
    return TRUE;
}
