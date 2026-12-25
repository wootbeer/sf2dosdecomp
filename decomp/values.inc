; values.inc - the numbers that mean something, as in the C. A line above each group says where they are used:
;   one: a value is one of these     bits: it has some of them     one x4: they are kept times 4
;   stage, Object.flags              a variable, or a record's field
;   al of play_sound                 what a routine is given in a register
;   al from ai_choose                what it gives back
;   dx of port                       the number of an I/O port
; tools/gen_asm.py follows them through the registers and writes the name for the number.

; ---- who and where. Fighters are numbered times 2, and a stage has the number of its fighter ----
; one: ax of back_load, Fighter.fighter, Side.fighter, Cursor.fighter, stage, now_stage, next_stage
; one: stage_picked, opponent, al of fighter_load, al of fighter_colours, ah of fighter_begin
; one: al of fighters_begin, ah of fighters_begin, al of ai_load, bl of _selDispCharFace, al of side_begin
KEN             equ 0x00
GUILE           equ 0x02
E_HONDA         equ 0x04
RYU             equ 0x06
ZANGIEF         equ 0x08
CHUN_LI         equ 0x0A
DHALSIM         equ 0x0C
BLANKA          equ 0x0E
BALROG          equ 0x10
VEGA            equ 0x12
SAGAT           equ 0x14
M_BISON         equ 0x16

; one: stage, now_stage, next_stage, stage_picked, ax of back_load
CARS            equ 0x18
BARRELS         equ 0x1A
DRUMS           equ 0x1C

; ---- moves ----
; one: Fighter.move, Player.last_move, Player.hit_by, Shot.move, hit_move, al from ai_choose
; one: al from ai_attack, al from ai_block, al from ai_answer, al from ctl_move, al from _aiGetInfo
; one: al from fighter_choose, al of ai_set_wait, al of fighter_set_move, al of fighter_hit_time
; one: al of fighter_begin_move, al of fighter_try_move, al of ai_turned_action, al of _logGetANIMove
; one: al of fighter_block_action, al of fighter_turned_action, al of ryu_move, al of dhalsim_move
; one: al of guile_move, al of blanka_move, al of sagat_move, al of chun_li_move, al of honda_move
; one: al of vega_move, al of ryu_frame, al of dhalsim_frame, al of guile_frame, al of sagat_frame
; one: al of chun_li_frame, al of vega_frame, al of dhalsim_action
MOVE_AIR_FIRST      equ 0x18
MOVE_AIR_LAST       equ 0x27
MOVE_THROW          equ 0x28
MOVE_THROW_LAST     equ 0x2B
MOVE_HOLD_1         equ 0x2C
MOVE_HOLD_2         equ 0x2D
MOVE_HOLD_LAST      equ 0x33
MOVE_SPECIAL_1      equ 0x34
MOVE_SPECIAL_2      equ 0x35
MOVE_SPECIAL_3      equ 0x36
MOVE_SPECIAL_4      equ 0x37
MOVE_JUMP_LEFT_TOO  equ 0x38
MOVE_JUMP_RIGHT_TOO equ 0x39
MOVE_HURT           equ 0x3A
MOVE_BLOCK          equ 0x3E
MOVE_BLOCK_LOW      equ 0x3F
MOVE_FORWARDS       equ 0x40
MOVE_BACK           equ 0x41
MOVE_JUMP           equ 0x42
MOVE_JUMP_LEFT      equ 0x43
MOVE_JUMP_RIGHT     equ 0x44
MOVE_RISE           equ 0x45
MOVE_GO_DOWN        equ 0x46
MOVE_STAND          equ 0x47
MOVE_CROUCH         equ 0x48
MOVE_LAST           equ 0x4B

; ---- actions: what is seen of a move ----
; one x4: Fighter.action, Fighter.old_action, Fighter.hit_action
; one: ch of ani_step, ch of fighter_react, ch of fighter_set_move, ch from _logGetANIMove
ACT_HURT        equ 0x00
ACT_HURT_IN_AIR equ 0x02
ACT_WALK        equ 0x04
ACT_STAND       equ 0x06
ACT_BLOCK       equ 0x0A
ACT_BLOCK_LOW   equ 0x0B
ACT_FALL        equ 0x0D
ACT_WINS_ROUND  equ 0x0E
ACT_WINS        equ 0x0F
ACT_DIZZY       equ 0x30
ACT_SHOCKED     equ 0x32
ACT_BURNS       equ 0x3D

; ---- a player ----
; one: Player.flags & 3, Fighter.state & 3, ax from _aniGetFlags & 3
CROUCHES        equ 0
STANDS          equ 1
IN_AIR          equ 2

; bits: Player.flags, Fighter.state, ax from _aniGetFlags
P_STATE         equ 3

; bits: Player.flags, Fighter.state
STANDS_BIT      equ 0x0001
IN_AIR_BIT      equ 0x0002
P_AT_LEFT       equ 0x0008
P_AT_RIGHT      equ 0x0010
P_ATTACKS       equ 0x0020
P_BLOCKS        equ 0x0040
P_HAS_HIT       equ 0x0080
P_WAS_HIT       equ 0x0100
P_SCORE_CHANGED equ 0x0200
P_ABSENT        equ 0x0400
P_REVERSED      equ 0x0800
P_PUSHED        equ 0x1000
P_OVER          equ 0x2000
P_SHOT          equ 0x4000
P_WON           equ 0x8000

; bits: Player.flags2
P2_END_LEFT     equ 0x0001
P2_END_RIGHT    equ 0x0002
P2_THROWN       equ 0x0004
P2_NO_INPUT     equ 0x0008
P2_DIZZY        equ 0x0010
P2_FALLS        equ 0x0020
P2_DONE         equ 0x0040
P2_HURT_AFTER   equ 0x0080
P2_LANDED       equ 0x0100
P2_WATCHES      equ 0x0200
P2_CARRIED      equ 0x0400
P2_JUST_HIT     equ 0x0800
P2_BURNT        equ 0x1000

; bits: Fighter.state
ANI_NEW         equ 0x04
ANI_FREE        equ 0x08
ANI_ENDED       equ 0x10
ANI_HAS_SHOT    equ 0x40
ANI_FLIES       equ 0x80

; bits: ax from _aniGetFlags, Animation.kind
KIND_ENDS       equ 0x04
KIND_REPEATS    equ 0x08
KIND_STAYS      equ 0x10
KIND_ATTACKS    equ 0x20
KIND_LEAPS      equ 0x40
KIND_FREE       equ 0x80

; which table of what the game knows about a fighter
; one: ax of ai_info
INFO_GROUPS     equ 0x0
INFO_ACTIONS    equ 0x2
INFO_ANSWERS    equ 0x4
INFO_ATTACKS    equ 0x6
INFO_SCORE      equ 0x8
INFO_DAMAGE     equ 0xA
INFO_HIT_TIME   equ 0xC

; ---- nobody, nowhere, nothing yet ----
; one: Player.last_move, Fighter.hit_action, Fighter.old_action, next_stage, opponent, bl of _selDispCharFace
; one: Cursor.at
NONE            equ 0xFF

; one: PoseBox.x, PoseBox.y, PoseBox.x_turned
NO_BOX          equ 0xFFF8

; one: Buffer.page
NO_PAGE         equ 0xFFFF

; ---- objects ----
OBJECT_SIZE     equ 0x48        ; with what its routine keeps

; bits: Object.flags
OBJ_SHOWN       equ 0x0001
OBJ_USED        equ 0x0002
OBJ_FLIP_X      equ 0x0004
OBJ_FLIP_Y      equ 0x0008
OBJ_RELATIVE    equ 0x0010
OBJ_DRAWN       equ 0x0020
OBJ_SMALL       equ 0x0100
OBJ_CAN_BREAK   equ 0x0200
OBJ_CAN_HURT    equ 0x0400
OBJ_ASLEEP      equ 0x0800
OBJ_IS_SHOT     equ 0x1000
OBJ_BURNS       equ 0x2000

; bits: Object.facing
TO_LEFT         equ 4

; bits: Shot.hit, Barrel.hit
HIT_PLAYER      equ 0x01
HIT_ROUND       equ 0x02
HIT_USED_UP     equ 0x04
HIT_BREAKS      equ 0x10

; one: Barrel.state
BARREL_NEW      equ 0
BARREL_ON_TOP   equ 2
BARREL_DROPS    equ 4
BARREL_BOUNCES  equ 6
BARREL_ROLLS    equ 8

; what is at each place of the pyramid
; bits: [bx] in drum_run, [di] in drum_run, [bx + 1] in drum_run, [bx] in drum_hit, [di] in drum_hit
; bits: [bx] in _bonDrumInit, [bx] in drum_flame, [bx] in drum_flame_out, [bx] in drums_frame
DRUM_THERE      equ 0x01
DRUM_LIGHT      equ 0x02
DRUM_BURNS      equ 0x04
DRUM_HIT        equ 0x08
DRUM_LANDED     equ 0x20
DRUM_FALLS      equ 0x40

; ---- controls ----
; bits: Controls.now, Controls.last, Controls.seen, Controls.buttons, Stick.now, al of ctl_move
; bits: al from ctl_directions, al from ctl_read, al from ctl_read_stick_1, al from ctl_read_stick_2
; bits: al from ctl_read_keys_1, al from ctl_read_keys_2, al of options_move, al of fighter_car_side
; bits: al from stick_bits, last_directions
CTL_DIRECTIONS  equ 0x0F
CTL_BUTTONS     equ 0xF0
CTL_UP          equ 0x01
CTL_DOWN        equ 0x02
CTL_LEFT        equ 0x04
CTL_RIGHT       equ 0x08
CTL_BUTTON      equ 0x10
CTL_PUNCH       equ 0x20
CTL_KICK        equ 0x40

; bits: Stick.now
STICK_IS_OFF    equ 0x80

; bits: Controls.state
CTL_IS_PRESSED     equ 1
CTL_IS_HELD        equ 2
CTL_IS_TWO_BUTTONS equ 4
CTL_IS_NEW         equ 8

; one: Controls.kind, Controls.kind_before, ax of ctl_missing
KIND_NONE       equ 0
KIND_STICK_1    equ 2
KIND_STICK_2    equ 4
KIND_KEYS_1     equ 6
KIND_KEYS_2     equ 8

; bits: key_state, [bx] in key_pressed, [bx] in key_find, [bx] in keyboard_interrupt
WAS_PRESSED     equ 1
IS_HELD         equ 2
KEY_IS_IGNORED  equ 4

; who pressed a button, and who plays
; bits: al of ctl_assign, who_plays, al from ctl_buttons_pressed, al from ctl_buttons_or_enter
; bits: al from pause_for, al from high_scores_screen, al from credits_screen, al from drugs_scre
; bits: al from intro, al from intro_move, al from demo_fight, al from menu_move, ax from pause_for
; bits: ax from ctl_buttons_pressed, ax from ctl_buttons_or_enter, joysticks
PLAYER_ONE      equ 0x01
PLAYER_TWO      equ 0x02

; bits: al from ctl_buttons_pressed, al from ctl_buttons_or_enter, al from pause_for
; bits: al from high_scores_screen, al from credits_screen, al from intro, al from intro_move
; bits: al from demo_fight, al from menu_move
ANY_KEY         equ 0x40
ESCAPE          equ 0x80

; ---- the game around the fights ----
; one: bx from round_play
ROUND_WON       equ 0
ROUND_DRAWN     equ 2
ROUND_QUIT      equ 4
ROUND_DOUBLE_KO equ 6

; as sound_begin_routines has them
; one: sound_card, bx of sound_begin, bl of sound_begin, sound_now
CARD_NONE       equ 0x0
CARD_MT32       equ 0x2
CARD_ADLIB      equ 0x4
CARD_SB         equ 0x6
CARD_SPEAKER    equ 0x8
CARD_MT32_AND_SB equ 0xA

; sound effects, by the names of their files
; one: al of play_sound, al of mt32_sound, al of _sfxPlay, al of speaker_sound, al of adlib_sound
SOUND_BALL      equ 0x00
SOUND_BIRD      equ 0x01
SOUND_BITE      equ 0x02
SOUND_BLIP      equ 0x03
SOUND_BLOCK     equ 0x04
SOUND_BUZZ      equ 0x05
SOUND_CHUCK     equ 0x06
SOUND_CYCLONE   equ 0x07
SOUND_DEDF      equ 0x08
SOUND_DRAGON    equ 0x09
SOUND_FIGHT     equ 0x0A
SOUND_FIRE      equ 0x0B
SOUND_FLAME     equ 0x0C
SOUND_GETDAT    equ 0x0D
SOUND_HAHA      equ 0x0E
SOUND_HOWL      equ 0x0F
SOUND_KICK      equ 0x10
SOUND_KICK1     equ 0x11
SOUND_PAUSE     equ 0x12
SOUND_PUNCH     equ 0x13
SOUND_PUNCH1    equ 0x14
SOUND_QUAKE     equ 0x15
SOUND_SCREAM    equ 0x16
SOUND_SLAP      equ 0x17
SOUND_SONIC     equ 0x18
SOUND_TIGER     equ 0x19
SOUND_UCUT      equ 0x1A
SOUND_WHOOSH    equ 0x1B
SOUND_YAP       equ 0x1C
SOUND_YOGA      equ 0x1D

; ---- text ----
; bits: bp of font_text, bp of str_add, bp of _fntChar, String.font
FONT_TEXT       equ 0x0002
FONT_TALL       equ 0x0003
FONT_LARGE      equ 0x0004
FONT_LARGE_THIN equ 0x0005
FONT_CLEAR      equ 0x4000
FONT_SOLID      equ 0x8000

; bits: String.flags
STR_DRAWN       equ 0x0001
STR_USED        equ 0x0002
STR_HAS_MEMORY  equ 0x0004
STR_REMOVE      equ 0x0008

; ---- resources ----
; bits: ResEntry.flags
RES_PACKED      equ 0x03
RES_LOADED      equ 0x04
RES_KEEP        equ 0x08
RES_FILE        equ 0x70
RES_IS_OPEN     equ 0x80

; ---- the keyboard: key_state + SC_... is FFh while that key is held ----
; one: al of key_pressed, al from key_find, al from key_code
SC_ESC          equ 0x01
SC_R            equ 0x13
SC_P            equ 0x19
SC_ENTER        equ 0x1C
SC_CTRL         equ 0x1D
SC_S            equ 0x1F
SC_LEFT_SHIFT   equ 0x2A
SC_X            equ 0x2D
SC_M            equ 0x32
SC_RIGHT_SHIFT  equ 0x36
SC_ALT          equ 0x38
SC_F1           equ 0x3B
SC_F2           equ 0x3C
SC_F5           equ 0x3F
SC_F6           equ 0x40
SC_F10          equ 0x44
SC_DEL          equ 0x53
SC_F11          equ 0x57
SC_F12          equ 0x58

; ---- the BIOS's own variables, in segment 40h ----
; one: the BIOS
BIOS_SHIFTS     equ 0x17        ; bits 4 to 7: Scroll, Num, Caps and Insert are on
BIOS_SHIFTS_2   equ 0x18
BIOS_KEYS_HEAD  equ 0x1A        ; the keys typed: the next to read, and where the next goes
BIOS_KEYS_TAIL  equ 0x1C
BIOS_RESET_FLAG equ 0x72        ; 1234h: start the PC again without testing its memory

; ---- the PC's ports ----
; one: dx of port
PIC_COMMAND     equ 0x020       ; the interrupt controller: 20h says that one is over
PIT_0           equ 0x040       ; the timer: the clock's interrupt
PIT_2           equ 0x042       ; the speaker's pitch
PIT_MODE        equ 0x043
KEYBOARD_DATA   equ 0x060
SYSTEM_CONTROL  equ 0x061       ; bits 0 and 1 are the speaker, bit 7 thanks the keyboard
GAME_PORT       equ 0x201
MPU_DATA        equ 0x330       ; the MPU-401, for the MT-32
MPU_STATUS      equ 0x331       ; and its commands
OPL_ADDRESS     equ 0x388       ; the AdLib
OPL_DATA        equ 0x389
VGA_SEQUENCER   equ 0x3C4
VGA_DAC_READ    equ 0x3C7
VGA_DAC_WRITE   equ 0x3C8
VGA_DAC_DATA    equ 0x3C9
VGA_STATUS      equ 0x3DA       ; bit 3: the picture is flying back

; what the AdLib's registers are for; each voice, or operator, has its own from there on
; one: al of fm_write
OPL_TEST        equ 0x01
OPL_KEYBOARD    equ 0x08
OPL_MULTIPLIER  equ 0x20        ; and the bits for tremolo, vibrato, sustain and rate scaling
OPL_LEVEL       equ 0x40
OPL_ATTACK      equ 0x60        ; and decay
OPL_SUSTAIN     equ 0x80        ; and release
OPL_PITCH       equ 0xA0
OPL_ON          equ 0xB0        ; and the high bits of the pitch
OPL_DRUMS       equ 0xBD
OPL_FEEDBACK    equ 0xC0
OPL_WAVE        equ 0xE0

; one: al of midi_command, al of midi_uart
MPU_UART        equ 0x3F
MPU_SYSEX       equ 0xDF
MPU_RESET       equ 0xFF

; one: al of midi_send
MIDI_NO_CONTROLS  equ 0x79      ; all controllers back
MIDI_NOTES_OFF    equ 0x7B
MIDI_CONTROL      equ 0xB0      ; a controller, on channel 1
MIDI_CONTROL_CH2  equ 0xB1
MIDI_CONTROL_CH10 equ 0xB9
MIDI_SYSEX        equ 0xF0
MIDI_SYSEX_END    equ 0xF7
