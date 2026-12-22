/* regs.h - routines as the original calls them, with their values in registers (regs/). For the C that is not
 * turned into plain C yet */
#ifndef GAME_REGS_H
#define GAME_REGS_H
void regs_key_any(void), regs_key_clear_all(void), regs_key_pressed(void), regs_key_find(void);
void regs_key_char(void), regs_ctl_clear(void), regs_ctl_stop(void), regs_ctl_directions(void);
void regs_ctl_button(void), regs_ctl_buttons_pressed(void), regs_ctl_buttons_or_enter(void);
void regs_ctl_read(void), regs_ctl_read_both(void), regs_ctl_read_none(void), regs_ctl_read_stick_1(void);
void regs_ctl_read_stick_2(void), regs_ctl_read_keys_1(void), regs_ctl_read_keys_2(void);
void regs_ctl_missing(void), regs_ctl_assign(void), regs_ctl_defaults(void), regs_ctl_reset_keys(void);
void regs_log_clear(void), regs_log_clear_both(void), regs_log_add(void), regs_ctl_find_special(void);
void regs_stick_none(void), regs_stick_centre(void), regs_stick_place(void), regs_stick_bits(void);
void regs_file_open(void), regs_file_create(void), regs_file_read(void), regs_file_write(void);
void regs_file_close(void), regs_file_seek(void), regs_file_tell(void), regs_file_size(void);
void regs_dos_alloc(void), regs_dos_free(void), regs_mem_block_pages(void), regs_mem_block(void);
void regs_mem_alloc_paged(void), regs_mem_alloc(void), regs_mem_alloc_evict(void), regs_mem_free_paged(void);
void regs_mem_free(void), regs_mem_take_buffer(void), regs_mem_give_buffer(void), regs_ems_show(void);
void regs_ems_lock(void), regs_ems_unlock(void), regs_xms_lock(void), regs_xms_unlock(void);
void regs_mem_lock(void), regs_mem_lock_ax(void), regs_mem_unlock_cf(void), regs_mem_unlock(void);
void regs_mem_unlock_same_ax(void), regs_mem_unlock_ax(void), regs_res_entry(void), regs_res_load(void);
void regs_res_free_entry(void), regs_res_remove(void), regs_res_evict(void), regs_res_free_all(void);
void regs_res_free_most(void), regs_res_open(void), regs_res_close(void), regs_res_keep(void);
void regs_res_load_list(void), regs_res_remove_list(void), regs_res_load_some(void);
void regs_res_remove_some(void), regs_res_copy(void), regs_dec_init(void), regs_dec_close(void);
void regs_dec_lzw(void), regs_dec_load_lzw(void), regs_dec_load(void), regs_gfx_clear(void);
void regs_gfx_mark(void), regs_gfx_mark_box(void), regs_gfx_clip(void), regs_gfx_box(void);
void regs_gfx_plot(void), regs_gfx_line_steps(void), regs_gfx_line_steps_from_0(void), regs_gfx_line(void);
void regs_pal_show(void), regs_pal_dim(void), regs_pal_keep_and_dim(void), regs_pal_load(void);
void regs_pal_grey(void), regs_pal_fade_in(void), regs_pal_fade_out(void), regs_pal_fade_in_all(void);
void regs_pal_fade_out_all(void), regs_pal_fade_out_part(void), regs_gfx_draw_solid(void), regs_gfx_draw(void);
void regs_gfx_draw_small(void), regs_gfx_grab(void), regs_gfx_draw_res(void), regs_font_find(void);
void regs_font_info(void), regs_font_info_bp(void), regs_font_char(void), regs_font_text(void);
void regs_str_add(void), regs_str_free(void), regs_str_init(void), regs_str_remove(void), regs_str_close(void);
void regs_str_draw_all(void), regs_str_wipe_all(void), regs_extras_add(void), regs_extras_draw(void);
void regs_extras_restore(void), regs_sprite_size(void), regs_sprite_size_cx(void), regs_rand_next(void);
void regs_map_set(void), regs_map_clear(void), regs_map_test(void), regs_mem_clear(void), regs_divide32(void);
void regs_num_to_text(void), regs_text_length(void), regs_text_copy(void), regs_angle_eighth(void);
void regs_angle(void), regs_sine(void), regs_cosine(void), regs_countdown_start(void), regs_frame_wait(void);
void regs_clock_set(void), regs_obj_init(void), regs_obj_close(void), regs_obj_restart(void);
void regs_obj_add(void), regs_obj_add_big(void), regs_obj_copy(void), regs_obj_free(void);
void regs_obj_forget_behind(void), regs_obj_run_all(void), regs_obj_sort(void), regs_obj_keep_behind(void);
void regs_obj_wipe_all(void), regs_obj_unpack(void), regs_obj_flip_x(void), regs_obj_flip_y(void);
void regs_sprite_draw(void), regs_obj_draw_all(void), regs_obj_frame(void), regs_obj_frame_no_keep(void);
void regs_back_draw(void), regs_back_frame(void), regs_back_palette(void), regs_back_close(void);
void regs_back_load(void);
#endif
