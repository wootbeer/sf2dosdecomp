/* regs/spr.c - the routines of objects.h as the original calls them, and how they call the original's, which are
 * found by their address. si is the object */
#include "../x86.h"
#include "../objects.h"

/* ---- calling by address ---- */

/* ax goes on from one to the next: see run_extra */
void run_object(Object *o)
{
    si = address_of(o);
    call_asm(o->run);
}

/* a routine for each stage */
static void for_stage(uint16_t table)
{
    bx = stage;
    call_asm(V16(table + stage));
}
void stage_moves(void) { const Cpu keep = cpu; for_stage(0x25EA); cpu = keep; }
void stage_ends(void) { const Cpu keep = cpu; for_stage(0x2608); cpu = keep; }
void stage_begins(uint8_t *seconds, uint8_t *ticks)
{
    const Cpu keep = cpu;
    ah = *seconds; al = *ticks;
    for_stage(0x25CC);
    *seconds = ah; *ticks = al;
    cpu = keep;
}

/* a box that is only there for testing */
void test_box(int16_t x, int16_t y, uint16_t wide, uint16_t high)
{
    const Cpu keep = cpu;
    ax = x; bx = y; cx = wide; dx = high; bp = 0x1F1F;
    call_asm(0x18A3);
    cpu = keep;
}

/* ---- spr.c ---- */

// @lift 3A32 near junk dx flags
void regs_obj_init(void) { const Cpu keep = cpu; obj_init(); cpu = keep; }
// @lift 3A81 near junk flags
void regs_obj_close(void) { const Cpu keep = cpu; obj_close(); cpu = keep; }
// @lift 3ACB near junk dx flags
void regs_obj_restart(void) { const Cpu keep = cpu; obj_restart(); cpu = keep; }

/* carry: there was no room */
static void added(Object *o, Cpu before)
{
    cpu = before;
    si = o ? address_of(o) : OBJECTS + 32 * sizeof *o;
    set_cf(!o);
}
// @lift 3ADC near junk zf
void regs_obj_add(void) { added(obj_add(di), cpu); }
// @lift 3AD9 near junk zf
void regs_obj_add_big(void) { const Cpu keep = cpu; added(obj_add_big(di), keep); }
// @lift 3B1D near junk flags
void regs_obj_copy(void) { si = address_of(obj_copy(object(si))); }
// @lift 3B4A near junk flags
void regs_obj_free(void) { const Cpu keep = cpu; obj_free(object(si)); cpu = keep; }
// @lift 3BF3 near junk flags
void regs_obj_forget_behind(void) { obj_forget_behind(); }
// @lift 3C07 near junk ax bx cx dx si di bp es flags
void regs_obj_run_all(void) { const Cpu keep = cpu; obj_run_all(); cpu = keep; }
// @lift 3C46 near junk ax bx cx dx si di bp flags
void regs_obj_sort(void) { obj_sort(); }
// @lift 3C7A near junk ax bx cx dx si di bp es flags
void regs_obj_keep_behind(void) { obj_keep_behind(); }
// @lift 3BA3 near junk flags
void regs_obj_wipe_all(void) { const Cpu keep = cpu; obj_wipe_all(); cpu = keep; }
// @lift 3DEC near junk flags
void regs_obj_unpack(void)
{
    const Cpu keep = cpu;
    uint16_t w, h;
    obj_unpack(si, es, bp, &w, &h);
    cpu = keep;
    bp = es; ax = w; bx = h;
}
// @lift 3E5B near junk si di bp flags
void regs_obj_flip_x(void) { obj_flip_x(es, ax, bx); }
// @lift 3E94 near junk flags
void regs_obj_flip_y(void) { obj_flip_y(es, ax, bx); }
// @lift 3DAA near junk flags
void regs_sprite_draw(void) { const Cpu keep = cpu; sprite_draw(si, cx, dx, bp, ax); cpu = keep; }
// @lift 3D29 near junk ax bx cx dx si di bp es flags
void regs_obj_draw_all(void) { obj_draw_all(); }
// @lift 3B6C near junk flags
void regs_obj_frame(void) { const Cpu keep = cpu; obj_frame(); cpu = keep; }
// @lift 3B89 near junk flags
void regs_obj_frame_no_keep(void) { const Cpu keep = cpu; obj_frame_no_keep(); cpu = keep; }

/* ---- bak.c ---- */

// @lift 401B near junk flags
void regs_back_draw(void) { const Cpu keep = cpu; back_draw(ax, bx); cpu = keep; }
// @lift 3FAB near junk ax bx cx dx si di bp es flags
void regs_back_frame(void) { const Cpu keep = cpu; back_frame(ax, bx); cpu = keep; }
// @lift 3F77 near junk bx cx si flags
void regs_back_palette(void) { const Cpu keep = cpu; back_palette(); cpu = keep; }
// @lift 3F88 near junk ax bx cx dx si di bp es flags
void regs_back_close(void) { const Cpu keep = cpu; back_close(); cpu = keep; }
// @lift 3F28 near junk ax bx cx dx si di bp es flags
void regs_back_load(void) { back_load(ax); }
