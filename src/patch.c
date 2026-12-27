#include "patch.h"

#include <stdlib.h>
#include <string.h>

#include "hud_table.h"
#include "level.h"
#include "sprite.h"

/* Wider views reach past the city map when zoomed out completely, which crashes the game. */
#define MAX_WIDTH 1440

#define IMAGE_BASE 0x400000u
#define CODE_CAVE 0x55c500u /* zero padding at the end of .text */
#define MIN_EXE_SIZE 0x17b000u

/* Names compared by pointer inside the injected code. */
#define NAME_FRAME 0x5762f8u            /* BG001.spr */
#define NAME_INFO_BOX 0x575278u         /* RQ_MISSION.spr, tutorial and mission messages */
#define NAME_FIRST_STATISTICS 0x575598u /* STATISTIK*.spr ... */
#define NAME_LAST_STATISTICS 0x575de0u  /* ... SK_PERSONAL.spr */
#define NAME_PAGE_BG002 0x5763c8u
#define NAME_PAGE_BG003 0x576494u

/* Names of pictures that get a wide version of their own, so the original executable is unaffected. */
static const struct {
    uint32_t address;
    const char *original, *wide;
} WIDE_NAMES[] = {
    {NAME_FRAME, "BG001.spr", "BGW01.spr"},
    {NAME_PAGE_BG002, "BG002.tga", "BGP02.tga"},
    {NAME_PAGE_BG003, "BG003.tga", "BGP03.tga"},
    {0x576334, "OP_BACK.%s.spr", "OP_WIDE.%s.spr"},
    {0x56b7f8, "Pe_loading.tga", "Pw_loading.tga"},
    {0x564f44, "BAUHINTERGRUND_MITTEL.tga", "BUILDSITE_WIDE_MITTEL.tga"},
    {0x564f60, "BAUHINTERGRUND_GROSS.tga", "BUILDSITE_WIDE_GROSS.tga"},
};

/* Opcodes of the short jumps used below. */
enum { JB = 0x72, JL = 0x7c, JE = 0x74, JNE = 0x75, JAE = 0x73, JBE = 0x76, JGE = 0x7d, JMP = 0xeb };

typedef struct {
    Buffer* exe;
    uint32_t cave; /* address of the next injected routine */
    bool failed;
} Patcher;

typedef struct {
    uint8_t bytes[128];
    int size;
} Code;

int picture_width(int screen_width, int screen_height) {
    if (screen_height < 1) return ORIGINAL_WIDTH;
    int width = (int)(600LL * screen_width / screen_height / 8) * 8;
    if (width < ORIGINAL_WIDTH) return ORIGINAL_WIDTH;
    return width > MAX_WIDTH ? MAX_WIDTH : width;
}

static uint8_t* at(Patcher* p, uint32_t address) { return p->exe->data + (address - IMAGE_BASE); }

static void replace_u32(Patcher* p, uint32_t address, uint32_t expected, uint32_t value) {
    if (read_u32(at(p, address)) != expected)
        p->failed = true;
    else
        write_u32(at(p, address), value);
}

static void emit_byte(Code* code, int byte) { code->bytes[code->size++] = (uint8_t)byte; }

static void emit(Code* code, const char* bytes, int count) {
    memcpy(code->bytes + code->size, bytes, (size_t)count);
    code->size += count;
}

static void emit_u32(Code* code, uint32_t value) {
    write_u32(code->bytes + code->size, value);
    code->size += 4;
}

/* Emits a near call (0xe8) or jump (0xe9) from code that will live at `origin`. */
static void emit_branch(Code* code, uint32_t origin, int opcode, uint32_t target) {
    uint32_t next = origin + (uint32_t)code->size + 5;
    emit_byte(code, opcode);
    emit_u32(code, target - next);
}

/* Emits a short jump and returns the position of its displacement for land(). */
static int emit_short_jump(Code* code, int opcode) {
    emit_byte(code, opcode);
    emit_byte(code, 0);
    return code->size - 1;
}

static void land(Code* code, int displacement) { code->bytes[displacement] = (uint8_t)(code->size - displacement - 1); }

static void append_to_cave(Patcher* p, const Code* code) {
    uint8_t* cave = at(p, p->cave);
    for (int i = 0; i < code->size; i++) {
        if (cave[i] != 0) {
            p->failed = true;
            return;
        }
    }
    memcpy(cave, code->bytes, (size_t)code->size);
    p->cave += (uint32_t)(code->size + 15) & ~15u;
}

/* Moves `code` into the cave and redirects `address` (overwriting `length` bytes) to it. */
static void install_hook(Patcher* p, uint32_t address, int length, const Code* code) {
    Code jump = {{0}, 0};
    emit_branch(&jump, address, 0xe9, p->cave);
    append_to_cave(p, code);
    if (p->failed) return;
    memcpy(at(p, address), jump.bytes, 5);
    memset(at(p, address) + 5, 0x90, (size_t)(length - 5));
}

/* Lets the game look for loose files before the PAK archives. */
static bool enable_loose_files(Patcher* p) {
    static const uint32_t flags[] = {0x43cdd3, 0x43cf18};
    static const char original[] = "\xc7\x80\xb8\x1a\0\0\0\0\0\0"; /* mov dword [eax+1ab8h], 0 */
    for (int i = 0; i < 2; i++) {
        if (memcmp(at(p, flags[i]), original, 10) != 0) return false;
        at(p, flags[i])[6] = 1;
    }
    return true;
}

/* Sprite windows, sub_4737f0(x, y, name, callback): the HUD frame stays at x=0, side panels
   (x >= 512), the info box and in-game statistics pages move to the right edge, the rest is centred. */
static void hook_sprite_windows(Patcher* p, uint32_t extra) {
    static const char entry[] = "\x6a\xff\x68\xeb\x9e\x55\x00";
    static const char cmp_x[] = "\x81\x7c\x24\x04", cmp_name[] = "\x81\x7c\x24\x0c", add_x[] = "\x81\x44\x24\x04";
    if (memcmp(at(p, 0x4737f0), entry, 7) != 0) {
        p->failed = true;
        return;
    }
    Code c = {{0}, 0};
    emit(&c, cmp_name, 4), emit_u32(&c, NAME_FRAME);
    int frame = emit_short_jump(&c, JE);
    emit(&c, cmp_x, 4), emit_u32(&c, 512);
    int panel = emit_short_jump(&c, JGE);
    emit(&c, cmp_name, 4), emit_u32(&c, NAME_INFO_BOX);
    int info_box = emit_short_jump(&c, JE);
    emit(&c, cmp_name, 4), emit_u32(&c, NAME_FIRST_STATISTICS);
    int other = emit_short_jump(&c, JB);
    emit(&c, cmp_name, 4), emit_u32(&c, NAME_LAST_STATISTICS);
    int statistics = emit_short_jump(&c, JBE);
    land(&c, other);
    emit(&c, add_x, 4), emit_u32(&c, extra / 2);
    int done = emit_short_jump(&c, JMP);
    land(&c, panel);
    land(&c, info_box);
    land(&c, statistics);
    emit(&c, add_x, 4), emit_u32(&c, extra);
    land(&c, frame);
    land(&c, done);
    emit(&c, entry, 7);
    emit_branch(&c, p->cave, 0xe9, 0x4737f7);
    install_hook(p, 0x4737f0, 7, &c);
}

/* Picture windows: menus are centred. The recipe page BG002 and the statistics page BG003 have pictures as wide as the
   screen, only the origin of their gadgets (the inner rectangle at +18h) moves. ebp = window, esi = picture name. */
static void hook_picture_windows(Patcher* p, uint32_t extra) {
    static const char add_x[] = "\x81\x04\x24", cmp_name[] = "\x81\xfe", mov_ecx_ebp[] = "\x8b\xcd";
    if (memcmp(at(p, 0x47e9f5), "\x8b\xcd\xe8", 3) != 0) {
        p->failed = true;
        return;
    }
    Code c = {{0}, 0};
    emit(&c, cmp_name, 2), emit_u32(&c, NAME_PAGE_BG002);
    int recipes = emit_short_jump(&c, JE);
    emit(&c, cmp_name, 2), emit_u32(&c, NAME_PAGE_BG003);
    int menu = emit_short_jump(&c, JNE);
    land(&c, recipes);
    emit(&c, mov_ecx_ebp, 2);
    emit_branch(&c, p->cave, 0xe8, 0x47eb60);
    emit(&c, "\x81\x45\x18", 3), emit_u32(&c, extra); /* add dword [ebp+18h], extra */
    emit_branch(&c, p->cave, 0xe9, 0x47e9fc);
    land(&c, menu);
    emit(&c, add_x, 3), emit_u32(&c, extra / 2);
    emit(&c, mov_ecx_ebp, 2);
    emit_branch(&c, p->cave, 0xe8, 0x47eb60);
    emit_branch(&c, p->cave, 0xe9, 0x47e9fc);
    install_hook(p, 0x47e9f5, 7, &c);

    /* Clip gadgets to the left edge of the outer rectangle (+8) instead of the inner one (+18h). */
    if (memcmp(at(p, 0x47f125), "\x8b\x46\x18", 3) != 0 || memcmp(at(p, 0x47f159), "\x8b\x4e\x18", 3) != 0) {
        p->failed = true;
        return;
    }
    at(p, 0x47f125)[2] = 8;
    at(p, 0x47f159)[2] = 8;
}

/* Redirects `address` after checking that it still holds `original`. */
static void replace_code(Patcher* p, uint32_t address, const char* original, int length, const Code* code) {
    if (memcmp(at(p, address), original, (size_t)length) != 0)
        p->failed = true;
    else
        install_hook(p, address, length, code);
}

/* Moves the clock, the money and the messages of the wide pages to the left end of the bottom bar. The origin of these
   pages is at x = extra, so they get negative positions. All gadgets are added by thiscall functions with
   the arguments (id, x, y, ...). */
static void move_status_gadgets(Patcher* p, uint32_t extra) {
    const uint32_t filter = p->cave;
    Code c = {{0}, 0};
    emit(&c, "\x50\x8b\x81\xf8\x00\x00\x00\x85\xc0", 9); /* push eax; mov eax, [ecx+0f8h] (picture name); test */
    int no_name = emit_short_jump(&c, JE);
    emit(&c,
         "\x81\x38"
         "BGP0",
         6); /* cmp dword [eax], "BGP0" of BGP02.tga and BGP03.tga */
    int other_page = emit_short_jump(&c, JNE);
    emit(&c, "\x81\x7c\x24\x14", 4), emit_u32(&c, 551); /* cmp dword [esp+14h] (y), 551 */
    int above_bar = emit_short_jump(&c, JL);
    emit(&c, "\x81\x7c\x24\x10", 4), emit_u32(&c, 512); /* cmp dword [esp+10h] (x), 512 */
    int panel = emit_short_jump(&c, JGE);
    emit(&c, "\x81\x6c\x24\x10", 4), emit_u32(&c, extra); /* sub dword [esp+10h], extra */
    land(&c, no_name);
    land(&c, other_page);
    land(&c, above_bar);
    land(&c, panel);
    emit(&c, "\x58\xc3", 2); /* pop eax; ret */
    append_to_cave(p, &c);

    static const struct {
        uint32_t address;
        const char* original;
        int length;
    } functions[] = {
        {0x47f490, "\x6a\xff\x68\x9b\xa2\x55\x00", 7}, /* text */
        {0x47f1f0, "\x6a\xff\x68\x5b\xa2\x55\x00", 7}, /* button */
        {0x481490, "\x64\xa1\x00\x00\x00\x00", 6},     /* sprite */
        {0x481690, "\x6a\xff\x68\x86\xa3\x55\x00", 7}, /* animated sprite */
        {0x4818a0, "\x6a\xff\x68\xbb\xa3\x55\x00", 7}, /* custom drawing */
    };
    for (size_t i = 0; i < sizeof functions / sizeof *functions; i++) {
        Code hook = {{0}, 0};
        emit_branch(&hook, p->cave, 0xe8, filter);
        emit(&hook, functions[i].original, functions[i].length);
        emit_branch(&hook, p->cave, 0xe9, functions[i].address + (uint32_t)functions[i].length);
        replace_code(p, functions[i].address, functions[i].original, functions[i].length, &hook);
    }
}

/* The recipe page works with the mouse position on the screen, not on the page: it compares it with fixed borders of the
   pizza area and, in sub_46d330(x, y, mask), with an 800x600 mask of the dough, and places the ingredient there. */
static void adjust_recipe_mouse(Patcher* p, uint32_t extra) {
    replace_u32(p, 0x43eb7a, 0x244, 0x244 + extra);
    replace_u32(p, 0x43ec4c, 0x253, 0x253 + extra);
    replace_u32(p, 0x43ec7a, 0x253, 0x253 + extra);
    Code c = {{0}, 0};
    emit(&c, "\x81\x6c\x24\x04", 4), emit_u32(&c, extra); /* sub dword [esp+4], extra */
    emit(&c, "\x51\x53\x55\x56\x8b\xf1", 6);
    emit_branch(&c, p->cave, 0xe9, 0x46d336);
    replace_code(p, 0x46d330, "\x51\x53\x55\x56\x8b\xf1", 6, &c);

    static const char notify[] = "\x56\x6a\x23\x68\x94\x79\xfe\xff"; /* push esi; push 23h; push message */
    Code place = {{0}, 0};
    emit(&place, "\x81\x2e", 2), emit_u32(&place, extra); /* sub dword [esi], extra; esi = mouse position */
    emit(&place, notify, 8);
    emit_branch(&place, p->cave, 0xe9, 0x43e9cf);
    replace_code(p, 0x43e9c7, notify, 8, &place);
}

/* Drawing starts by looking up the cells in the corners of the view. Cells outside the map have no
   tile and crashed the game once the view was larger than the map, as in small restaurants. */
static void allow_view_beyond_map(Patcher* p) {
    /* eax = index of cell ecx in map edx: that of its tile, or else its position in the array */
    const uint32_t cell_index = p->cave;
    Code c = {{0}, 0};
    emit(&c, "\x8b\x41\x08\x85\xc0", 5); /* mov eax, [ecx+8]; test eax, eax */
    int empty = emit_short_jump(&c, JE);
    emit(&c, "\x8b\x00\xc3", 3); /* mov eax, [eax]; ret */
    land(&c, empty);
    emit(&c, "\x8b\xc1\x2b\x42\x4c", 5);             /* mov eax, ecx; sub eax, [edx+4ch] */
    emit(&c, "\x51\x52\x99\xb9\x0c\x00\x00\x00", 8); /* push ecx; push edx; cdq; mov ecx, 12 */
    emit(&c, "\xf7\xf9\x5a\x59\xc3", 5);             /* idiv ecx; pop edx; pop ecx; ret */
    append_to_cave(p, &c);

    static const struct {
        uint32_t address, resume;
        const char *original, *before, *after;
        int length, before_length, after_length;
    } lookups[] = {
        /* top left: ecx = cell, edi = map */
        {0x544248, 0x54424d, "\x8b\x51\x08\x8b\x02", "\x8b\xd7", "", 5, 2, 0},
        {0x544257, 0x54425c, "\x8b\x49\x08\x8b\x01", "\x8b\xd7", "", 5, 2, 0},
        /* bottom right: edi = cell, esi = map; the second one holds a pointer in ecx and pops edi */
        {0x5442c7, 0x5442cc, "\x8b\x4f\x08\x8b\x01", "\x8b\xcf\x8b\xd6", "", 5, 4, 0},
        {0x5442da, 0x5442e0, "\x8b\x47\x08\x5f\x8b\x00", "\x51\x8b\xcf\x8b\xd6", "\x59\x5f", 6, 5, 2},
    };
    for (size_t i = 0; i < sizeof lookups / sizeof *lookups; i++) {
        Code hook = {{0}, 0};
        emit(&hook, lookups[i].before, lookups[i].before_length);
        emit_branch(&hook, p->cave, 0xe8, cell_index);
        emit(&hook, lookups[i].after, lookups[i].after_length);
        emit_branch(&hook, p->cave, 0xe9, lookups[i].resume);
        replace_code(p, lookups[i].address, lookups[i].original, lookups[i].length, &hook);
    }
}

/* sub_429350 checks whether furniture can be placed under the mouse. It expects a tile there, but the wide view of a
   restaurant reaches past its map, and the game crashed when the mouse was there. eax = cell or null, ebx = map */
static void allow_mouse_beyond_map(Patcher* p) {
    static const char original[] = "\x8b\x48\x08\x8b\x73\x1c"; /* mov ecx, [eax+8]; mov esi, [ebx+1ch] */
    Code c = {{0}, 0};
    emit(&c, "\x85\xc0", 2); /* test eax, eax */
    int no_cell = emit_short_jump(&c, JE);
    emit(&c, original, 6);
    emit(&c, "\x85\xc9", 2); /* test ecx, ecx */
    int no_tile = emit_short_jump(&c, JE);
    emit_branch(&c, p->cave, 0xe9, 0x4293ad);
    land(&c, no_cell);
    land(&c, no_tile);
    emit_branch(&c, p->cave, 0xe9, 0x4293f2); /* returns "not here" */
    replace_code(p, 0x4293a7, original, 6, &c);
}

/* Centres maps that are narrower than the view. esi = map; +2ch/+34h are the scroll limits,
   +1016ch/+10168h the margins added to them (the left one is always 41h). */
static void centre_narrow_maps(Patcher* p) {
    Code c = {{0}, 0};
    emit(&c, "\x8b\x56\x2c\x8b\x46\x34", 6);                      /* mov edx, [esi+2ch]; mov eax, [esi+34h] */
    emit(&c, "\xc7\x86\x6c\x01\x01\x00\x41\x00\x00\x00", 10);     /* mov dword [esi+1016ch], 41h */
    emit(&c, "\x2b\x86\x68\x01\x01\x00\x8d\x4a\x41\x3b\xc1", 11); /* sub eax, [esi+10168h]; lea ecx, [edx+41h]; cmp */
    int wide_enough = emit_short_jump(&c, JGE);
    emit(&c, "\x03\xc1\xd1\xf8", 4);                          /* add eax, ecx; sar eax, 1 */
    emit(&c, "\x8b\xc8\x2b\xca\x89\x8e\x6c\x01\x01\x00", 10); /* mov ecx, eax; sub ecx, edx; mov [esi+1016ch], ecx */
    emit(&c, "\x03\x86\x68\x01\x01\x00\x89\x46\x34", 9);      /* add eax, [esi+10168h]; mov [esi+34h], eax */
    land(&c, wide_enough);
    emit_branch(&c, p->cave, 0xe9, 0x543a2e);
    replace_code(p, 0x543a21, "\x8b\x56\x2c\x8b\x46\x34", 6, &c);
}

/* The scroll limits of a restaurant follow from the size of its surroundings: edx = width, edi = horizontal offset
   (49h or 4ah). src/room.c moves the offset by the columns added on each side; they must not count. */
static void ignore_added_surroundings(Patcher* p) {
    Code c = {{0}, 0};
    static const char original[] = "\x8b\x44\x24\x10\x8b\x4c\x24\x14"; /* mov eax, [esp+10h]; mov ecx, [esp+14h] */
    emit(&c, original, 8);
    emit(&c, "\x83\xff\x49", 3); /* cmp edi, 49h */
    int unchanged = emit_short_jump(&c, JGE);
    emit(&c, "\x8d\x54\x3a\xb6", 4); /* lea edx, [edx+edi-4ah]; the game adds edi once more */
    land(&c, unchanged);
    emit_branch(&c, p->cave, 0xe9, 0x5439b3);
    replace_code(p, 0x5439ab, original, 8, &c);
}

static bool widen_executable(Patcher* p, uint32_t extra) {
    static const struct {
        uint32_t address, value;
    } widths[] = {
        {0x42190a, 635},                                                    /* minimap x */
        {0x56d604, 800},                                                    /* display mode */
        {0x43ccbd, 800}, {0x43ccd9, 800}, {0x43ccd2, 860}, {0x43d0a9, 800}, /* window rectangles */
        {0x43f0a7, 800}, {0x4740a9, 800}, {0x4802fa, 800}, {0x4ab189, 800}, /* GUI area */
        {0x43e582, 800}, {0x43f1d6, 800},                                   /* off-screen surfaces */
        {0x577180, 596}, {0x577188, 596},                                   /* city viewport */
    };
    for (size_t i = 0; i < sizeof widths / sizeof *widths; i++)
        replace_u32(p, widths[i].address, widths[i].value, widths[i].value + extra);
    replace_u32(p, 0x43f1fe, 800 * 600, (800 + extra) * 600); /* pixels of the screen copy that is turned grey */
    for (size_t i = 0; i < sizeof HUD_GADGETS / sizeof *HUD_GADGETS; i++)
        replace_u32(p, HUD_GADGETS[i].address, HUD_GADGETS[i].x, HUD_GADGETS[i].x + extra);

    for (size_t i = 0; i < sizeof WIDE_NAMES / sizeof *WIDE_NAMES; i++) {
        const size_t length = strlen(WIDE_NAMES[i].original);
        if (memcmp(at(p, WIDE_NAMES[i].address), WIDE_NAMES[i].original, length + 1) != 0) return false;
        memcpy(at(p, WIDE_NAMES[i].address), WIDE_NAMES[i].wide, length);
    }

    hook_sprite_windows(p, extra);
    hook_picture_windows(p, extra);
    move_status_gadgets(p, extra);
    adjust_recipe_mouse(p, extra);
    allow_view_beyond_map(p);
    allow_mouse_beyond_map(p);
    centre_narrow_maps(p);
    ignore_added_surroundings(p);
    return !p->failed;
}

/* Lets the program load a library before anything else. It starts normally if the file is missing. Of several libraries, the
   one added last comes first. */
static bool load_library_at_start(Patcher* p, const char* library) {
    enum { ENTRY_POINT = 0x14f6c6, LOAD_LIBRARY = 0x55d0b4 /* import table */ };
    const uint32_t field = IMAGE_BASE + read_u32(at(p, IMAGE_BASE + 0x3c)) + 0x28; /* AddressOfEntryPoint */
    if (field > CODE_CAVE) return false;
    const uint32_t entry = read_u32(at(p, field));
    if (entry != ENTRY_POINT && entry < CODE_CAVE - IMAGE_BASE) return false; /* neither the original nor ours */
    const uint32_t name = p->cave;
    Code c = {{0}, 0};
    emit(&c, library, (int)strlen(library) + 1);
    append_to_cave(p, &c);
    const uint32_t start = p->cave;
    c = (Code){{0}, 0};
    emit(&c, "\x68", 1), emit_u32(&c, name);             /* push name */
    emit(&c, "\xff\x15", 2), emit_u32(&c, LOAD_LIBRARY); /* call [LoadLibraryA] */
    emit_branch(&c, start, 0xe9, IMAGE_BASE + entry);
    append_to_cave(p, &c);
    write_u32(at(p, field), start - IMAGE_BASE);
    return !p->failed;
}

/* In a window the right button can be released outside, and the game would drag on. When the mouse moves without the button
   (message 200h) while the view is dragged, sub_475c10(message, wparam, lparam) gets the missing release (205h) instead. */
static void notice_release_outside(Patcher* p) {
    static const char entry[] = "\x8b\x44\x24\x04\x56"; /* mov eax, [esp+4]; push esi */
    Code c = {{0}, 0};
    emit(&c, entry, 4);
    emit(&c, "\x3d\x00\x02\x00\x00", 5); /* cmp eax, 200h */
    int other = emit_short_jump(&c, JNE);
    emit(&c, "\xf6\x44\x24\x08\x02", 5); /* test byte [esp+8], MK_RBUTTON */
    int held = emit_short_jump(&c, JNE);
    emit(&c, "\x8b\x15\x08\x0f\x58\x00\x85\xd2", 8); /* mov edx, [game]; test edx, edx */
    int no_game = emit_short_jump(&c, JE);
    emit(&c, "\x83\xba\x98\x2d\x00\x00\x01", 7); /* cmp dword [edx+2d98h], 1 */
    int not_dragged = emit_short_jump(&c, JNE);
    emit(&c, "\x66\xb8\x05\x02", 4); /* mov ax, 205h */
    land(&c, other), land(&c, held), land(&c, no_game), land(&c, not_dragged);
    emit(&c, entry + 4, 1);
    emit_branch(&c, p->cave, 0xe9, 0x475c15);
    replace_code(p, 0x475c10, entry, 5, &c);
}

/* The city is drawn by a timer. Movement follows the time, so everything stays as fast as it was. */
static void draw_more_often(Patcher* p) {
    enum { INTERVAL = 0x4218cf, SMOOTH_MS = 16 };
    if (memcmp(at(p, INTERVAL), "\x6a\x53\x68\xe0\x52\x42\x00", 7) != 0) /* push 83; push 4252e0h */
        p->failed = true;
    else
        at(p, INTERVAL)[1] = SMOOTH_MS;
}

/* Levels have no sounds of their own, and the game only looks for them in sound.pak. The mod-kit writes the number of the
   base city, plus LEVEL_BASE_MARK, into a setting that only counts in the campaign (BESONDERHEIT, offset 33ch). */
static void use_sounds_of_base_city(Patcher* p) {
    enum { SHORT_NAMES = 0x56fb60 /* "Ber", the others follow downwards, 4 bytes each */ };

    /* sub_48b6a0 stores the id for music, speech and the landmark when a game starts. eax = city, its settings at +4 */
    static const char copy_id[] = "\x8d\x78\x44\x83\xc9\xff"; /* lea edi, [eax+44h]; or ecx, -1 */
    Code c = {{0}, 0};
    emit(&c, copy_id, 3);
    emit(&c, "\x8b\x88\x40\x03\x00\x00", 6);                 /* mov ecx, [eax+340h] */
    emit(&c, "\x83\xe9", 2), emit_byte(&c, LEVEL_BASE_MARK); /* sub ecx, mark */
    emit(&c, "\x83\xf9", 2), emit_byte(&c, CITY_COUNT);      /* cmp ecx, cities */
    int own_id = emit_short_jump(&c, JAE);
    emit(&c, "\xf7\xd9\x8d\x3c\x8d", 5), emit_u32(&c, SHORT_NAMES); /* neg ecx; lea edi, [ecx*4+names] */
    land(&c, own_id);
    emit(&c, copy_id + 3, 3);
    emit_branch(&c, p->cave, 0xe9, 0x48b6c1);
    replace_code(p, 0x48b6bb, copy_id, 6, &c);

    /* The menu plays the sound of the landmark by the position in the list of cities (587638h). */
    static const char get_position[] = "\xa1\x68\x13\x58\x00"; /* mov eax, [581368h] */
    c = (Code){{0}, 0};
    emit(&c, get_position, 5);
    emit(&c, "\x6a\x00\x50\xb9\x38\x76\x58\x00", 8); /* push 0; push eax; mov ecx, 587638h */
    emit_branch(&c, p->cave, 0xe8, 0x401570);        /* returns the settings of the city or null */
    emit(&c, "\x85\xc0", 2);                         /* test eax, eax */
    int no_city = emit_short_jump(&c, JE);
    emit(&c, "\x8b\x80\x3c\x03\x00\x00", 6);                 /* mov eax, [eax+33ch] */
    emit(&c, "\x83\xe8", 2), emit_byte(&c, LEVEL_BASE_MARK); /* sub eax, mark */
    emit(&c, "\x83\xf8", 2), emit_byte(&c, CITY_COUNT);      /* cmp eax, cities */
    int level = emit_short_jump(&c, JB);
    land(&c, no_city);
    emit(&c, get_position, 5);
    land(&c, level);
    emit_branch(&c, p->cave, 0xe9, 0x4b1fb1);
    replace_code(p, 0x4b1fac, get_position, 5, &c);
}

/* Replaces a single byte of an instruction that has to look as expected. */
static void change_byte(Patcher* p, uint32_t address, const char* expected, int size, int position, uint8_t value) {
    if (memcmp(at(p, address), expected, (size_t)size) != 0)
        p->failed = true;
    else
        at(p, address)[position] = value;
}

/* An ingredient taken back is only marked in the recipe (+11h of the piece), always at the end of the list. Its weight does
   not count any more, but its place, its size and its turn do. Lets sub_456920(company), which rates a recipe, end the list
   before it. */
static void ignore_ingredients_taken_back(Patcher* p) {
    static const char original[] =
        "\x56\x8b\xf1\x57\xb9\x18\x00\x00\x00"; /* push esi; mov esi, ecx; push edi; mov ecx, 24 */
    enum { RATE = 0x456920, LENGTH = 9 };
    Code c = {{0}, 0};
    emit(&c, "\x53\xff\x71\x5c\x51", 5);     /* push ebx; push dword [ecx+5ch] (number of pieces); push ecx */
    emit(&c, "\x8b\x51\x5c\x8b\x41\x4c", 6); /* mov edx, [ecx+5ch]; mov eax, [ecx+4ch] (pieces) */
    const int next = c.size;
    emit(&c, "\x85\xd2", 2); /* test edx, edx */
    const int none = emit_short_jump(&c, JE);
    emit(&c, "\x8b\x5c\x90\xfc\x80\x7b\x11\x00", 8); /* mov ebx, [eax+edx*4-4]; cmp byte [ebx+11h], 0 */
    const int visible = emit_short_jump(&c, JE);
    emit(&c, "\x4a\xeb", 2), emit_byte(&c, next - c.size - 1); /* dec edx; jmp next */
    land(&c, none);
    land(&c, visible);
    emit(&c, "\x89\x51\x5c\xff\x74\x24\x10", 7); /* mov [ecx+5ch], edx; push dword [esp+10h] (company) */
    enum { REST = 8 };
    emit_branch(&c, p->cave, 0xe8, p->cave + (uint32_t)c.size + 5 + REST);
    emit(&c, "\x59\x8f\x41\x5c\x5b\xc2\x04\x00", REST); /* pop ecx; pop dword [ecx+5ch]; pop ebx; ret 4 */
    emit(&c, original, LENGTH);
    emit_branch(&c, p->cave, 0xe9, RATE + LENGTH);
    replace_code(p, RATE, original, LENGTH, &c);
}

/* A restaurant keeps the rating of its menu until 1714h of it is cleared. The game does that when the price or the list of
   recipes changes and when a game is loaded, but not when a recipe is rated again. */
static void renew_menu_ratings(Patcher* p) {
    enum { RATE = 0x456920, GAME = 0x580f08, COMPANY_BY_NUMBER = 0x428db0, CLEAR_MENU_RATINGS = 0x41ad90 };
    static const struct {
        uint32_t address;
        const char* original; /* call 456920h */
    } calls[] = {
        {0x4b73b7, "\xe8\x64\xf5\xf9\xff"}, /* the player saves it */
        {0x4bc138, "\xe8\xe3\xa7\xf9\xff"}, /* looks at another one */
        {0x4bcd43, "\xe8\xd8\x9b\xf9\xff"}, /* puts it on the menu */
        {0x4bc0e1, "\xe8\x3a\xa8\xf9\xff"}, /* leaves the page */
    };
    const uint32_t rate_and_clear = p->cave;
    Code c = {{0}, 0};
    emit(&c, "\xff\x74\x24\x04", 4); /* push dword [esp+4] (number of the company) */
    emit_branch(&c, p->cave, 0xe8, RATE);
    emit(&c, "\xff\x74\x24\x04\x8b\x0d", 6), emit_u32(&c, GAME); /* push dword [esp+4]; mov ecx, [580f08h] */
    emit_branch(&c, p->cave, 0xe8, COMPANY_BY_NUMBER);
    emit(&c, "\x85\xc0", 2); /* test eax, eax */
    const int no_company = emit_short_jump(&c, JE);
    emit(&c, "\x8b\xc8", 2); /* mov ecx, eax */
    emit_branch(&c, p->cave, 0xe8, CLEAR_MENU_RATINGS);
    land(&c, no_company);
    emit(&c, "\xc2\x04\x00", 3); /* ret 4 */
    append_to_cave(p, &c);
    for (size_t i = 0; i < sizeof calls / sizeof *calls; i++) {
        if (memcmp(at(p, calls[i].address), calls[i].original, 5) != 0)
            p->failed = true;
        else
            write_u32(at(p, calls[i].address) + 1, rate_and_clear - (calls[i].address + 5));
    }
}

/* sub_40c170(style, colour) draws the floor of a restaurant. Buying one does not store it, so it is gone after loading, and
   guests keep complaining about bare concrete. Now drawing stores it, and the furniture is rated again. */
static void remember_floors(Patcher* p) {
    enum { DRAW_FLOOR = 0x40c170, LENGTH = 6 };
    static const char original[] = "\x81\xec\xa0\x00\x00\x00"; /* sub esp, 0a0h */
    Code c = {{0}, 0};
    emit(&c, "\x8b\x44\x24\x04\x89\x81\xfc\x19\x00\x00", 10); /* mov eax, [esp+4]; mov [ecx+19fch], eax */
    emit(&c, "\x8b\x44\x24\x08\x89\x81\x00\x1a\x00\x00", 10); /* mov eax, [esp+8]; mov [ecx+1a00h], eax */
    emit(&c, "\xc7\x81\x18\x17\x00\x00\x00\x00\x00\x00", 10); /* mov dword [ecx+1718h], 0 */
    emit(&c, original, LENGTH);
    emit_branch(&c, p->cave, 0xe9, DRAW_FLOOR + LENGTH);
    replace_code(p, DRAW_FLOOR, original, LENGTH, &c);

    /* The page of the furniture turns its dials when furniture is moved, but not for a floor. */
    enum { BUY_FLOOR = 0x495ba5, RATE_FURNITURE = 0x406760, TURN_DIAL = 0x4ce8a0 };
    static const char call[] = "\xe8\xc6\x65\xf7\xff"; /* call 40c170h */
    const uint32_t draw_and_turn_dials = p->cave;
    Code d = {{0}, 0};
    emit(&d, "\x53\x56\x8b\xf1", 4);                 /* push ebx; push esi; mov esi, ecx (restaurant) */
    emit(&d, "\xff\x74\x24\x10\xff\x74\x24\x10", 8); /* push dword [esp+10h] (colour); push dword [esp+10h] (style) */
    emit_branch(&d, p->cave, 0xe8, DRAW_FLOOR);
    emit(&d, "\xa1\x08\x0f\x58\x00\x83\xb8\x64\x02\x00\x00\x00",
         12); /* mov eax, [580f08h]; cmp dword [eax+264h], 0 (page) */
    const int no_page = emit_short_jump(&d, JE);
    emit(&d, "\x33\xdb", 2); /* xor ebx, ebx (group) */
    const int next = d.size;
    emit(&d, "\xff\x35\x88\x35\x58\x00\x53\x8b\xce", 9); /* push dword [583588h] (text); push ebx; mov ecx, esi */
    emit_branch(&d, p->cave, 0xe8, RATE_FURNITURE);
    emit(&d, "\x50\x53\x68\x59\x05\x00\x00", 7);                  /* push eax; push ebx; push 559h (first dial) */
    emit(&d, "\xa1\x08\x0f\x58\x00\xff\xb0\x64\x02\x00\x00", 11); /* mov eax, [580f08h]; push dword [eax+264h] */
    emit_branch(&d, p->cave, 0xe8, TURN_DIAL);
    emit(&d, "\x83\xc4\x14\x43\x83\xfb\x08", 7); /* add esp, 14h; inc ebx; cmp ebx, 8 */
    emit_byte(&d, JL), emit_byte(&d, next - d.size - 1);
    land(&d, no_page);
    emit(&d, "\x5e\x5b\xc2\x08\x00", 5); /* pop esi; pop ebx; ret 8 */
    append_to_cave(p, &d);
    if (memcmp(at(p, BUY_FLOOR), call, 5) != 0)
        p->failed = true;
    else
        write_u32(at(p, BUY_FLOOR) + 1, draw_and_turn_dials - (BUY_FLOOR + 5));
}

/* Mistakes of the game, see "What guests think of a restaurant" in docs/reverse-engineering.md. */
static void correct_ratings(Patcher* p) {
    enum { ADD = 0x03 /* instead of sub */, NATIONAL_TASTE = 0xc8 };
    /* Staff, furniture, menu and advertising times (100 - 3 * Fachkraft) / 100, and advertising times (100 - 3 * Verkäufer)
       / 100: the better, the worse. */
    static const uint32_t subtractions[] = {0x4063d4, 0x4068a9, 0x405f17, 0x453d76};
    for (size_t i = 0; i < sizeof subtractions / sizeof *subtractions; i++)
        change_byte(p, subtractions[i], "\x2b\xca\x0f\xaf", 4, 0, ADD); /* sub ecx, edx; imul ecx, */
    change_byte(p, 0x40602a, "\x2b\xc8\xb8\x1f\x85", 5, 0, ADD);        /* sub ecx, eax; mov eax, */
    /* The six values of GESCHMACK begin with that of the first kind of ingredients, which has the number 1.
       mov eax, [ecx+eax*4+0c8h] */
    change_byte(p, 0x41820e, "\x8b\x84\x81\xc8\x00\x00\x00", 7, 3, NATIONAL_TASTE - 4);
    ignore_ingredients_taken_back(p);
    renew_menu_ratings(p);
    remember_floors(p);
}

bool patch_executable(Buffer* exe, const Patches* patches) {
    Patcher p = {exe, CODE_CAVE, false};
    if (exe->size < MIN_EXE_SIZE || !enable_loose_files(&p)) return false;
    if (patches->crash_log && !load_library_at_start(&p, CRASH_LOG_LIBRARY)) return false;
    if (patches->speed_keys && !load_library_at_start(&p, SPEED_LIBRARY)) return false;
    if (patches->training && !load_library_at_start(&p, TRAINING_LIBRARY)) return false;
    if (patches->guests && !load_library_at_start(&p, GUESTS_LIBRARY)) return false;
    if (patches->width > ORIGINAL_WIDTH && !widen_executable(&p, (uint32_t)(patches->width - ORIGINAL_WIDTH))) return false;
    if (patches->level_sounds) use_sounds_of_base_city(&p);
    if (patches->smooth) draw_more_often(&p);
    if (patches->fixed_ratings) correct_ratings(&p);
    if (patches->windowed) notice_release_outside(&p);
    return !p.failed;
}

/* ---- frame sprite ---- */

#define CITY_HEIGHT 551 /* rows above the bottom bar are transparent in the middle */

bool widen_frame_sprite(const Buffer* sprite, int width, Buffer* out) {
    int original_width, height;
    out->data = NULL;
    out->size = 0;
    int16_t* pixels = sprite_decode(sprite, &original_width, &height);
    int16_t* wide = pixels ? malloc((size_t)width * (size_t)height * sizeof *wide) : NULL;
    bool ok = wide && original_width == ORIGINAL_WIDTH;
    for (int y = 0; ok && y < height; y++) {
        /* City rows grow by transparent pixels, the bottom bar by mirroring a plain part of it. */
        const int cut = y < CITY_HEIGHT ? 300 : 540, extra = width - ORIGINAL_WIDTH;
        const int16_t* row = pixels + y * ORIGINAL_WIDTH;
        int16_t* wide_row = wide + y * width;
        memcpy(wide_row, row, (size_t)cut * sizeof *row);
        for (int i = 0; i < extra; i++) {
            int k = i % 240;
            wide_row[cut + i] = y < CITY_HEIGHT ? CLEAR_PIXEL : k < 120 ? row[539 - k] : row[300 + k];
        }
        memcpy(wide_row + cut + extra, row + cut, (size_t)(ORIGINAL_WIDTH - cut) * sizeof *row);
    }
    ok = ok && sprite_encode(sprite, wide, width, out);
    free(wide);
    free(pixels);
    return ok;
}
