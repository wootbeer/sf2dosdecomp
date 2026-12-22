/* regs/game.c - the routines of gme.h as the original calls them, for the checks. Those marked nocheck wait for the
 * clock or a button, so they run by themselves only when nothing is checked */
#include "../x86.h"
#include "../gme.h"
#include "../opt.h"
#include "../sel.h"

#define player_at(p) ((Player *)&V8(p))
#define side_at(s) ((Side *)&V8(s))
#define LONG(high, low) ((uint32_t)(high) << 16 | (low))
#define KEEP(...) do { const Cpu keep = cpu; __VA_ARGS__; cpu = keep; } while (0)

/* a match: the fighters in ch and cl, the stage in dl and who plays in al */
static Match match(void) { return (Match){ ch, cl, dl, al }; }
static void pressed_is(uint8_t p) { al = p; flags_al(); }

/* ---- gme.c ---- */

// @lift 5DB5 near nocheck
void regs_wait_for(void) { wait_for(ax); }
// @lift 5D83 near nocheck
void regs_pause_for(void) { pressed_is(pause_for(ax)); }
// @lift 59E9 near junk flags
void regs_pal_general(void) { KEEP(pal_general()); }
// @lift 5CFC near nocheck
void regs_credits_screen(void) { pressed_is(credits_screen()); }
// @lift 5DE8 near nocheck
void regs_drugs_screen(void) { pressed_is(drugs_screen()); }
// @lift 5E4A near nocheck
void regs_high_scores_screen(void) { pressed_is(high_scores_screen()); }
// @lift 73B4 near junk ax bx cx dx di flags
void regs_intro_run(void) { intro_run(object(si)); }
// @lift 737E near nocheck
void regs_intro_move(void) { pressed_is(intro_move()); }
// @lift 719F near nocheck
void regs_intro(void) { pressed_is(intro()); }
// @lift 5ED1 near junk ax cx si di zf
void regs_cheat_is(void) { set_cf(cheat_is(si)); }
// @lift 5E8D near junk ax bx cx si di flags
void regs_cheat_typed(void) { cheat_typed(); }
// @lift 5F50 near junk ax bx cx dx flags
void regs_config_save(void) { config_save(); }
// @lift 5F09 near junk ax bx cx dx zf
void regs_config_load(void) { set_cf(config_load()); }
// @lift 5076 near nocheck
void regs_game_quit(void) { game_quit(); }
// @lift 52B3 near nocheck
void regs_run_for(void) { KEEP(run_for(ax)); }
// @lift 5357 near junk flags
void regs_loading_screen(void) { KEEP(loading_screen()); }
// @lift 5083 near nocheck
void regs_round_play(void) { int out; bx = round_play(match(), &out); set_cf(out); }
// @lift 52FE near nocheck
void regs_demo_fight(void) { pressed_is(demo_fight()); }
// @lift 93BB near junk ax bx cx dx si bp es flags
void regs_menu_mark(void) { menu_mark(dx >> 1); }
// @lift 92E4 near junk ax bx cx dx si di bp es flags
void regs_menu_draw(void) { menu_draw(); }
// @lift 933B near junk ah cx dx si di bp es
void regs_menu_move(void) { int at = bx >> 1; const uint8_t p = menu_move(&at); bx = at * 2; pressed_is(p); }
// @lift 4FF0 near nocheck
void regs_menu(void) { menu(); pressed_is(0); }

/* ---- bou.c ---- */

// @lift 4850 near junk flags
void regs_side_begin(void) { side_begin(side_at(di), al); }
// @lift 4857 near junk ax bx flags
void regs_levels_against_computer(void) { levels_against_computer(); }
// @lift 4886 near junk ax flags
void regs_level_copy(void) { player_at(di)->level = side_at(si)->versus_level; }
// @lift 4877 near junk ax si di flags
void regs_levels_versus(void) { levels_versus(); }
// @lift 47AD near nocheck
void regs_points_count(void) { points_count(player_at(di)); }
// @lift 474B near nocheck
void regs_bonus_points_count(void) { bonus_points_count((ch & NOT_THERE) != 0); }
// @lift 4613 near nocheck
void regs_round_won(void) { round_won(); set_cf(0); }
// @lift 45F6 near nocheck
void regs_round_drawn(void) { round_drawn(); set_cf(0); }
// @lift 45C8 near nocheck
void regs_round_double_ko(void) { round_double_ko(); set_cf(0); }
// @lift 4749 near
void regs_round_quit(void) { set_cf(1); }
// @lift 4573 near nocheck
void regs_round_and_result(void) { set_cf(!round_and_result(match())); }
// @lift 488D near nocheck
void regs_round_announce(void) { round_announce(); }
// @lift 4A05 near junk ax bx cx dx si di bp es flags
void regs_side_face(void) { side_face(side_at(si), bp == 0x4040); }
// @lift 49D7 near junk ax bx cx dx si di bp es flags
void regs_both_faces(void) { both_faces(); }
// @lift 4993 near nocheck
void regs_winner_speaks(void) { KEEP(winner_speaks()); }
// @lift 4B58 near junk flags
void regs_countdown_dot(void) { KEEP(sprite_draw(si, cx, dx, 0x2020, 0)); }
// @lift 4AED near junk flags
void regs_countdown_draw(void) { KEEP(countdown_draw(al)); }
// @lift 4B41 near junk ax cx dx si bp flags
void regs_credits_draw(void) { KEEP(credits_draw()); }
// @lift 4A18 near nocheck
void regs_ask_continue(void) { set_cf(ask_continue()); }
// @lift 40F9 near nocheck
void regs_tournament(void) { tournament(match()); }
// @lift 4485 near junk ax bx cx dx si di bp es flags
void regs_versus_names(void) { versus_names(); }
// @lift 84E9 near junk ax flags
void regs_number_draw(void) { KEEP(number_draw(LONG(bx, ax), si, cx, dx)); }
// @lift 44C9 near junk ax bx cx bp es flags
void regs_versus_table(void) { KEEP(versus_table(bx != SIDE_1, dx ? side_at(si) : NULL, cx)); }
// @lift 4379 near nocheck
void regs_versus(void) { versus(); }

/* ---- sel.c ---- */

// @lift 90E9 near junk flags
void regs_small_faces_place(void) { ax = 8; cx = small_faces_x(); dx = small_faces_y(); }
// @lift 8EC0 near junk ax bx cx dx si di bp flags
void regs_small_faces_draw(void) { KEEP(small_faces_draw()); }
// @lift 8F1E near junk bx flags
void regs_small_face_draw(void) { KEEP(small_face_draw(bl, get_cf())); }
// @lift 9184 near
/* the other directions */
void cursor_stays(void) { }
// @lift 920E near junk flags
void cursor_up(void) { al = cursor_moved(al, CTL_UP); }
// @lift 9215 near junk flags
void cursor_down(void) { al = cursor_moved(al, CTL_DOWN); }
// @lift 921C near junk flags
void cursor_left(void) { al = cursor_moved(al, CTL_LEFT); }
// @lift 9223 near junk ah flags
void cursor_right(void) { al = cursor_moved(al, CTL_RIGHT); }
// @lift 9185 near junk ax bx cx dx di bp flags
void regs_cursor_run(void) { cursor_run(object(si)); }
// @lift 915D near junk si di flags
void regs_cursor_add(void) { cursor_add(dx != address_of(cursor_1), cl, bx); }
// @lift 90FE near junk bx cx dx si di flags
void regs_cursors_begin(void) { const Match m = match(); cursors_begin(&m); }
// @lift 908B near junk ax bx cx dx si di bp es flags
void regs_face_grab(void) { uint16_t b; const uint16_t to = di; face_grab(cx, &b); V16(to) = b; }
// @lift 907D near junk ax bx cx dx si di bp es flags
void regs_faces_grab(void) { faces_grab(); }
// @lift 90C2 near junk es flags
void regs_faces_free(void) { KEEP(faces_free()); }
// @lift 8FAE near junk ax bx cx dx si bp es flags
void regs_large_face(void) { KEEP(large_face(di != address_of(cursor_1))); }
// @lift 906D near junk cx dx si bp flags
void regs_large_face_label(void) { KEEP(large_face_label(di != address_of(cursor_1))); }
// @lift 8DC1 near junk bx si di bp flags
void regs_flags_draw(void) { KEEP(flags_draw()); }
// @lift 90D3 near junk bx cx flags
void regs_faces_colours(void) { faces_colours(); }
// @lift 8A6B near junk flags
/* the player ah, whose cursor is at di. al: who pressed. dl: add him if he is there, cl: his fighter */
void regs_cursor_choice(void)
{
    uint8_t fighter;
    if (cursor_choice(ah == PLAYER_TWO, al, &fighter)) dl |= ah;
    cl = fighter;
    bx = V8(di + 1);
}

static int choices(void)
{
    Match m;
    const int all = select_choices(al, &m);
    ch = m.fighter_1; cl = m.fighter_2; dl = m.players;
    bx = V8(0x4528);                    /* where the second cursor is: regs_select_opponent needs bh to be 0 */
    return all;
}
// @lift 8A4F near junk ah si di zf
void regs_cursor_choices(void) { choices(); set_cf(0); }
// @lift 8A34 near junk ah si di zf
void regs_select_choices(void) { set_cf(!choices()); }
// @lift 8A9D near junk flags
void regs_select_opponent(void) { Match m = match(); select_opponent(&m); ch = m.fighter_1; cl = m.fighter_2; }
// @lift 8B8F near junk bx flags
void regs_pick_level(void) { al = pick_level(bx == CONTROLS_2); }
// @lift 8BBF near junk bx flags
void regs_pick_stage(void) { pick_stage(al); }
// @lift 8C0D near junk ax bx cx dx bp flags
void regs_level_bar(void) { level_bar(al, cx); }
// @lift 8BF8 near junk ax bx dx bp flags
void regs_level_bars(void) { level_bars(); }
// @lift 8B4C near nocheck
void regs_select_stage(void) { Match m = match(); al = select_stage(&m) ? m.players : ESCAPE; dl = m.arena; }
// @lift 8D9C near
/* the object of a mark */
void mark_run(void) { }
// @lift 8D9D near junk ax bx flags
void regs_mark_place(void) { uint16_t x, y; flag_middle(bl, &x, &y); cx = x - 16; dx = y - 24; }
// @lift 8D7C near junk bx si di flags
void regs_mark_add(void) { mark_add(bl, bp); }
// @lift 8D6F near junk bx si di bp flags
void regs_marks_add(void) { mark_add(dh, SPR_PLAY1SEL); mark_add(dl, SPR_PLAY2SEL); }
// @lift 8CEA near junk flags
void regs_flag_middle(void) { uint16_t x, y; flag_middle(bl, &x, &y); ax = x; bx = y; }
// @lift 8D20 near junk cx dx flags
void regs_plane_run(void) { plane_run(object(si)); }
// @lift 8C44 near nocheck
void regs_plane_fly(void) { KEEP(plane_fly(dh, dl)); }
// @lift 8953 near nocheck
void regs_select_screen(void)
{
    Match m = match();
    const int chosen = select_screen(&m);
    ch = m.fighter_1; cl = m.fighter_2; dl = m.arena;
    pressed_is(chosen ? m.players : ESCAPE);
}
// @lift 929E near junk ax bx cx dx si bp es flags
void regs_select_face(void) { const uint16_t d = di; select_face(bl, di, cx, dx, bp, ax, get_cf()); di = d; }
// @lift 9230 near nocheck
void regs_versus_screen(void) { const Match m = match(); KEEP(versus_screen(&m)); }

/* ---- sco.c ---- */

// @lift 82CA near junk ax bx cx dx si di bp flags
void regs_score_line(void) { score_line(bx == CONTROLS_2); }
// @lift 8382 near junk flags
void regs_score_add(void) { score_add(player_at(di), ax); }
// @lift 836B near junk flags
void regs_score_hit(void)
{
    Player *by = player_at(bx), *hit = player_at(di);
    uint8_t points;
    KEEP(score_hit(by, hit));
    KEEP(points = fighter_info(his(by)->fighter, 8, hit->hit_by));
    ax = points;
}
// @lift 8233 near junk ax cx dx si bp flags
void regs_scores_init(void) { scores_init(); }
// @lift 831B near junk ax bx cx dx flags
void regs_scores_load(void) { scores_load(); }
// @lift 834B near junk ax bx cx dx flags
void regs_scores_save(void) { scores_save(); }
// @lift 84A6 near junk ax bx cx dx si di bp flags
void regs_high_scores_show(void) { KEEP(high_scores_show()); }
// @lift 83B3 near nocheck
void regs_high_score_enter(void) { high_score_enter(LONG(dx, ax)); }
// @lift 850A near junk ax flags
void regs_bars_init(void) { bars_init(); }
// @lift 864E near junk ax bx cx dx si di flags
void regs_health_bar(void) { health_bar(player_at(di), cx); bp = 0xFFFF; }
// @lift 86F5 near junk ax dx si bp flags
void regs_win_mark(void) { KEEP(win_mark(side_at(si), cx)); }
// @lift 872D near junk ax bx cx dx si bp flags
void regs_bar_name(void) { KEEP(bar_name(player_at(di), cx)); }

/* ---- end.c ---- */

/* al: the character after it. The original's callers keep something in ah */
static void word_is(void) { bh = word_length(si); al = V8(si + bh); set_zf(!bh); }
// @lift 9505 near junk cf
void regs_word_length(void) { word_is(); }
// @lift 9720 near junk cf
/* the same again */
void regs_word_length_2(void) { word_is(); }
// @lift 94B7 near junk ax bx cx dx si bp flags
void regs_type_text(void) { KEEP(type_text(si, cx, dx, bl)); }
// @lift 96E3 near junk ax bx cx dx si bp flags
void regs_text_block(void) { KEEP(text_block(si, cx, dx, bl)); }
// @lift 9457 near junk ax cx dx si flags
void regs_story_picture(void) { KEEP(story_picture(di)); }
// @lift 93D8 near nocheck
void regs_ending(void) { ending(side_at(si)); }
// @lift 965A near junk ax bx dx flags
void regs_question_open(void) { question_open(); }
// @lift 9762 near junk ax cx dx flags
void regs_number_short(void) { di = number_short(LONG(dx, ax), cx, di) + 1; }
// @lift 9587 near junk ax bx cx dx si di bp es flags
void regs_question_draw(void) { question_draw(); }
// @lift 966D near nocheck
void regs_question_read(void) { question_read(); }
// @lift 973B near junk cx si di es zf
void regs_question_check(void) { set_cf(!question_right()); }
// @lift 9520 near nocheck
void regs_manual_check(void) { KEEP(manual_check()); }

/* ---- opt.c ---- */
#define item_there ((Item *)&V8(si))

// @lift 5679 near junk ax bx zf
void regs_option_level_change(void) { option_level_change(side_at(di), side_at(si), bl & 15); set_cf(0); }
// @lift 56D6 near junk bp flags
void regs_option_bar_part(void) { gfx_box(ax, bx, cx, dx, M8(lift_code_seg, 0x56E6) & 0xF0 ? bp - 0x0303 : bp); }
// @lift 5697 near junk ax bx cx dx bp flags
void regs_option_bar(void) { option_bar(al, item_there, bh); }

/* A row. Carry: a button was pressed on it, and carry after it means to leave. If not it is shown: bh is how far away
 * the cursor is, and bl becomes the column to mark */
static void option_row(int row)
{
    if (get_cf()) {
        int leave;
        KEEP(leave = option_press(row, item_there));
        if (row == 1 || row == 2) {             /* the original leaves only the column */
            bx &= 15;
            if (bl < 4) si = row == 1 ? CONTROLS_1 : CONTROLS_2;
        }
        set_cf(leave);
        return;
    }
    uint8_t column;
    KEEP(column = option_shown(row, bh));
    bl = column;
    set_cf(0);
}
// @lift 5635 near junk ax cx dx di bp zf
void option_level_1(void) { option_row(0); }
// @lift 56E7 near junk ax cx dx di bp es zf
void option_controls_1(void) { option_row(1); }
// @lift 5745 near junk ax cx dx di bp es zf
void option_controls_2(void) { option_row(2); }
// @lift 5657 near junk ax cx dx di bp zf
void option_level_2(void) { option_row(3); }
// @lift 5820 near nocheck
void option_sound(void) { option_row(4); }
// @lift 59A8 near junk ax di zf
void option_time_limit(void) { option_row(5); }
// @lift 59E0 near junk zf
void option_exit(void) { option_row(6); set_cf(1); }

// @lift 57F9 near junk flags
void regs_option_find_controls(void) { bl = option_find_controls(al, cx); }
// @lift 57A3 near junk ax cx flags
void regs_option_set_controls(void) { option_set_controls(bh, bl); }
// @lift 55C4 near junk si bp flags
void regs_option_number(void) { KEEP(option_number(al, (Item *)&V8(bx))); }
// @lift 5554 near junk ax cx dx si di bp es flags
void regs_options_items(void) { KEEP(options_items()); }
// @lift 542A near junk ax bx cx dx si di bp es flags
void regs_options_draw(void) { options_draw(); }
// @lift 55F7 near junk ax bx cx dx di flags
void regs_options_cursor(void) { options_cursor(object(si)); }
// @lift 549A near junk ax bx cx dx di zf
void regs_options_move(void) { set_cf(options_move(al)); }
// @lift 5525 near nocheck
void regs_options_press(void)
{
    const uint8_t row = V8(0x3234) >> 4, column = V8(0x3234) & 15;
    set_cf(option_press(row, (Item *)&V8(V16(0x308E + row * 4)) + column));
}
// @lift 53C4 near nocheck
void regs_options(void) { options(); }
// @lift 5973 near junk ax cx dx si di bp flags
void regs_cards_draw(void)
{
    KEEP(cards_draw(bh));
    for (bl = 0; V16(0x31B6 + bl / 2 * 12); bl += 2) {}       /* it counts them */
}
// @lift 5890 near nocheck
void regs_card_screen(void) { ax = card_screen(); }
// @lift 5B5B near junk ax bx cx dx di bp flags
void regs_stick_dot(void) { KEEP(stick_dot(object(si))); }
// @lift 5B89 near junk flags
/* a line from ax, bx to cx, dx, to go on from there */
void regs_line_on(void) { gfx_line(ax, bx, cx, dx, bp); ax = cx; bx = dx; }
// @lift 5AAF near junk ax bx cx dx si di bp es flags
void regs_stick_square(void) { stick_square(al == 2, cx, di, si); }
// @lift 5A90 near junk ax bx cx dx si di bp es flags
void regs_stick_squares(void) { stick_squares(); }
// @lift 5B91 near junk ax bx cx dx si bp flags
void regs_stick_centre_1(void) { stick_centre_now(0); }
// @lift 5BA0 near junk ax bx cx dx si bp flags
void regs_stick_centre_2(void) { stick_centre_now(1); }
// @lift 59FF near nocheck
void regs_joystick_screen(void) { set_cf(!joystick_screen()); }
// @lift 2F40 near junk cf
void regs_key_code(void) { al = key_code(); flags_al(); }
// @lift 2F4E near junk si zf
/* carry and the text si, or else the letter ah */
void regs_key_name(void)
{
    const uint16_t name = key_name(al);
    set_cf(name != 0);
    if (name) si = name; else ah = key_letter(al);
}
// @lift 5BB7 near nocheck
void regs_keys_screen(void) { keys_screen(al); }
