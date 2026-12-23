/* res.c - resources: everything in the game's data files. They are loaded when they are asked for, and let go of
 * when memory runs out, the ones not used for longest first. A resource's number is negative: -1 is the first in
 * INDEX.SF2. Those above 0 are none, and nothing is done */
#include "memory.h"
#include "lib_own.h"
#include "watch.h"

#define file_now V16(0x19C0)            /* a handle */

/* the table has an entry of 11 bytes for each */
#define ENTRY 11
#define e_seg(e) M16(res_table, e)      /* the memory it is in */
#define set_e_seg(e, v) SET16(res_table, e, v)
#define E_USED 2                        /* when it was last used, 3 bytes */
#define e_used(e) (M16(res_table, (e) + E_USED) | (uint32_t)M8(res_table, (e) + E_USED + 2) << 16)
#define e_place(e) (M16(res_table, (e) + 5) | (uint32_t)M8(res_table, (e) + 7) << 16)   /* in its file */
#define e_size(e) M16(res_table, (e) + 8)       /* in the file */
#define e_flags(e) M8(res_table, (e) + 10)
#define set_e_flags(e, v) SET8(res_table, (e) + 10, v)
enum { RES_PACKED = 3, RES_LOADED = 4, RES_KEEP = 8, RES_FILE = 0x70, RES_IS_OPEN = 0x80 };

#define is_none(res) ((int16_t)(res) > 0)

uint16_t res_entry(uint16_t res) { return (uint16_t)~res * ENTRY; }

static void now_used(uint16_t e)
{
    const uint32_t t = res_clock;
    SET16(res_table, e + E_USED, t);
    SET8(res_table, e + E_USED + 2, t >> 16);
}

// @lift 36E5 near junk flags
/* each timer interrupt */
void res_tick(void) { res_clock++; }

/* ---- loading and letting go ---- */

void res_load(uint16_t res)
{
    if (!res) fatal(0x36F6);            /* Nil ID */
    if (is_none(res)) return;
    const uint16_t e = res_entry(res);
    if (e_flags(e) & RES_LOADED) return;
    res_loading = 0xFF;
    const uint16_t file = V16(FILES + (e_flags(e) & RES_FILE) + 0xE);
    file_now = file;
    if (!file_seek(file, e_place(e))) fatal(0x3742);    /* File position not found */
    const int how = e_flags(e) & RES_PACKED;
    if (how) dec_load(how, e, file);
    else {
        const uint16_t block = mem_alloc_evict(e_size(e));
        if (!block) fatal(0x3764);      /* Out of memory */
        set_e_seg(e, block);
        if (!file_read(file, mem_lock(block), 0, e_size(e))) fatal(0x3781);     /* Can't read resource from data-file */
        mem_unlock(block, CHANGED);
    }
    set_e_flags(e, e_flags(e) | RES_LOADED);
    now_used(e);
    res_loading = 0;
}

void res_free_entry(uint16_t e)
{
    if (!(e_flags(e) & RES_LOADED)) return;
    mem_free(e_seg(e));
    set_e_seg(e, 0);
    set_e_flags(e, e_flags(e) & ~(RES_KEEP | RES_LOADED));
}

void res_remove(uint16_t res)
{
    if (!res) fatal(0x37B5);            /* Nil ID */
    if (!is_none(res)) res_free_entry(res_entry(res));
}

int res_evict(uint16_t bytes)
{
    uint32_t oldest = 0xFFFFFF;
    int found = -1;
    for (uint16_t e = 0, n = res_count; n; n--, e += ENTRY) {
        if ((e_flags(e) & (RES_LOADED | RES_KEEP | RES_IS_OPEN)) != RES_LOADED) continue;
        if (e_used(e) >= oldest) continue;
        /* freeing a paged block is no help if the new one can't go there */
        if (e_seg(e) >= 0xA000 && (use_paged != 0xFF || bytes > BUFFER_SIZE)) continue;
        oldest = e_used(e);
        found = e;
    }
    if (found < 0) return 0;
    res_free_entry(found);
    return 1;
}

static void free_all(int kept_too)
{
    for (uint16_t e = 0, n = res_count; n; n--, e += ENTRY)
        if (kept_too || !(e_flags(e) & RES_KEEP)) res_free_entry(e);
}

void res_free_all(void) { free_all(1); }
void res_free_most(void) { free_all(0); }       /* all but those marked to keep */

/* keep it in memory, if it is there */
void res_keep(uint16_t res)
{
    const uint16_t e = res_entry(res);
    if (e_flags(e) & RES_LOADED) set_e_flags(e, e_flags(e) | RES_KEEP);
}

/* ---- using them ---- */

uint16_t res_open(uint16_t res)
{
    if (!res) fatal(0x38EA);            /* Nil ID */
    if (is_none(res)) return 0;
    const uint16_t e = res_entry(res);
    if (e_flags(e) & RES_IS_OPEN) fatal(0x38FF);        /* Resource already open */
    res_load(res);
    set_e_flags(e, e_flags(e) | RES_IS_OPEN);
    const uint16_t seg = mem_lock(e_seg(e));
    uint32_t size;
    const uint8_t *own = game_own ? game_own(res, &size) : 0;
    if (own) for (uint32_t i = 0; i < size; i++) SET8(seg, i, own[i]);
    return seg;
}

void res_close(uint16_t res)
{
    if (!res) fatal(0x3922);            /* Nil ID */
    if (is_none(res)) return;
    const uint16_t e = res_entry(res);
    if (!(e_flags(e) & RES_IS_OPEN)) fatal(0x393A);     /* Resource not open */
    mem_unlock(e_seg(e), NOT_CHANGED);
    now_used(e);
    set_e_flags(e, e_flags(e) & ~RES_IS_OPEN);
}

void res_copy(uint16_t res, uint16_t to_seg, uint16_t bytes)
{
    const uint16_t from = res_open(res);
    for (int i = 0; i < bytes; i++) SET8(to_seg, i, M8(from, i));
    res_close(res);
}

/* ---- lists of them ---- */
void res_load_list(uint16_t list) { for (; V16(list); list += 2) res_load(V16(list)); }
void res_remove_list(uint16_t list) { for (; V16(list); list += 2) res_remove(V16(list)); }
void res_load_some(uint16_t list, int count) { for (; count; count--, list += 2) res_load(V16(list)); }
void res_remove_some(uint16_t list, int count) { for (; count; count--, list += 2) res_remove(V16(list)); }
