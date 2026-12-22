/* names.h - the numbers the game has for its fighters, stages, moves, sounds and pictures. The pictures have
 * the names the game itself has for them in INDEX.SF2 */
#ifndef GAME_NAMES_H
#define GAME_NAMES_H

/* fighters are numbered times 2, to index tables of words */
enum { KEN = 0, GUILE = 2, E_HONDA = 4, RYU = 6, ZANGIEF = 8, CHUN_LI = 0xA, DHALSIM = 0xC, BLANKA = 0xE,
       BALROG = 0x10, VEGA = 0x12, SAGAT = 0x14, M_BISON = 0x16 };

/* so are the stages: a fighter's own has his number, and after them come the three bonus stages */
enum { CARS = 0x18, BARRELS = 0x1A, DRUMS = 0x1C };

/* Moves. What the last six are depends on the fighter: holds and throws, and special moves. Ken's and Ryu's
 * special moves are the cyclone kick, the fireball and the dragon punch, in that order */
enum { MOVE_AIR_FIRST = 0x18, MOVE_AIR_LAST = 0x27,             /* punches and kicks in a jump */
       MOVE_THROW = 0x28, MOVE_THROW_LAST = 0x2B,               /* throws in the air */
       MOVE_HOLD_1 = 0x2C, MOVE_HOLD_2 = 0x2D, MOVE_HOLD_FIRST = 0x2C, MOVE_HOLD_LAST = 0x33,
       MOVE_SPECIAL_1 = 0x34, MOVE_SPECIAL_2 = 0x35, MOVE_SPECIAL_3 = 0x36, MOVE_SPECIAL_4 = 0x37,
       MOVE_SPECIAL_FIRST = 0x34, MOVE_SPECIAL_LAST = 0x37,
       MOVE_JUMP_LEFT_TOO = 0x38, MOVE_JUMP_RIGHT_TOO = 0x39,
       MOVE_HURT = 0x3A, MOVE_BLOCK = 0x3E, MOVE_BLOCK_LOW = 0x3F, MOVE_FORWARDS = 0x40, MOVE_BACK = 0x41,
       MOVE_JUMP = 0x42, MOVE_JUMP_LEFT = 0x43, MOVE_JUMP_RIGHT = 0x44, MOVE_RISE = 0x45, MOVE_GO_DOWN = 0x46,
       MOVE_STAND = 0x47, MOVE_CROUCH = 0x48, MOVE_LAST = 0x4B };
#define IS_SPECIAL(m) ((m) >= MOVE_SPECIAL_FIRST && (m) <= MOVE_SPECIAL_LAST)
#define IS_JUMP(m) ((m) >= MOVE_JUMP && (m) <= MOVE_JUMP_RIGHT)

/* Actions: what is seen of a move. OBJ_ACTION has them times 4: ACTION(ACT_WALK) */
enum { ACT_HURT = 0, ACT_HURT_IN_AIR = 2, ACT_WALK = 4, ACT_STAND = 6, ACT_BLOCK = 0xA, ACT_BLOCK_LOW = 0xB, ACT_FALL = 0xD,
       ACT_WINS_ROUND = 0xE, ACT_WINS = 0xF, ACT_DIZZY = 0x30, ACT_SHOCKED = 0x32, ACT_BURNS = 0x3D };
#define ACTION(a) ((a) * 4)

/* sound effects, by the names of their files */
enum { SOUND_BALL = 0, SOUND_BIRD = 1, SOUND_BITE = 2, SOUND_BLIP = 3, SOUND_BLOCK = 4, SOUND_BUZZ = 5, SOUND_CHUCK = 6,
       SOUND_CYCLONE = 7, SOUND_DEDF = 8, SOUND_DRAGON = 9, SOUND_FIGHT = 0xA, SOUND_FIRE = 0xB, SOUND_FLAME = 0xC,
       SOUND_GETDAT = 0xD, SOUND_HAHA = 0xE, SOUND_HOWL = 0xF, SOUND_KICK = 0x10, SOUND_KICK1 = 0x11, SOUND_PAUSE = 0x12,
       SOUND_PUNCH = 0x13, SOUND_PUNCH1 = 0x14, SOUND_QUAKE = 0x15, SOUND_SCREAM = 0x16, SOUND_SLAP = 0x17,
       SOUND_SONIC = 0x18, SOUND_TIGER = 0x19, SOUND_UCUT = 0x1A, SOUND_WHOOSH = 0x1B, SOUND_YAP = 0x1C, SOUND_YOGA = 0x1D };

/* Resources: FFFFh is the first in INDEX.SF2, FFFEh the second. pal: colours, spr: a picture that can be
 * clear in places, lin: one that is not, mit: music */
enum {
       PAL_BOATCONE = 0xF1B5, PAL_VSLOGO = 0xF2AC, PAL_SF2SLOGO = 0xF2AF, PAL_SF2BLOGO = 0xF2B0,
       PAL_SELECMAP = 0xF2B1, PAL_PLANE000 = 0xF2B2, PAL_INTROPR1 = 0xF2B3, PAL_INTROPL1 = 0xF2B4,
       PAL_INTROBOT = 0xF2B5, PAL_ICONJOY1 = 0xF2B6, PAL_ICONEASY = 0xF2B7, PAL_GENERAL = 0xF2B8,
       PAL_FLAG_CRO = 0xF2B9, PAL_EASYMESS = 0xF2C6, PAL_DRUGSPIC = 0xF2C7, PAL_DISKLOGO = 0xF2C8,
       PAL_CARDSPK0 = 0xF2C9, PAL_CARDROLD = 0xF2CA, SPR_WON1LOGO = 0xF2CB, SPR_VSLOGO = 0xF2CC,
       SPR_SHAD0001 = 0xF2D7, SPR_SF2SLOGO = 0xF2D8, SPR_SELETCUR = 0xF2D9, SPR_PLAY2SEL = 0xF2DA,
       SPR_PLAY1SEL = 0xF2DB, SPR_INTROPR2 = 0xF2EE, SPR_INTROPR1 = 0xF2EF, SPR_INTROPL2 = 0xF2F0,
       SPR_INTROPL1 = 0xF2F1, SPR_ICONTIM1 = 0xF2F2, SPR_ICONTIM0 = 0xF2F3, SPR_ICONCURS = 0xF2FF,
       SPR_FLAG_CRO = 0xF30E, SPR_DISKLOGO = 0xF331, SPR_COUNTDN1 = 0xF332, SPR_COUNTDN0 = 0xF333,
       SPR_BLANKSPR = 0xF33A, LIN_SF2BLOGO = 0xF33B, LIN_SELECMAP = 0xF33C, LIN_KOF = 0xF33D, LIN_KO = 0xF33E,
       LIN_INTROTOP = 0xF33F, LIN_INTROBOT = 0xF340, LIN_EASYMESS = 0xF351, LIN_DRUGSPIC = 0xF352,
       LIN_DOUBLEKO = 0xF353, PAL_FLAMEL00 = 0xF354, PAL_CARFRM00 = 0xF356, PAL_BARLFRM0 = 0xF35A,
       SPR_CARTYRES = 0xF375, MIT_RFX = 0xF412,
};
#endif
