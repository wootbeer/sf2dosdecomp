/* mem.c - memory: from DOS, or in expanded (EMS) or extended (XMS) memory.
 *
 * EMS and XMS are used in pages of 128 bytes. A block there has a segment from A000h up, which is
 * A000h + its first page. To be used it is locked: copied to one of two buffers in DOS memory, whose
 * segment stands in for it. Unlocking copies it back, or not. */
#include "x86.h"

#define PAGE 128
#define PAGED 0xA000                    /* segments from here are pages */
#define page_count V16(0x197C)
#define used_map V16(0x197E)            /* segment of a bit for each page: used */
#define ends_map V16(0x1980)            /* and of one that marks where blocks begin and end */
#define ems_handle V16(0x198A)
#define ems_frame V16(0x198C)           /* segment */
#define has_ems V8(0x19B0)
#define has_xms V8(0x19B1)
#define use_paged V8(0x19B2)            /* FFh: new blocks may be paged */
#define use_paged_kept V8(0x19B3)
#define is_kept V8(0x19B4)

/* the two buffers for locked blocks */
#define BUFFERS 0x1982
#define BUFFER_SIZE 0x3000
#define buffer_seg(b) V16(b)
#define buffer_page(b) V16((b) + 2)     /* whose block is in it, FFFFh: none */

/* ---- where new blocks go ---- */

// @lift 2FF3 near
void mem_dos_only(void) { use_paged = 0; }

// @lift 2FF9 near junk flags
/* keep the choice, until mem_choice_back */
void mem_keep_choice(void)
{
    if (is_kept) return;
    use_paged_kept = use_paged;
    is_kept = 0xFF;
}

// @lift 300E near junk flags
void mem_choice_back(void)
{
    if (is_kept != 0xFF) return;
    use_paged = use_paged_kept;
    is_kept = 0;
}

/* ---- the maps: the first page is the top bit of the first byte ---- */
static int bit(uint16_t map, uint16_t n) { return (M8(map, n >> 3) & 0x80 >> (n & 7)) != 0; }
static void set_bit(uint16_t map, uint16_t n) { SET8(map, n >> 3, M8(map, n >> 3) | 0x80 >> (n & 7)); }
static void clear_bit(uint16_t map, uint16_t n) { SET8(map, n >> 3, M8(map, n >> 3) & ~(0x80 >> (n & 7))); }

/* pages in the block that begins at `page`. A block of one page has its bit clear, a longer one has
 * its first and last bits set */
static uint16_t block_pages(uint16_t page)
{
    uint16_t n = 1;
    if (bit(ends_map, page)) do n++; while (!bit(ends_map, page + n - 1));
    return n;
}

// @lift 3248 near junk flags
/* cx: the pages in the block at page bx */
void mem_block_pages(void) { cx = block_pages(bx); }

// @lift 3242 near junk flags
/* bx: the first page of the block es; cx: how many it has */
void mem_block(void)
{
    bx = es - PAGED;
    cx = block_pages(bx);
}

/* ---- blocks ---- */

// @lift 3054 near junk zf
/* a paged block of ax bytes: its segment in ax */
void mem_alloc_paged(void)
{
    uint16_t pages = (ax + PAGE - 1) / PAGE;
    for (uint16_t first = 0; first < (uint16_t)(page_count - pages); first++) {
        uint16_t n = 0;
        while (n < pages && !bit(used_map, first + n)) n++;
        if (n < pages) continue;
        for (n = 0; n < pages; n++) set_bit(used_map, first + n);
        for (n = 0; n < pages; n++) clear_bit(ends_map, first + n);
        if (pages > 1) { set_bit(ends_map, first); set_bit(ends_map, first + pages - 1); }
        ax = first + PAGED;
        set_cf(0);
        return;
    }
    set_cf(1);
}

// @lift 3023 near junk zf
/* dx:ax bytes: the segment in ax. Carry: there is no room (_memAlloc) */
void mem_alloc(void)
{
    if (dx) fatal(0x3029);
    if (use_paged == 0xFF && ax < BUFFER_SIZE && (has_xms == 0xFF || has_ems == 0xFF)) {
        mem_alloc_paged();
        if (!get_cf()) return;
    }
    dos_alloc();
}

// @lift 30C8 near junk zf
/* the same, but if there is no room, resources not used for longest go first */
void mem_alloc_evict(void)
{
    V16(0x197A) = dx;
    V16(0x1978) = ax;
    for (;;) {
        mem_alloc();
        if (!get_cf()) return;
        dx = V16(0x197A); ax = V16(0x1978);
        res_evict();
        if (get_cf()) return;
    }
}

// @lift 30F5 near junk zf
/* free the paged block es */
void mem_free_paged(void)
{
    uint16_t first = es - PAGED, n = block_pages(first);
    while (n--) clear_bit(used_map, first++);
    set_cf(0);
}

// @lift 30E1 near junk zf
/* free the block es */
void mem_free(void)
{
    if (es < PAGED) dos_free();
    else mem_free_paged();
}

/* ---- locking ---- */

// @lift 31FB near junk flags
/* ax: a free buffer, now for page bx (_memFindFreeBlk) */
void mem_take_buffer(void)
{
    uint16_t b = BUFFERS;
    if (buffer_page(b) != 0xFFFF) b += 4;
    if (buffer_page(b) != 0xFFFF) fatal(0x320F);
    buffer_page(b) = bx;
    ax = buffer_seg(b);
}

// @lift 321E near junk flags
/* ax: the buffer for page bx, free from now on (_memFindOldBlk) */
void mem_give_buffer(void)
{
    uint16_t b = BUFFERS;
    if (buffer_page(b) != bx) b += 4;
    if (buffer_page(b) != bx) fatal(0x3231);
    buffer_page(b) = 0xFFFF;
    ax = buffer_seg(b);
}

static void ems_map_page(uint8_t slot, uint16_t page)
{
    al = slot; ah = 0x44;
    bx = page; dx = ems_handle;
    dos_int(0x67);
    if (ah) fatal(0x3428);
}

// @lift 33CA near junk ax bx dx flags
/* put the block at page bx in the EMS page frame: bp is where in it, cx how many pages */
void ems_show(void)
{
    uint16_t page = bx;
    cx = block_pages(page);
    ems_map_page(0, page / PAGE);
    if (page % PAGE + cx >= PAGE) ems_map_page(1, page / PAGE + 1);
    bp = page % PAGE * PAGE;
}

/* the length and place of the block at page bx, in an XMS move at m */
static void xms_block(uint16_t m, uint16_t place)
{
    V16(m) = block_pages(bx) * PAGE;
    V32(place) = (uint32_t)bx * PAGE;
}

static void xms_move(uint16_t m)
{
    si = m;
    ah = 0xB;
    call_far(M16(lift_code_seg, 0x34F0), M16(lift_code_seg, 0x34EE), 0);
    if (!ax) fatal(0x356E);
}

// @lift 3366 near junk flags
/* copy the block at page bx from EMS to a buffer: es */
void ems_lock(void)
{
    Cpu keep = cpu;
    mem_take_buffer();
    uint16_t buffer = ax;
    ems_show();
    for (int i = 0; i < cx * PAGE; i++) SET8(buffer, i, M8(ems_frame, bp + i));
    cpu = keep;
    es = buffer;
}

// @lift 3395 near junk flags
/* and back. Carry: only let go of the buffer */
void ems_unlock(void)
{
    Cpu keep = cpu;
    mem_give_buffer();
    if (!(keep.flags & F_CF)) {
        uint16_t buffer = ax;
        ems_show();
        for (int i = 0; i < cx * PAGE; i++) SET8(ems_frame, bp + i, M8(buffer, i));
    }
    cpu = keep;
}

// @lift 34F4 near junk flags
/* the same two for XMS */
void xms_lock(void)
{
    Cpu keep = cpu;
    mem_take_buffer();
    uint16_t buffer = ax;
    V16(0x1990 + 0xE) = buffer;
    xms_block(0x1990, 0x1990 + 6);
    xms_move(0x1990);
    cpu = keep;
    es = buffer;
}

// @lift 352D near junk flags
void xms_unlock(void)
{
    Cpu keep = cpu;
    mem_give_buffer();
    if (!(keep.flags & F_CF)) {
        V16(0x19A0 + 8) = ax;
        xms_block(0x19A0, 0x19A0 + 0xC);
        xms_move(0x19A0);
    }
    cpu = keep;
}

// @lift 3118 near junk flags
/* es: where the block es can be used, until it is unlocked */
void mem_lock(void)
{
    if (es < PAGED) return;
    uint16_t b = bx;
    bx = es - PAGED;
    if (has_xms == 0xFF) xms_lock(); else ems_lock();
    bx = b;
}

// @lift 314A near junk flags
/* done with the block es. Carry: it was not changed */
void mem_unlock_cf(void)
{
    if (es < PAGED) return;
    uint16_t b = bx;
    bx = es - PAGED;
    if (has_xms == 0xFF) xms_unlock(); else ems_unlock();
    bx = b;
}

// @lift 3149 near junk flags
/* done with the block es */
void mem_unlock(void)
{
    set_cf(0);
    mem_unlock_cf();
}

// @lift 310E near junk flags
/* the same three for the block ax */
void mem_lock_ax(void)
{
    uint16_t e = es;
    es = ax;
    mem_lock();
    ax = es;
    es = e;
}

// @lift 3138 near junk flags
void mem_unlock_same_ax(void)
{
    uint16_t e = es;
    es = ax;
    set_cf(1);
    mem_unlock_cf();
    es = e;
}

// @lift 3141 near junk flags
void mem_unlock_ax(void)
{
    uint16_t e = es;
    es = ax;
    mem_unlock();
    es = e;
}
