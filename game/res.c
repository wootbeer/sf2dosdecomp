/* res.c - resources: loaded when they are asked for, and let go when memory runs out. A resource's
 * number is negative: -1 is the first in INDEX.SF2 */
#include "x86.h"

#define res_table V16(0x19C2)           /* segment of the entries, 11 bytes each */
#define res_count V16(0x19C4)
#define res_clock V32(0x19C6)           /* goes up with each timer interrupt */
#define ENTRY 11
#define e_seg(e) M16(es, e)             /* the memory it is in */
#define E_USED 2                        /* when it was last used, 3 bytes */
#define E_PLACE 5                       /* where in its file, 3 bytes */
#define E_SIZE 8                        /* in the file */
#define E_FLAGS 10
enum { RES_PACKED = 3, RES_LOADED = 4, RES_KEEP = 8, RES_FILE = 0x70, RES_IS_OPEN = 0x80 };

static uint8_t flags_of(uint16_t e) { return M8(es, e + E_FLAGS); }
static void set_flags(uint16_t e, uint8_t f) { SET8(es, e + E_FLAGS, f); }

static void now_used(uint16_t e)
{
    uint32_t t = res_clock;
    SET16(es, e + E_USED, t);
    SET8(es, e + E_USED + 2, t >> 16);
}

// @lift 36E5 near
/* each timer interrupt */
void res_tick(void)
{
    uint32_t t = res_clock;
    res_clock = t + 1;
    set_cf(t == 0xFFFFFFFF);
    set_zf((t + 1) >> 16 == 0);
}

// @lift 398F near junk flags
/* es:di: the entry of the resource si */
void res_entry(void)
{
    di = (uint16_t)~si * ENTRY;
    es = res_table;
}

// @lift 36F0 near junk flags
/* load the resource si, if it is not (_resLoad) */
void res_load(void)
{
    if (!si) fatal(0x36F6);
    if ((int16_t)si > 0) return;
    Cpu keep = cpu;
    res_entry();
    uint8_t f = flags_of(di);
    if (!(f & RES_LOADED)) {
        V8(0x1A5B) = 0xFF;
        uint16_t file = V16(0x19DB + (f & RES_FILE) + 0xE);
        V16(0x19C0) = file;
        bx = file;
        cx = M8(es, di + E_PLACE + 2); dx = M16(es, di + E_PLACE);
        file_seek();
        if (get_cf()) fatal(0x3742);
        al = f & RES_PACKED;
        if (al) {
            bx = file;
            dec_load();
        } else {
            dx = 0; ax = M16(es, di + E_SIZE);
            mem_alloc_evict();
            if (get_cf()) fatal(0x3764);
            SET16(es, di, ax);
            mem_lock_ax();
            dx = ax; ax = 0;
            bx = file; cx = M16(es, di + E_SIZE);
            file_read();
            if (get_cf()) fatal(0x3781);
            ax = e_seg(di);
            mem_unlock_ax();
        }
        set_flags(di, flags_of(di) | RES_LOADED);
        now_used(di);
        V8(0x1A5B) = 0;
    }
    cpu = keep;
}

// @lift 3846 near junk flags
/* free the memory of the entry es:di */
void res_free_entry(void)
{
    if (!(flags_of(di) & RES_LOADED)) return;
    uint16_t a = ax, e = es;
    es = e_seg(di);
    mem_free();
    es = e; ax = a;
    SET16(es, di, 0);
    set_flags(di, flags_of(di) & ~(RES_KEEP | RES_LOADED));
}

// @lift 37AF near junk flags
/* let go of the resource si (_resRemove) */
void res_remove(void)
{
    if (!si) fatal(0x37B5);
    if ((int16_t)si > 0) return;
    uint16_t d = di, e = es;
    res_entry();
    res_free_entry();
    di = d; es = e;
}

// @lift 37C8 near junk zf
/* free the resource not used for longest, to make room for ax bytes. Carry: there is none */
void res_evict(void)
{
    Cpu keep = cpu;
    uint32_t oldest = 0xFFFFFF;
    uint16_t found = 0xFFFF;
    es = res_table;
    for (uint16_t e = 0, n = res_count; n; n--, e += ENTRY) {
        if ((flags_of(e) & (RES_LOADED | RES_KEEP | RES_IS_OPEN)) != RES_LOADED) continue;
        uint32_t used = M16(es, e + E_USED) | (uint32_t)M8(es, e + E_USED + 2) << 16;
        if (used >= oldest) continue;
        /* freeing a paged block is no help if the new one can't go there */
        if (e_seg(e) >= 0xA000 && (V8(0x19B2) != 0xFF || keep.r[AX] > 0x3000)) continue;
        oldest = used;
        found = e;
    }
    if (found != 0xFFFF) { di = found; res_free_entry(); }
    cpu = keep;
    set_cf(found == 0xFFFF);
}

static void free_all(int kept_too)
{
    uint16_t d = di, e = es;
    es = res_table;
    di = 0;
    for (uint16_t n = res_count; n; n--, di += ENTRY)
        if (kept_too || !(flags_of(di) & RES_KEEP)) res_free_entry();
    di = d; es = e;
}

// @lift 3867 near junk flags
void res_free_all(void) { free_all(1); }

// @lift 3880 near junk flags
/* all but those marked to keep */
void res_free_most(void) { free_all(0); }

// @lift 38E4 near junk flags
/* es: the memory of the resource si, to use until it is closed (_resOpen) */
void res_open(void)
{
    if (!si) fatal(0x38EA);
    if ((int16_t)si > 0) return;
    uint16_t d = di;
    res_entry();
    if (flags_of(di) & RES_IS_OPEN) fatal(0x38FF);
    if (!(flags_of(di) & RES_LOADED)) res_load();
    set_flags(di, flags_of(di) | RES_IS_OPEN);
    es = e_seg(di);
    mem_lock();
    di = d;
}

// @lift 391C near junk flags
/* (_resClose) */
void res_close(void)
{
    if (!si) fatal(0x3922);
    if ((int16_t)si > 0) return;
    uint16_t a = ax, d = di, e = es;
    res_entry();
    if (!(flags_of(di) & RES_IS_OPEN)) fatal(0x393A);
    ax = e_seg(di);
    mem_unlock_same_ax();
    now_used(di);
    set_flags(di, flags_of(di) & ~RES_IS_OPEN);
    ax = a; di = d; es = e;
}

// @lift 3960 near junk flags
/* keep the resource si in memory, if it is there */
void res_keep(void)
{
    uint16_t d = di, e = es;
    res_entry();
    if (flags_of(di) & RES_LOADED) set_flags(di, flags_of(di) | RES_KEEP);
    di = d; es = e;
}

/* do something with each resource of the list at di, which ends with 0 */
static void each_listed(void (*what)(void))
{
    uint16_t d = di, s = si;
    for (; (si = V16(di)) != 0; di += 2) what();
    flags_logic(0);
    di = d; si = s;
}

// @lift 38A0 near
void res_load_list(void) { each_listed(res_load); }

// @lift 38B3 near
void res_remove_list(void) { each_listed(res_remove); }

/* the same with the cx resources at di */
static void each_of(void (*what)(void))
{
    uint16_t d = di, s = si;
    do {
        si = V16(di);
        what();
        di += 2;
    } while (--cx);
    di = d; si = s;
}

// @lift 38C6 near junk flags
void res_load_some(void) { each_of(res_load); }

// @lift 38D5 near junk flags
void res_remove_some(void) { each_of(res_remove); }

// @lift 3974 near junk flags
/* copy the resource si (cx bytes) to segment ax */
void res_copy(void)
{
    uint16_t to = ax, e = es;
    res_open();
    for (int i = 0; i < cx; i++) SET8(to, i, M8(es, i));
    es = e;
    res_close();
}
