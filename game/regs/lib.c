/* regs/lib.c - the routines of lib.h as the original calls them: with their values in registers, and what they give
 * back in registers and flags. The checks compare these with the original (docs/CONVERTING.md) */
#include "../x86.h"
#include "../lib_own.h"

#define LONG(high, low) ((uint32_t)(high) << 16 | (low))

/* ---- dosfile.c: DOS has left the registers as the original does ---- */

// @lift 1470 near junk zf
void regs_file_open(void) { file_open(dx); }
// @lift 1476 near junk zf
void regs_file_create(void) { const uint16_t c = cx; file_create(dx); cx = c; }
// @lift 147F near junk zf
void regs_file_read(void) { file_read(bx, dx, ax, cx); }
// @lift 148A near junk zf
void regs_file_write(void) { file_write(bx, dx, ax, cx); }
// @lift 1495 near junk zf
void regs_file_close(void) { file_close(bx); }
// @lift 14D6 near junk zf
void regs_file_seek(void) { const uint16_t d = dx; file_seek(bx, LONG(cx, dx)); dx = d; }
// @lift 14C8 near junk zf
void regs_file_tell(void) { const uint16_t c = cx; file_tell(bx); cx = c; }
// @lift 149A near junk zf
void regs_file_size(void)
{
    const uint16_t c = cx;
    const uint32_t size = file_size(bx);
    ax = size; dx = size >> 16; cx = c;
}
// @lift 14DE near junk zf
void regs_dos_alloc(void)
{
    const uint16_t b = bx;
    dos_alloc(LONG(dx, ax));
    bx = b;
}
// @lift 14FF near junk zf
void regs_dos_free(void) { dos_free(es); }

/* ---- mem.c ---- */

// @lift 3248 near junk flags
void regs_mem_block_pages(void) { cx = mem_block_pages(bx); }
// @lift 3242 near junk flags
void regs_mem_block(void) { bx = es - 0xA000; cx = mem_block_pages(bx); }

/* a block, and carry if there is none */
static void block_is(Cpu before, uint16_t block)
{
    const uint16_t why = ax;            /* what DOS said */
    cpu = before;
    ax = block ? block : why;
    set_cf(!block);
}
// @lift 3054 near junk zf
void regs_mem_alloc_paged(void) { const uint16_t a = ax; block_is(cpu, mem_alloc_paged(a)); }
// @lift 3023 near junk zf
void regs_mem_alloc(void) { const Cpu c = cpu; block_is(c, mem_alloc(LONG(dx, ax))); }
// @lift 30C8 near junk zf
void regs_mem_alloc_evict(void)
{
    const Cpu c = cpu;
    const uint16_t block = mem_alloc_evict(LONG(dx, ax));
    if (!block) ax = c.r[AX];
    block_is(c, block);
}
// @lift 30F5 near junk zf
void regs_mem_free_paged(void) { mem_free_paged(es); set_cf(0); }
// @lift 30E1 near junk zf
void regs_mem_free(void) { set_cf(!mem_free(es)); }
// @lift 31FB near junk flags
void regs_mem_take_buffer(void) { ax = mem_take_buffer(bx); }
// @lift 321E near junk flags
void regs_mem_give_buffer(void) { ax = mem_give_buffer(bx); }
// @lift 33CA near junk ax bx dx flags
void regs_ems_show(void)
{
    const Cpu keep = cpu;
    const uint16_t page = bx, at = ems_show(page);
    cpu = keep;
    bp = at; cx = mem_block_pages(page);
}
// @lift 3366 near junk flags
void regs_ems_lock(void) { const Cpu keep = cpu; const uint16_t b = ems_lock(bx); cpu = keep; es = b; }
// @lift 3395 near junk flags
void regs_ems_unlock(void) { const Cpu keep = cpu; ems_unlock(bx, !get_cf()); cpu = keep; }
// @lift 34F4 near junk flags
void regs_xms_lock(void) { const Cpu keep = cpu; const uint16_t b = xms_lock(bx); cpu = keep; es = b; }
// @lift 352D near junk flags
void regs_xms_unlock(void) { const Cpu keep = cpu; xms_unlock(bx, !get_cf()); cpu = keep; }
// @lift 3118 near junk flags
void regs_mem_lock(void) { const Cpu keep = cpu; const uint16_t s = mem_lock(es); cpu = keep; es = s; }
// @lift 310E near junk flags
void regs_mem_lock_ax(void) { const Cpu keep = cpu; const uint16_t s = mem_lock(ax); cpu = keep; ax = s; }
// @lift 314A near junk flags
void regs_mem_unlock_cf(void) { const Cpu keep = cpu; mem_unlock(es, !get_cf()); cpu = keep; }
// @lift 3149 near junk flags
void regs_mem_unlock(void) { const Cpu keep = cpu; mem_unlock(es, CHANGED); cpu = keep; }
// @lift 3138 near junk flags
void regs_mem_unlock_same_ax(void) { const Cpu keep = cpu; mem_unlock(ax, NOT_CHANGED); cpu = keep; }
// @lift 3141 near junk flags
void regs_mem_unlock_ax(void) { const Cpu keep = cpu; mem_unlock(ax, CHANGED); cpu = keep; }

/* ---- res.c and dec.c ---- */

// @lift 398F near junk flags
void regs_res_entry(void) { di = res_entry(si); es = res_table; }
// @lift 36F0 near junk flags
void regs_res_load(void) { const Cpu keep = cpu; res_load(si); cpu = keep; }
// @lift 3846 near junk flags
void regs_res_free_entry(void) { const Cpu keep = cpu; res_free_entry(di); cpu = keep; }
// @lift 37AF near junk flags
void regs_res_remove(void) { const Cpu keep = cpu; res_remove(si); cpu = keep; }
// @lift 37C8 near junk zf
void regs_res_evict(void) { const Cpu keep = cpu; const int one = res_evict(ax); cpu = keep; set_cf(!one); }
// @lift 3867 near junk flags
void regs_res_free_all(void) { const Cpu keep = cpu; res_free_all(); cpu = keep; }
// @lift 3880 near junk flags
void regs_res_free_most(void) { const Cpu keep = cpu; res_free_most(); cpu = keep; }
// @lift 38E4 near junk flags
void regs_res_open(void)
{
    const Cpu keep = cpu;
    const uint16_t seg = res_open(si);
    cpu = keep;
    if ((int16_t)si <= 0) es = seg;
}
// @lift 391C near junk flags
void regs_res_close(void) { const Cpu keep = cpu; res_close(si); cpu = keep; }
// @lift 3960 near junk flags
void regs_res_keep(void) { res_keep(si); }
// @lift 38A0 near junk flags
void regs_res_load_list(void) { const Cpu keep = cpu; res_load_list(di); cpu = keep; }
// @lift 38B3 near junk flags
void regs_res_remove_list(void) { const Cpu keep = cpu; res_remove_list(di); cpu = keep; }
// @lift 38C6 near junk flags
void regs_res_load_some(void) { const Cpu keep = cpu; res_load_some(di, cx); cpu = keep; cx = 0; }
// @lift 38D5 near junk flags
void regs_res_remove_some(void) { const Cpu keep = cpu; res_remove_some(di, cx); cpu = keep; cx = 0; }
// @lift 3974 near junk flags
void regs_res_copy(void) { const Cpu keep = cpu; res_copy(si, ax, cx); cpu = keep; }
// @lift 874A near junk flags
void regs_dec_init(void) { const Cpu keep = cpu; dec_init(); cpu = keep; }
// @lift 8788 near junk ax flags
void regs_dec_close(void) { const Cpu keep = cpu; dec_close(); cpu = keep; }
// @lift 8850 near junk ax bx cx dx si bp flags
void regs_dec_lzw(void) { di = dec_lzw(ds, es, di); }
// @lift 87C7 near junk ax bx cx dx si flags
void regs_dec_load_lzw(void) { const Cpu keep = cpu; dec_load_lzw(di, bx); cpu = keep; }
// @lift 87B6 near junk ax bx cx dx si flags
void regs_dec_load(void) { const Cpu keep = cpu; dec_load(al, di, bx); cpu = keep; }

/* ---- gfx.c ---- */

// @lift 17A6 near junk flags
void regs_gfx_clear(void) { gfx_clear(al); }
// @lift 20B9 near junk flags
void regs_gfx_mark(void) { gfx_mark(cx, di, dx, bx); }
// @lift 20A5 near junk flags
void regs_gfx_mark_box(void) { gfx_mark(ax, bx, cx, dx); }
// @lift 2014 near junk zf
/* carry: none of it is inside, and then ax or bx may have been changed */
void regs_gfx_clip(void)
{
    Part p;
    bp = 0;
    set_cf(!gfx_clip(cx, dx, ax, bx, si, &p));
    if (!get_cf()) { ax = p.at; cx = p.x; di = p.y; dx = p.w; bx = p.h; si = p.from; bp = p.skip; }
    else if ((int16_t)cx < (int16_t)clip_x1 && (int16_t)dx < (int16_t)clip_y1) {
        if ((int16_t)(cx + ax) <= (int16_t)clip_x0) ax += cx; else bx += dx;
    }
}
// @lift 185C near junk flags
void regs_gfx_box(void) { gfx_box(ax, bx, cx, dx, bp); }
// @lift 1921 near junk flags
void regs_gfx_plot(void) { gfx_plot(cx, dx, al); }
/* the steps: bx:ax across, cx:dx down, bp of them */
static void steps_are(Steps s) { ax = s.x; bx = s.x >> 16; dx = s.y; cx = s.y >> 16; bp = s.count; }
// @lift 7F68 near junk flags
void regs_gfx_line_steps(void) { steps_are(gfx_line_steps(ax, bx, cx, dx)); }
// @lift 7F64 near junk flags
void regs_gfx_line_steps_from_0(void) { steps_are(gfx_line_steps(0, 0, cx, dx)); }
// @lift 18D2 near junk flags
void regs_gfx_line(void) { gfx_line(ax, bx, cx, dx, bp); }
// @lift 1B65 near junk flags
void regs_pal_show(void) { pal_show(bx, cx); }
// @lift 1B14 near junk flags
void regs_pal_dim(void) { pal_dim(bx, cx, dl); }
// @lift 1AF9 near junk flags
void regs_pal_keep_and_dim(void) { pal_keep_and_dim(bx, cx, dl); }
// @lift 1970 near junk flags
void regs_pal_load(void) { const Cpu keep = cpu; pal_load(si, bx, cx); cpu = keep; }
// @lift 199C near junk flags
void regs_pal_grey(void) { pal_grey(bx, cx); }
// @lift 19FD near junk flags
void regs_pal_fade_in(void) { pal_fade_in(ax); }
// @lift 1A88 near junk flags
void regs_pal_fade_out(void) { pal_fade_out(ax); }
// @lift 19E1 near junk flags
void regs_pal_fade_in_all(void) { pal_fade_in_all(ax); }
// @lift 1A4D near junk flags
void regs_pal_fade_out_all(void) { pal_fade_out_all(ax); }
// @lift 1A5D near junk flags
void regs_pal_fade_out_part(void) { pal_fade_out_part(bx, cx, ax); }
// @lift 1EFE near junk ax bx cx dx si di bp es flags
void regs_gfx_draw_solid(void) { gfx_draw_solid(es, si, cx, dx, ax, bx); }
// @lift 1E28 near junk ax bx cx dx si di bp es flags
void regs_gfx_draw(void) { gfx_draw(es, si, cx, dx, ax, bx); }
// @lift 1CB2 near junk ax bx cx dx si di bp es flags
/* the original has another for those up to 16 wide */
void regs_gfx_draw_small(void) { gfx_draw(es, si, cx, dx, ax, bx); }
// @lift 1FB3 near junk si di bp zf
/* what is inside: ax, bx its size, cx, dx where. Carry: nothing is */
void regs_gfx_grab(void)
{
    Part p;
    if (gfx_grab(es, si, cx, dx, ax, bx, &p)) { ax = p.w; bx = p.h; cx = p.x; dx = p.y; set_cf(0); }
    else regs_gfx_clip();
}
// @lift 1E9B near junk flags
void regs_gfx_draw_res(void) { const Cpu keep = cpu; gfx_draw_res(si, cx, dx, ax, bx); cpu = keep; }

/* ---- fnt.c ---- */

// @lift 1708 near junk flags
void regs_font_find(void) { di = font_find(di); }
static void font_is(Font f) { ax = f.wide; bx = f.high; cx = f.char_size; dl = f.first; si = f.res; }
// @lift 16F0 near junk flags
void regs_font_info(void) { font_is(font_info(di)); }
// @lift 16E8 near junk flags
void regs_font_info_bp(void) { font_is(font_info(bp)); }
// @lift 150D near junk flags
void regs_font_char(void) { const Cpu keep = cpu; const uint16_t x = font_char(al, cx, dx, bp); cpu = keep; cx = x; }
// @lift 1507 near
void regs_font_text(void)
{
    const Cpu keep = cpu;
    const uint16_t x = font_text(si, cx, dx, bp);
    cpu = keep;
    cx = x; si += text_length(si) + 1; al = 0;
    flags_logic(0);                     /* something looks at them later */
}
// @lift 15D7 near junk zf
void regs_str_add(void) { const uint16_t s = str_add(si, cx, dx, bp); if (s) ax = s; set_cf(!s); }
// @lift 160A near junk ax flags
void regs_str_free(void) { const Cpu keep = cpu; str_free(di); cpu = keep; }
// @lift 1584 near junk ax flags
void regs_str_init(void) { const Cpu keep = cpu; str_init(); cpu = keep; }
// @lift 161F near junk flags
void regs_str_remove(void) { str_remove(ax); }
// @lift 15B8 near junk ax flags
void regs_str_close(void) { const Cpu keep = cpu; str_close(); cpu = keep; }
// @lift 1628 near junk ax bx cx dx si di bp es flags
void regs_str_draw_all(void) { str_draw_all(); }
// @lift 16A0 near junk ax bx cx dx si di bp es flags
void regs_str_wipe_all(void) { str_wipe_all(); }

/* ---- extras.c ---- */

/* its address stays in ax, and gets into p_last_move (fgt.c) of a player who is not the computer */
void run_extra(uint16_t routine) { ax = routine; call_asm(routine); }

// @lift 4093 near junk zf
void regs_extras_add(void) { const uint16_t e = extras_add(ax); if (e) ax = e; set_cf(!e); }
// @lift 40B0 near junk bx dx di bp es flags
void regs_extras_draw(void) { const Cpu keep = cpu; extras_draw(); cpu = keep; }
// @lift 40D2 near junk bx dx di bp es flags
void regs_extras_restore(void) { const Cpu keep = cpu; extras_restore(); cpu = keep; }

static int size_of(uint16_t *w, uint16_t *h)
{
    const Cpu keep = cpu;
    const int too_big = sprite_size(si, w, h);
    cpu = keep;
    return too_big;
}
// @lift 3F05 near junk zf
void regs_sprite_size(void) { uint16_t w, h; const int big = size_of(&w, &h); ax = w; bx = h; set_cf(big); }
// @lift 3EF9 near junk zf
void regs_sprite_size_cx(void) { uint16_t w, h; const int big = size_of(&w, &h); cx = w; dx = h; set_cf(big); }

/* ---- util.c ---- */

// @lift 7F49 near junk cf
void regs_rand_next(void) { ax = rand_next(); set_zf(!ax); }
// @lift 814F near junk flags
void regs_map_set(void) { map_set(es, di, bx); }
// @lift 8166 near
void regs_map_clear(void) { flags_logic(map_clear(es, di, bx)); }
// @lift 817F near
void regs_map_test(void) { flags_logic(map_test(es, di, bx)); }
// @lift 8196 near junk flags
void regs_mem_clear(void) { mem_clear(es, di, cx); }
// @lift 813F near junk flags
/* dx:ax / bx: the quotient in dx:ax, the remainder in cx. In C that is a line, where it is needed */
void regs_divide32(void) { const uint32_t n = LONG(dx, ax); ax = n / bx; dx = n / bx >> 16; cx = n % bx; }
// @lift 7FDA near junk flags
void regs_num_to_text(void) { num_to_text(LONG(dx, ax), cx, di); }
// @lift 7EF2 near junk flags
void regs_text_length(void) { cx = text_length(si); }
// @lift 7F01 near junk flags
void regs_text_copy(void) { const uint16_t end = text_copy(si, di); si += end - di + 1; di = end + 1; }
// @lift 8044 near junk bx cx dx flags
void regs_angle_eighth(void) { if (dx) ax = angle_eighth(cx, dx); }
// @lift 8018 near junk bx cx dx flags
void regs_angle(void) { ax = angle(cx, dx); }
// @lift 8075 near junk flags
void regs_sine(void) { ax = sine(bx); }
// @lift 80D8 near junk flags
void regs_cosine(void) { ax = cosine(bx); }

/* ---- clk.c ---- */

// @lift 2AF2 near junk flags
void regs_countdown_start(void) { countdown_start(ax); }
// @lift 2AA7 near nocheck
void regs_frame_wait(void) { frame_wait(); al = frame_ticks; flags_cmp(al, 5); }
// @lift 70F8 near junk flags
void regs_clock_set(void) { clock_set(ah, al); }
