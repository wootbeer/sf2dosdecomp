/* vars.h - the game's variables that more than one file uses, or that belong together. They stay at the
 * original's addresses in its data segment, so a run can be compared with it. Most switches are FFh for
 * on and 0 for off. Those that only one file uses are at the top of that file */
#ifndef GAME_VARS_H
#define GAME_VARS_H

/* ---- time: the timer interrupts 50 times a second, which is a tick (clk.c) ---- */
#define countdown V16(0x168E)           /* ticks left */
#define frame_average V16(0x1690)       /* halfway between the longest and the shortest */
#define frame_length V16(0x1692)        /* the last frame, in ticks */
#define frame_time V16(0x1694)          /* the same in 70ths of a second: what moves goes further in a long one */
#define frame_longest V16(0x1696)
#define frame_shortest V16(0x1698)
#define blink_slow V8(0x169B)           /* FFh for 30 ticks of every 50, then 0 */
#define blink_fast V8(0x169C)           /* FFh for 10 ticks of every 20, then 0 */
#define countdown_on V8(0x169D)
#define countdown_done V8(0x169E)       /* FFh: it reached 0 */
#define blink_slow_tick V8(0x169F)
#define blink_fast_tick V8(0x16A0)
#define frame_ticks V8(0x16A1)          /* since this frame began */
#define frames_to_reset V8(0x16A2)      /* until the longest and the shortest start over */
#define frame_odd V8(0x16A3)            /* changes with each frame */

/* ---- the round's clock (clk.c) ---- */
#define clock_ticks V8(0x37A8)          /* left in this second */
#define clock_seconds V8(0x37A9)        /* left */
#define clock_second V8(0x37AA)         /* how many ticks one has */
#define clock_runs V8(0x37AB)
#define clock_out V8(0x37AC)            /* FFh: time is up */
#define clock_unused V8(0x37AD)
#define CLOCK_TEXT 0x37AE               /* its two digits */

/* ---- the controls (ctl.c) ---- */
/* what a player does: a record of 9 bytes. First a word: which kind of controls, 0 for the computer */
#define CONTROLS_1 0x2F0C
#define CONTROLS_2 0x2F15
#define ctl_kind(c) V16(c)
#define ctl_kind_before(c) V16((c) + 2)
#define ctl_now(c) V8((c) + 4)          /* CTL_ bits: held */
#define ctl_state(c) V8((c) + 6)        /* 1: button newly pressed, 2: it is held, 4: he only has two buttons, 8: ctl_now not read yet */
#define ctl_last(c) V8((c) + 7)
#define ctl_buttons(c) V8((c) + 8)      /* pressed since he last chose a move */
#define CONFIG 0x2F08                   /* from here to 2F37h is saved in CONFIG.SF2 */
#define controls_1 V16(0x2F08)          /* the kinds the players have set: 2 and 4 a joystick, 6 and 8 the keys */
#define controls_2 V16(0x2F0A)
#define KEYS_1 0x2F1E                   /* 6 pairs: scan code, and what it does */
#define KEYS_2 0x2F2A
#define KEYS_SIZE 12
#define KEYS_1_FIRST 0x300F             /* as they come with the game */
#define KEYS_2_FIRST 0x301B
#define sound_card V8(0x2F36)           /* times 2 */
#define LOG_1 0x2F4B                    /* what was done lately, to find special moves in (log_...) */
#define LOG_2 0x2F95
#define mirror_steps V8(0x3027)         /* FFh: look for special moves the other way round */
#define skip_neutral V8(0x3028)
#define ctl_paused V8(0x3029)           /* FFh: the clock leaves the controls alone */
#define simple_controls V8(0x302A)
#define controls_there V8(0x302B)       /* a bit for each kind */
#define sticks_on V8(0x16D0)            /* FFh: the timer reads the joysticks */
#define joysticks V8(0x16D1)            /* bits 0 and 1: there is one */
#define stick_turn V8(0x16D2)           /* bit 0: which one is next */
#define STICK_1 0x16A4                  /* their records: 22 bytes */
#define STICK_2 0x16BA
#define key_state(sc) V8(0x16D4 + (sc)) /* by scan code. bit 0: pressed since last asked, bit 1: held */
#define key_letters(sc) V8(0x1754 + (sc))       /* what it types. From 80h on: with shift */
#define KEY_NAMES 0x1854                /* 12 bytes: scan code, name. FFh ends them */
#define any_key V8(0x1975)              /* FFh: one was pressed */

/* ---- the game (gme.c, bou.c) ---- */
#define stage V16(0x25BE)               /* times 2 */
#define round_over V8(0x322E)
#define is_paused V8(0x322F)
#define same_fighters V8(0x3230)        /* FFh: both may choose the same fighter */
#define cheats_on V8(0x3231)            /* FFh: F1, F2, F5 and F6 set the health */
#define in_attract V8(0x3232)           /* FFh: the title, credits and demo play in turn */
#define in_demo V8(0x3233)              /* FFh: a fight of the computer against itself */
#define time_limit V8(0x3235)           /* FFh: rounds have one */
#define next_stage V8(0x3236)           /* FFh: none. Else the next stage and opponent, for testing */
#define pause_key V8(0x3237)            /* with Ctrl */
#define music_now V8(0x323D)            /* the song */
#define battle V8(0x2A38)               /* counts all rounds */
#define he_goes_on V8(0x2A39)           /* FFh: he lost, and goes on */
#define round_number V8(0x2A3A)
#define now_stage V8(0x2A3B)
#define who_plays V8(0x2A3C)            /* 1, 2 or both */
#define for_two V8(0x4514)              /* FFh: a V.S. match. The map gives way to the stages */
#define any_face V8(0x4515)             /* FFh: those already beaten may be chosen too */
#define faces_open V8(0x451A)           /* 8, then 11 and 12 with the bosses */
#define opponent_chosen V8(0x451D)      /* 0: he has to be found */
#define goes_on V8(0x451E)              /* FFh: he lost and goes on */
#define high_score V32(0x41FE)
#define question_answered V8(0x4E3E)    /* FFh: the one from the manual */

/* a contestant: 6 bytes */
#define SIDE_1 0x2A2C
#define SIDE_2 0x2A32
#define s_fighter(s) V8(s)              /* times 2 */
#define s_wins(s) V8((s) + 1)           /* rounds */
#define s_beaten(s) V8((s) + 2)         /* opponents */
#define s_level(s) V8((s) + 4)          /* against the computer, 0 to 7 */
#define s_versus_level(s) V8((s) + 5)
#define OPPONENTS_BEATEN 0x452B         /* a byte for each of 12, FFh: beaten */
#define NOBODY 0xFF

/* ---- by fighter ---- */
#define fighter_name(f) V16(0x431A + (f))
#define name_length(f) V16(0x4332 + (f))
#define name_x(f) V16(0x434A + (f))     /* to have it in the middle of his picture */
#define LARGE_FACES 0x43E8              /* resources: his picture */
#define LARGE_FACES_BEATEN 0x4400
#define FACE_PALETTES 0x4430
#define face_of(f) V8(0x44C0 + ((f) >> 1))      /* his place among the faces */

/* ---- the fight (fgt.c, hit.c) ---- */
#define PLAYER_1 0x3BA9
#define PLAYER_2 0x3BCC
#define camera_x V16(0x3BA3)
#define camera_y V16(0x3BA5)
#define camera_next V16(0x3BA7)         /* where it will be, if camera_moved */
#define camera_moved V8(0x3C62)
#define camera_max V16(0x25CA)
#define back_scroll_y V16(0x25C8)
#define both_same V8(0x3C61)            /* FFh: the same fighter twice, so the second has other colours */
#define follows_jumps V8(0x3C63)        /* FFh: the camera goes up with those who jump. It never is */
#define low_health V8(0x43B9)           /* FFh: one is nearly out, so KO flashes */
#define range V16(0x4E)                 /* how far apart the fighters are, 0 (near) to 8 */
#define ai_on V8(0x264)                 /* FFh: the computer chooses moves. It always is */
#define bodies_touch V8(0x1684)         /* FFh: the fighters do */

/* ---- the bonus stages (bon.c, hit.c) ---- */
#define bonus_points V32(0x3658)
#define BONUS_POINTS 0x3658             /* the same, by address */
#define perfect V8(0x3764)              /* FFh: everything is broken */
#define car_x V16(0x3620)
#define car_y V16(0x3622)
#define car_shake V16(0x364E)           /* how it shakes now: 7 pairs of bytes */
#define CAR_SHAKE_NONE 0x366C
#define CAR_STRENGTH 0x363E             /* of each part: a byte for hits at first, and one for hits left */
#define car_parts V8(0x375D)            /* a bit for each part that can still be hit, the top bit first */
#define car_damage V8(0x375E)           /* which of its pictures */
#define CAR_WRECKED 15
#define car_shakes V8(0x375F)           /* FEh: it was just hit, FFh: it shakes */
#define car_shake_step V8(0x3760)

/* ---- memory and resources (mem.c, res.c) ---- */
#define has_vesa V8(0x1550)
#define page_count V16(0x197C)          /* pages of 128 bytes in EMS or XMS */
#define used_map V16(0x197E)            /* segment of a bit for each page: used */
#define ends_map V16(0x1980)            /* and of one that marks where blocks begin and end */
#define BUFFERS 0x1982
#define BUFFER_SIZE 0x3000
#define ems_handle V16(0x198A)
#define ems_frame V16(0x198C)           /* segment */
#define xms_handle V16(0x198E)
#define XMS_TO_BUFFER 0x1990            /* what the XMS driver is told to copy: size, from, to */
#define XMS_FROM_BUFFER 0x19A0
#define has_ems V8(0x19B0)
#define has_xms V8(0x19B1)
#define use_paged V8(0x19B2)            /* FFh: new blocks may be paged */
#define res_table V16(0x19C2)           /* segment of the entries, 11 bytes each */
#define res_count V16(0x19C4)
#define res_clock V32(0x19C6)           /* goes up with each timer interrupt */
#define FILES 0x19DB                    /* 16 bytes each: the name, and at 0Eh the handle */
#define res_loading V8(0x1A5B)          /* FFh: now, so the ticks do not count */

/* ---- sound (snd.c) ---- */
#define sound_now V16(0x4F4E)           /* the card in use, times 2 */
#define song_wait V16(0x4F4C)           /* ticks until the next event */
#define song_busy V8(0x5044)            /* set while a tick is played */
#define fx_driver_on V8(0x5040)         /* FFh: the AdLib's effects (adl.c) get the ticks */
#define does_both V8(0x5042)            /* FFh: the card plays music and effects at once */
#define does_music V8(0x5043)           /* FFh: it is set for music, 0: for effects */
#define SOUND_FILES 0x4F54              /* the sound effects' resources */

/* ---- objects (spr.c) ---- */
#define OBJECTS 0x1B5A                  /* 48h bytes each */
#define DRAW_LIST 0x245A                /* the addresses of those that are drawn, the back ones first */
#define draw_list(i) V16(DRAW_LIST + (i) * 2)
#define draw_count V16(0x1B58)
#endif
