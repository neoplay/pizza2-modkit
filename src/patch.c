#include "patch.h"

#include <stdlib.h>
#include <string.h>

#include "hud_table.h"

#define IMAGE_BASE 0x400000u
#define CODE_CAVE 0x55c500u /* zero padding at the end of .text */
#define MIN_EXE_SIZE 0x17b000u

/* Names compared by pointer inside the injected code. */
#define NAME_FRAME 0x5762f8u            /* BG001.spr */
#define NAME_FIRST_STATISTICS 0x575598u /* STATISTIK*.spr ... */
#define NAME_LAST_STATISTICS 0x575de0u  /* ... SK_PERSONAL.spr */
#define NAME_PAGE_BG002 0x5763c8u
#define NAME_PAGE_BG003 0x576494u

/* Opcodes of the short jumps used below. */
enum { JB = 0x72, JE = 0x74, JNE = 0x75, JBE = 0x76, JGE = 0x7d, JMP = 0xeb };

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
    return width > 2136 ? 2136 : width;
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

/* Moves `code` into the cave and redirects `address` (overwriting `length` bytes) to it. */
static void install_hook(Patcher* p, uint32_t address, int length, const Code* code) {
    uint8_t* cave = at(p, p->cave);
    for (int i = 0; i < code->size; i++) {
        if (cave[i] != 0) {
            p->failed = true;
            return;
        }
    }
    memcpy(cave, code->bytes, (size_t)code->size);
    Code jump = {{0}, 0};
    emit_branch(&jump, address, 0xe9, p->cave);
    memcpy(at(p, address), jump.bytes, 5);
    memset(at(p, address) + 5, 0x90, (size_t)(length - 5));
    p->cave += (uint32_t)(code->size + 15) & ~15u;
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
   (x >= 512) and in-game statistics pages move to the right edge, the rest is centred. */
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
    emit(&c, cmp_name, 4), emit_u32(&c, NAME_FIRST_STATISTICS);
    int other = emit_short_jump(&c, JB);
    emit(&c, cmp_name, 4), emit_u32(&c, NAME_LAST_STATISTICS);
    int statistics = emit_short_jump(&c, JBE);
    land(&c, other);
    emit(&c, add_x, 4), emit_u32(&c, extra / 2);
    int done = emit_short_jump(&c, JMP);
    land(&c, panel);
    land(&c, statistics);
    emit(&c, add_x, 4), emit_u32(&c, extra);
    land(&c, frame);
    land(&c, done);
    emit(&c, entry, 7);
    emit_branch(&c, p->cave, 0xe9, 0x4737f7);
    install_hook(p, 0x4737f0, 7, &c);
}

/* Picture windows: menus are centred, the in-game pages BG002/BG003 move right. esi = name. */
static void hook_picture_windows(Patcher* p, uint32_t extra) {
    static const char add_x[] = "\x81\x04\x24", cmp_name[] = "\x81\xfe", mov_ecx_ebp[] = "\x8b\xcd";
    if (memcmp(at(p, 0x47e9f5), "\x8b\xcd\xe8", 3) != 0) {
        p->failed = true;
        return;
    }
    Code c = {{0}, 0};
    emit(&c, add_x, 3), emit_u32(&c, extra / 2);
    emit(&c, cmp_name, 2), emit_u32(&c, NAME_PAGE_BG002);
    int page = emit_short_jump(&c, JE);
    emit(&c, cmp_name, 2), emit_u32(&c, NAME_PAGE_BG003);
    int menu = emit_short_jump(&c, JNE);
    land(&c, page);
    emit(&c, add_x, 3), emit_u32(&c, extra - extra / 2);
    land(&c, menu);
    emit(&c, mov_ecx_ebp, 2);
    emit_branch(&c, p->cave, 0xe8, 0x47eb60);
    emit_branch(&c, p->cave, 0xe9, 0x47e9fc);
    install_hook(p, 0x47e9f5, 7, &c);
}

static bool widen_executable(Patcher* p, uint32_t extra) {
    static const struct {
        uint32_t address, value;
    } widths[] = {
        {0x42190a, 635},                                                    /* minimap x */
        {0x56d604, 800},                                                    /* display mode */
        {0x43ccbd, 800}, {0x43ccd9, 800}, {0x43ccd2, 860}, {0x43d0a9, 800}, /* window rectangles */
        {0x43f0a7, 800}, {0x4740a9, 800}, {0x4802fa, 800}, {0x4ab189, 800}, /* GUI area */
        {0x46d3d4, 800}, {0x46d42c, 800}, {0x43e582, 800}, {0x43f1d6, 800}, /* off-screen surfaces */
        {0x577180, 596}, {0x577188, 596},                                   /* city viewport */
    };
    for (size_t i = 0; i < sizeof widths / sizeof *widths; i++)
        replace_u32(p, widths[i].address, widths[i].value, widths[i].value + extra);
    for (size_t i = 0; i < sizeof HUD_GADGETS / sizeof *HUD_GADGETS; i++)
        replace_u32(p, HUD_GADGETS[i].address, HUD_GADGETS[i].x, HUD_GADGETS[i].x + extra);

    /* Use the widened sprite under its own name, so the original executable is unaffected. */
    if (memcmp(at(p, NAME_FRAME), "BG001.spr", 10) != 0) return false;
    memcpy(at(p, NAME_FRAME), "BGW01.spr", 9);

    hook_sprite_windows(p, extra);
    hook_picture_windows(p, extra);
    return !p->failed;
}

bool patch_executable(Buffer* exe, int width) {
    Patcher p = {exe, CODE_CAVE, false};
    if (exe->size < MIN_EXE_SIZE || !enable_loose_files(&p)) return false;
    return width <= ORIGINAL_WIDTH || widen_executable(&p, (uint32_t)(width - ORIGINAL_WIDTH));
}

/* ---- frame sprite: 33-byte header, run-length data, palette ---- */

#define SPRITE_HEADER 33
#define FRAME_HEIGHT 600
#define CITY_HEIGHT 551 /* rows above the bottom bar are transparent in the middle */
#define CLEAR_PIXEL (-1)

static void encode_row(const int16_t* row, int width, uint8_t key, uint8_t** out) {
    for (int x = 0; x < width;) {
        if (row[x] != CLEAR_PIXEL) {
            *(*out)++ = (uint8_t)row[x++];
            continue;
        }
        int run = 1;
        while (x + run < width && row[x + run] == CLEAR_PIXEL && run < 255) run++;
        *(*out)++ = key;
        *(*out)++ = (uint8_t)run;
        x += run;
    }
}

bool widen_frame_sprite(const Buffer* sprite, int width, Buffer* out) {
    out->data = NULL;
    out->size = 0;
    if (sprite->size < SPRITE_HEADER) return false;
    uint32_t data_size = read_u32(sprite->data);
    if (data_size > sprite->size - SPRITE_HEADER) return false;

    const uint32_t end = SPRITE_HEADER + data_size;
    const uint8_t key = sprite->data[29];
    const int extra = width - ORIGINAL_WIDTH;
    uint8_t* result = malloc(sprite->size + (size_t)FRAME_HEIGHT * ((size_t)width * 2 + 4));
    int16_t* wide = malloc((size_t)width * sizeof *wide);
    bool ok = result && wide;
    uint8_t* write = result + SPRITE_HEADER;
    uint32_t read = SPRITE_HEADER;

    for (int y = 0; ok && y < FRAME_HEIGHT; y++) {
        int16_t row[ORIGINAL_WIDTH + 256];
        int filled = 0;
        while (filled < ORIGINAL_WIDTH && read < end) {
            if (sprite->data[read] != key) {
                row[filled++] = sprite->data[read++];
                continue;
            }
            if (read + 1 >= end) break;
            for (int run = sprite->data[read + 1]; run > 0; run--) row[filled++] = CLEAR_PIXEL;
            read += 2;
        }
        if (filled != ORIGINAL_WIDTH) {
            ok = false;
            break;
        }
        /* City rows grow by transparent pixels, the bottom bar by mirroring a plain part of it. */
        const int cut = y < CITY_HEIGHT ? 300 : 540;
        memcpy(wide, row, (size_t)cut * sizeof *row);
        for (int i = 0; i < extra; i++) {
            int k = i % 240;
            wide[cut + i] = y < CITY_HEIGHT ? CLEAR_PIXEL : k < 120 ? row[539 - k] : row[300 + k];
        }
        memcpy(wide + cut + extra, row + cut, (size_t)(ORIGINAL_WIDTH - cut) * sizeof *row);
        encode_row(wide, width, key, &write);
    }
    free(wide);
    if (!ok || read != end) {
        free(result);
        return false;
    }

    uint32_t new_size = (uint32_t)(write - result) - SPRITE_HEADER;
    memcpy(result, sprite->data, SPRITE_HEADER);
    memcpy(write, sprite->data + end, sprite->size - end);
    write_u32(result, new_size);
    write_u32(result + 25, new_size);
    result[7] = result[19] = (uint8_t)width;
    result[8] = result[20] = (uint8_t)(width >> 8);
    out->data = result;
    out->size = SPRITE_HEADER + new_size + (sprite->size - end);
    return true;
}
