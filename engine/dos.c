/* dos.c - DOS and the BIOS in C (dos.h) */
#include "dos.h"
#include "machine.h"
#include "clock.h"
#include "ports.h"
#include "vga.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <dirent.h>
#endif

#define M eng_m

uint16_t eng_load_seg;
FILE *eng_dos_trace;

/* The BIOS's interrupts are stubs at F000:n*4 holding 0F n CF, the EMS driver's at E000:0 and the
   XMS driver's entry at F000:0800, which returns far. eng_step runs service n in C. */
#define STUB_XMS 0xF0
#define XMS_ENTRY 0x0800

static void stub(uint32_t a, int n, uint8_t ret) { M.mem[a] = 0x0F; M.mem[a + 1] = n; M.mem[a + 2] = ret; }

static char game_dir[512], save_dir[512];
void eng_dos_saves(const char *dir) { snprintf(save_dir, sizeof save_dir, "%s", dir ? dir : ""); }
void (*eng_dos_on_written)(void), (*eng_dos_print)(char c);
static void print(char c) { if (eng_dos_print) eng_dos_print(c); else putchar(c); }

void eng_dos_init(const char *gamedir)
{
    snprintf(game_dir, sizeof game_dir, "%s", gamedir);
    for (int n = 0; n < 256; n++) {
        stub(0xF0000 + n * 4, n, 0xCF);
        M.mem[n * 4] = n * 4; M.mem[n * 4 + 1] = n * 4 >> 8; M.mem[n * 4 + 3] = 0xF0;
    }
    stub(0xF0000 + XMS_ENTRY, STUB_XMS, 0xCB);
    stub(0xE0000, 0x67, 0xCF);
    memcpy(&M.mem[0xE000A], "EMMXXXX0", 8);
    M.mem[0x413] = 640 & 0xFF; M.mem[0x414] = 640 >> 8;
    M.mem[0x449] = 3; M.mem[0x44A] = 80; M.mem[0x484] = 24;
    M.mem[0xFFFFE] = 0xFC;
}

/* ---- memory blocks ---- */
#define MEM_FIRST 0x0800                        /* DOS and its drivers take the first 32 KB */
#define MEM_TOP 0xA000

static void block_split(int i, uint16_t paras)
{
    EngBlock *b = M.blocks;
    if (b[i].size == paras || M.nblocks == 64) return;
    memmove(&b[i + 2], &b[i + 1], (M.nblocks - i - 1) * sizeof *b);
    M.nblocks++;
    b[i + 1] = (EngBlock){ (uint16_t)(b[i].seg + paras), (uint16_t)(b[i].size - paras), 0 };
    b[i].size = paras;
}

static int block_alloc(uint16_t paras, uint16_t *seg, uint16_t *largest)
{
    *largest = 0;
    for (int i = 0; i < M.nblocks; i++) {
        EngBlock *b = &M.blocks[i];
        if (b->used) continue;
        if (b->size > *largest) *largest = b->size;
        if (b->size < paras) continue;
        block_split(i, paras);
        b->used = 1; *seg = b->seg;
        return 1;
    }
    return 0;
}

static int block_free(uint16_t seg)
{
    EngBlock *b = M.blocks;
    int i = 0;
    while (i < M.nblocks && !(b[i].used && b[i].seg == seg)) i++;
    if (i == M.nblocks) return 0;
    b[i].used = 0;
    for (i = 0; i + 1 < M.nblocks;) {
        if (b[i].used || b[i + 1].used) { i++; continue; }
        b[i].size += b[i + 1].size;
        memmove(&b[i + 1], &b[i + 2], (M.nblocks - i - 2) * sizeof *b);
        M.nblocks--;
    }
    memset(&b[M.nblocks], 0, (64 - M.nblocks) * sizeof *b);
    return 1;
}

/* ---- the EXE ---- */
static FILE *open_in(const char *dir, const char *name);
static uint16_t w16(const uint8_t *p) { return p[0] | p[1] << 8; }

int eng_dos_load(const char *path, const char *args)
{
    static uint8_t buf[0x100000];
    FILE *f = path ? fopen(path, "rb") : open_in(game_dir, "SF2.EXE");
    if (!f) return 1;
    size_t n = fread(buf, 1, sizeof buf, f);
    fclose(f);
    if (n < 28 || buf[0] != 'M' || buf[1] != 'Z') return 2;
    uint32_t pages = w16(buf + 4), last = w16(buf + 2), nrel = w16(buf + 6), hdr = w16(buf + 8) * 16u, rel = w16(buf + 24);
    if (!pages) return 2;
    uint32_t size = pages * 512 - (last ? 512 - last : 0);
    if (size <= hdr || size > n || rel + nrel * 4 > n) return 2;
    size -= hdr;
    uint32_t paras = (size + 15) / 16 + 0x10, want = paras + w16(buf + 12);
    uint16_t largest;
    if (paras + w16(buf + 10) > MEM_TOP - MEM_FIRST) return 3;
    M.nblocks = 1;
    M.blocks[0] = (EngBlock){ MEM_FIRST, MEM_TOP - MEM_FIRST, 0 };
    if (want > MEM_TOP - MEM_FIRST) want = MEM_TOP - MEM_FIRST;
    block_alloc((uint16_t)want, &M.psp, &largest);
    uint16_t load = eng_load_seg = M.psp + 0x10;
    memcpy(M.mem + load * 16, buf + hdr, size);
    for (uint32_t i = 0; i < nrel; i++) {
        uint32_t a = LIN(load + w16(buf + rel + i * 4 + 2), w16(buf + rel + i * 4));
        uint16_t v = w16(&M.mem[a]) + load;
        M.mem[a] = v; M.mem[a + 1] = v >> 8;
    }
    uint8_t *p = &M.mem[M.psp * 16];
    p[0] = 0xCD; p[1] = 0x20; p[2] = (M.psp + want) & 0xFF; p[3] = (M.psp + want) >> 8;
    int len = args && *args ? snprintf((char *)p + 0x81, 126, " %s", args) : 0;
    if (len > 125) len = 125;
    p[0x80] = len; p[0x81 + len] = 0x0D;
    cpu.s[CS] = w16(buf + 22) + load; cpu.ip = w16(buf + 20);
    cpu.s[SS] = w16(buf + 14) + load; cpu.r[SP] = w16(buf + 16);
    cpu.s[DS] = cpu.s[ES] = M.psp;
    cpu.flags = 0xF202;
    return 0;
}

/* ---- files ----
   The game's files are read once into the host's memory and never written. One the game creates or
   opens for writing is held in the machine (ext.h), so a snapshot has it. */
typedef struct { char name[13]; uint8_t *data; uint32_t size; } HostFile;
static HostFile host[32];
static int nhost;

static int same_name(const char *a, const char *b)
{
    while (*a && toupper((uint8_t)*a) == toupper((uint8_t)*b)) a++, b++;
    return !*a && !*b;
}

static FILE *open_in(const char *dir, const char *name)         /* in upper or lower case */
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb");
#ifndef _WIN32
    DIR *d = f ? NULL : opendir(dir);
    for (struct dirent *e; d && !f && (e = readdir(d));)
        if (same_name(e->d_name, name)) { snprintf(path, sizeof path, "%s/%s", dir, e->d_name); f = fopen(path, "rb"); }
    if (d) closedir(d);
#endif
    return f;
}

static FILE *open_any_case(const char *name)
{
    FILE *f = save_dir[0] ? open_in(save_dir, name) : NULL;
    return f ? f : open_in(game_dir, name);
}

static int host_find(const char *name)
{
    for (int i = 0; i < nhost; i++) if (same_name(host[i].name, name)) return i;
    FILE *f = nhost < 32 ? open_any_case(name) : NULL;
    if (!f) return -1;
    HostFile *h = &host[nhost];
    fseek(f, 0, SEEK_END); h->size = (uint32_t)ftell(f); rewind(f);
    h->data = malloc(h->size + 1);
    if (!h->data || fread(h->data, 1, h->size, f) != h->size) { fprintf(stderr, "cannot read %s\n", name); exit(1); }
    fclose(f);
    snprintf(h->name, sizeof h->name, "%.12s", name);
    return nhost++;
}

uint64_t eng_dos_file_hash(const char *name)
{
    const int f = host_find(name);
    uint64_t h = 14695981039346656037ull;
    if (f < 0) return 0;
    for (uint32_t i = 0; i < host[f].size; i++) h = (h ^ host[f].data[i]) * 1099511628211ull;
    return h;
}

uint32_t eng_dos_file_length(const char *name) { const int f = host_find(name); return f < 0 ? 0 : host[f].size; }

void eng_dos_files_again(void) { while (nhost) free(host[--nhost].data); }

void eng_dos_give(const char *name, const void *data, uint32_t size)
{
    if (nhost == 32) return;
    HostFile *h = &host[nhost];
    if (!(h->data = malloc(size + 1))) return;
    memcpy(h->data, data, size);
    h->size = size;
    snprintf(h->name, sizeof h->name, "%.12s", name);
    nhost++;
}

const char *eng_dos_file_name(int file) { return host[file].name; }
int eng_dos_file_find(const char *name) { return host_find(name); }

static int written_find(const char *name)
{
    for (int i = 0; i < ENG_WFILES; i++) if (M.wfile[i].name[0] && same_name(M.wfile[i].name, name)) return i;
    return -1;
}

static uint8_t written_get(int w, uint32_t at) { return eng_ext_read(EXT_FILES + w * EXT_FILE_PAGES + (at >> 14), at & 0x3FFF); }
static void written_put(int w, uint32_t at, uint8_t v)
{
    if (at >= EXT_FILE_PAGES * 0x4000u) { fprintf(stderr, "dos: %s is over 64 KB\n", M.wfile[w].name); exit(1); }
    eng_ext_write(EXT_FILES + w * EXT_FILE_PAGES + (at >> 14), at & 0x3FFF, v);
    if (at >= M.wfile[w].size) M.wfile[w].size = at + 1;
}

static int written_new(const char *name)
{
    int w = written_find(name);
    for (int i = 0; w < 0 && i < ENG_WFILES; i++) if (!M.wfile[i].name[0]) w = i;
    if (w < 0) { fprintf(stderr, "dos: too many files written\n"); exit(1); }
    memset(&M.wfile[w], 0, sizeof M.wfile[w]);
    snprintf(M.wfile[w].name, sizeof M.wfile[w].name, "%.12s", name);
    return w;
}

/* a DOS handle for name, or minus the DOS error */
static int file_open(const char *name, int write, int create)
{
    int k = 5;
    while (k < ENG_HANDLES && M.handle[k].kind) k++;
    if (k == ENG_HANDLES) return -4;
    int w = create ? written_new(name) : written_find(name);
    if (w < 0) {
        int h = host_find(name);
        if (h < 0) return -2;
        if (!write) { M.handle[k] = (EngHandle){ 1, h, 0 }; return k; }
        w = written_new(name);
        for (uint32_t i = 0; i < host[h].size; i++) written_put(w, i, host[h].data[i]);
    }
    M.handle[k] = (EngHandle){ 2, w, 0 };
    return k;
}

static EngHandle *file_get(uint16_t h) { return h < ENG_HANDLES && M.handle[h].kind ? &M.handle[h] : NULL; }
static uint32_t file_size(const EngHandle *h) { return h->kind == 1 ? host[h->file].size : M.wfile[h->file].size; }

int eng_dos_save_written(const char *dir)
{
    int n = 0;
    for (int w = 0; w < ENG_WFILES; w++) if (M.wfile[w].name[0]) {
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", dir, M.wfile[w].name);
        FILE *f = fopen(path, "wb");
        if (!f) { perror(path); continue; }
        for (uint32_t i = 0; i < M.wfile[w].size; i++) fputc(written_get(w, i), f);
        fclose(f); n++;
    }
    return n;
}

/* ---- DOS ---- */
/* a flag of the caller's, which the interrupt pushed */
static void caller_flag(uint16_t flag, int on)
{
    uint32_t a = LIN(cpu.s[SS], cpu.r[SP] + 4);
    ww(a, on ? rw(a) | flag : rw(a) & ~flag);
}
static void result(int err, uint16_t v) { cpu.r[AX] = err ? err : v; caller_flag(F_CF, err); }

static void dos_name(char *out, size_t n)       /* the name at ds:dx, without its path */
{
    size_t k = 0;
    for (uint32_t a = LIN(cpu.s[DS], cpu.r[DX]); rb(a); a++) {
        char c = rb(a);
        if (c == '\\' || c == '/' || c == ':') k = 0;
        else if (k + 1 < n) out[k++] = c;
    }
    out[k] = 0;
}

static void dos(void)
{
    char name[64];
    uint16_t seg = 0, largest;
    EngHandle *h;
    uint32_t a = LIN(cpu.s[DS], cpu.r[DX]);
    if (eng_dos_trace) fprintf(eng_dos_trace, "[frame %llu] int 21h ax=%04X bx=%04X cx=%04X dx=%04X ds=%04X es=%04X\n",
        (unsigned long long)M.frame_no, cpu.r[AX], cpu.r[BX], cpu.r[CX], cpu.r[DX], cpu.s[DS], cpu.s[ES]);
    switch (AH) {
    case 0x02: print(cpu.r[DX] & 0xFF); break;
    case 0x09: while (rb(a) != '$') print(rb(a++)); break;
    case 0x19: AL = 2; break;                   /* drive C */
    case 0x25: ww(AL * 4, cpu.r[DX]); ww(AL * 4 + 2, cpu.s[DS]); break;
    case 0x30: cpu.r[AX] = 0x0005; cpu.r[BX] = cpu.r[CX] = 0; break;    /* DOS 5.0 */
    case 0x35: { int n = AL; cpu.r[BX] = rw(n * 4); cpu.s[ES] = rw(n * 4 + 2); break; }
    case 0x3C: case 0x3D: {
        dos_name(name, sizeof name);
        if (strlen(name) > 12) { result(2, 0); break; }
        int k = file_open(name, AH == 0x3C || (AL & 3), AH == 0x3C);
        if (k < 0) fprintf(stderr, "dos: no file %s\n", name);
        result(k < 0 ? -k : 0, k < 0 ? 0 : k);
        break; }
    case 0x3E:
        if (!(h = file_get(cpu.r[BX]))) { result(6, 0); break; }
        if (h->kind == 2 && eng_dos_on_written) eng_dos_on_written();
        memset(h, 0, sizeof *h); caller_flag(F_CF, 0); break;
    case 0x3F: {
        if (!(h = file_get(cpu.r[BX]))) { result(6, 0); break; }
        uint32_t left = file_size(h) > h->pos ? file_size(h) - h->pos : 0;
        uint16_t n = left < cpu.r[CX] ? left : cpu.r[CX];
        for (uint16_t i = 0; i < n; i++, h->pos++)
            wb(LIN(cpu.s[DS], cpu.r[DX] + i), h->kind == 1 ? host[h->file].data[h->pos] : written_get(h->file, h->pos));
        result(0, n); break; }
    case 0x40:
        if (cpu.r[BX] == 1 || cpu.r[BX] == 2) { for (uint16_t i = 0; i < cpu.r[CX]; i++) print(rb(LIN(cpu.s[DS], cpu.r[DX] + i))); result(0, cpu.r[CX]); break; }
        if (!(h = file_get(cpu.r[BX]))) { result(6, 0); break; }
        if (h->kind != 2) { result(5, 0); break; }
        for (uint16_t i = 0; i < cpu.r[CX]; i++) written_put(h->file, h->pos++, rb(LIN(cpu.s[DS], cpu.r[DX] + i)));
        result(0, cpu.r[CX]); break;
    case 0x42: {
        if (!(h = file_get(cpu.r[BX]))) { result(6, 0); break; }
        uint32_t off = (uint32_t)cpu.r[CX] << 16 | cpu.r[DX];
        h->pos = off + (AL == 1 ? h->pos : AL == 2 ? file_size(h) : 0);
        cpu.r[DX] = h->pos >> 16; result(0, h->pos & 0xFFFF); break; }
    case 0x48:
        if (block_alloc(cpu.r[BX], &seg, &largest)) result(0, seg);
        else { cpu.r[BX] = largest; result(8, 0); }
        break;
    case 0x49: if (block_free(cpu.s[ES])) caller_flag(F_CF, 0); else result(9, 0); break;
    case 0x4C: M.exited = 1 + AL; cpu.halted = 1; break;
    case 0x59: cpu.r[AX] = 2; cpu.r[BX] = 0x0803; ((uint8_t *)&cpu.r[CX])[1] = 2; break;
    default: fprintf(stderr, "int 21h ah=%02X from %04X:%04X\n", AH, rw(LIN(cpu.s[SS], cpu.r[SP] + 2)), rw(LIN(cpu.s[SS], cpu.r[SP])));
    }
}

/* ---- BIOS ---- */
static void keyboard_irq(void)                  /* the game replaces this one while it runs */
{
    uint8_t sc = eng_port_in(0x60);
    if (!(sc & 0x80) && M.bk_n < 16) M.bios_keys[M.bk_n++] = sc << 8;
    eng_pic_out(0x20, 0x20);
}

static void keyboard_bios(void)
{
    if (AH == 0) {
        if (!M.bk_n) { cpu.ip -= 2; cpu.flags |= F_IF; return; }        /* wait, with interrupts on */
        cpu.r[AX] = M.bios_keys[0]; memmove(M.bios_keys, M.bios_keys + 1, --M.bk_n * sizeof *M.bios_keys);
    } else if (AH == 1) {
        if (M.bk_n) cpu.r[AX] = M.bios_keys[0];
        caller_flag(F_ZF, !M.bk_n);
    }
}

static void clock_bios(void)
{
    switch (AH) {
    case 0: cpu.r[CX] = rw(0x46E); cpu.r[DX] = rw(0x46C); AL = 0; break;
    case 2: cpu.r[CX] = 0x1200; cpu.r[DX] = 0; caller_flag(F_CF, 0); break;             /* always 12:00 */
    case 4: cpu.r[CX] = 0x1993; cpu.r[DX] = 0x0908; caller_flag(F_CF, 0); break;        /* 8 September 1993 */
    }
}

static void service(int n)
{
    switch (n) {
    case 0x08: { uint32_t t = (rw(0x46C) | (uint32_t)rw(0x46E) << 16) + 1; ww(0x46C, t); ww(0x46E, t >> 16); eng_pic_out(0x20, 0x20); break; }
    case 0x09: keyboard_irq(); break;
    case 0x0A: case 0x0B: case 0x0C: case 0x0D: case 0x0E: case 0x0F: eng_pic_out(0x20, 0x20); break;
    case 0x10: eng_vga_bios(); break;
    case 0x16: keyboard_bios(); break;
    case 0x1A: clock_bios(); break;
    case 0x21: dos(); break;
    case 0x2F:
        if (cpu.r[AX] == 0x4300 && !M.no_xms) AL = 0x80;
        else if (cpu.r[AX] == 0x4310) { cpu.s[ES] = 0xF000; cpu.r[BX] = XMS_ENTRY; }
        break;
    case 0x67: eng_ems_call(); break;
    case STUB_XMS: eng_xms_call(); break;
    default: fprintf(stderr, "int %02Xh ax=%04X from %04X:%04X\n", n, cpu.r[AX], rw(LIN(cpu.s[SS], cpu.r[SP] + 2)), rw(LIN(cpu.s[SS], cpu.r[SP])));
    }
}

/* ---- one step ---- */
void (*eng_interpreter)(void);

static uint16_t pop(void) { uint16_t v = rw(LIN(cpu.s[SS], cpu.r[SP])); cpu.r[SP] += 2; return v; }

void eng_step(void)
{
    if (cpu.s[CS] >= 0xE000) {
        uint32_t a = LIN(cpu.s[CS], cpu.ip);
        uint8_t op = M.mem[a];
        M.icount++;
        if (op == 0x0F) { cpu.ip += 2; service(M.mem[a + 1]); return; }
        if (op == 0xCF || op == 0xCB) {
            cpu.ip = pop(); cpu.s[CS] = pop();
            if (op == 0xCF) cpu.flags = (pop() & 0x0FD5) | 0xF002;
            return;
        }
        fprintf(stderr, "in the ROM at %04X:%04X\n", cpu.s[CS], cpu.ip);
        exit(3);
    }
    if (eng_interpreter) { eng_interpreter(); return; }
    /* Without one there are two things left that are not in C: routines that only return, and the
       jumps to `fatal`, which stops with a message: push cs, call, and the message's number */
    const uint32_t a = LIN(cpu.s[CS], cpu.ip);
    M.icount++;
    if (M.mem[a] == 0xC3) { cpu.ip = pop(); return; }
    if (M.mem[a] == 0x0E && M.mem[a + 1] == 0xE8) { cpu.r[DX] = rw(a + 4); cpu.ip = 0x3E; return; }
    fprintf(stderr, "original code reached at %04X:%04X, and there is no interpreter\n", cpu.s[CS], cpu.ip);
    exit(3);
}
