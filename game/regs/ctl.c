/* regs/ctl.c - the routines of controls.h as the original calls them. A player's controls are at di, his log at di,
 * a joystick at si */
#include "../x86.h"
#include "../controls.h"

#define player_of(controls) ((controls) == CONTROLS_2)

/* ---- keys ---- */

// @lift 2EE6 near junk cf
void regs_key_any(void) { set_zf(!key_any()); }
// @lift 2EF3 near junk flags
void regs_key_clear_all(void) { key_clear_all(); }
// @lift 2F11 near junk cf
void regs_key_pressed(void) { set_zf(!key_pressed(al)); }
// @lift 2F84 near junk zf
/* bx: the scan code. Carry: none */
void regs_key_find(void)
{
    const int key = key_find();
    set_cf(key < 0);
    if (key >= 0) { bx = key; return; }
    bx = 0x16D4 + 0x80;
    al = 0;
}
// @lift 2F25 near junk flags
void regs_key_char(void) { al = key_char(); }

/* ---- the players' controls ---- */

// @lift 4D3D near junk flags
void regs_ctl_clear(void) { ctl_clear(player_of(di)); }
// @lift 4D29 near junk flags
void regs_ctl_stop(void) { ctl_stop(); }
// @lift 4D15 near
void regs_ctl_directions(void) { al = ctl_directions(); flags_logic(al); }
// @lift 4D06 near
void regs_ctl_button(void) { if (ctl_button(player_of(di))) al |= ah; flags_logic(al); }
// @lift 4CE2 near junk ah di
void regs_ctl_buttons_pressed(void) { al = ctl_buttons_pressed(); flags_al(); }
// @lift 4CCA near junk ah di
void regs_ctl_buttons_or_enter(void) { al = ctl_buttons_or_enter(); flags_al(); }
// @lift 4DD5 near junk ax bx cx si flags
void regs_ctl_read(void) { ctl_read(player_of(di)); }
// @lift 4DBD near junk ax bx cx si di flags
void regs_ctl_read_both(void) { ctl_read_both(); }
// @lift 4F15 near
/* kind 0 */
void ctl_none(void) { }
// @lift 4F16 near junk flags
void regs_ctl_read_none(void) { al = 0; }
// @lift 4F19 near
void regs_ctl_read_stick_1(void) { al = ctl_read_stick(0); }
// @lift 4F1D near
void regs_ctl_read_stick_2(void) { al = ctl_read_stick(1); }
// @lift 4F21 near junk bx cx si flags
void regs_ctl_read_keys_1(void) { al = ctl_read_keys(KEYS_1); }
// @lift 4F26 near junk bx cx si flags
void regs_ctl_read_keys_2(void) { al = ctl_read_keys(KEYS_2); }
// @lift 4BE6 near junk zf
void regs_ctl_missing(void) { set_cf(ctl_missing(ax)); }
// @lift 4C04 near junk cx dx flags
void regs_ctl_assign(void) { ctl_assign(al); }
// @lift 4B65 near junk ax bx cx dx flags
void regs_ctl_defaults(void) { ctl_defaults(get_cf()); }
// @lift 4C64 near junk flags
void regs_ctl_reset_keys(void) { ctl_reset_keys(); }

/* ---- the logs ---- */

// @lift 4C42 near junk ax cx di es flags
void regs_log_clear(void) { log_clear(di, ax); }
// @lift 4C27 near junk flags
void regs_log_clear_both(void) { log_clear_both(); }
// @lift 4D72 near junk ax bx cx flags
void regs_log_add(void) { log_add(di == LOG_2, al); }
// @lift 4E1B near junk ax bx dx si di es zf
/* those of the player ah, at si. Carry: number cl */
void regs_ctl_find_special(void)
{
    const int n = ctl_find_special(ah, si);
    cx = n < 0 ? 0 : n;
    set_cf(n >= 0);
}

/* ---- joysticks ---- */
#define stick ((Stick *)&V8(si))

// @lift 2C2A near
void regs_stick_none(void) { stick_none(); }
// @lift 2C30 near junk cx dx flags
void regs_stick_centre(void) { stick_centre(stick); }
// @lift 2D39 near junk ax cx dx bp flags
void regs_stick_place(void) { stick_place(stick); }
// @lift 2D6E near junk ax bx cx dx bp flags
void regs_stick_bits(void) { stick_bits(stick); }
