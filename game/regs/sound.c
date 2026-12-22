/* regs/sound.c - the routines of sound.h, and sys.c's joystick and end, as the original calls them, for the checks */
#include "../x86.h"
#include "../gme.h"
#include "../sound.h"

#define KEEP(...) do { const Cpu keep = cpu; __VA_ARGS__; cpu = keep; } while (0)

/* ---- snd.c ---- */

// @lift A021 near junk ax cx dx flags
void regs_track_headers(void) { track_headers(); es = track_seg; si = track_at; }
// @lift 9BC6 near junk flags
void regs_song_load(void) { KEEP(song_load(si)); }
// @lift 9CBF near junk ax flags
void regs_speaker_pitch(void) { speaker_pitch(bx); }
// @lift 99D4 near junk ax flags
void speaker_end(void) { speaker_stop(); }
// @lift 985D near junk ax cx dx si di bp es flags
void regs_sound_begin(void) { bx = bl; KEEP(sound_begin(bl)); }
// @lift 99AB near junk ax bx cx dx si di bp es flags
void regs_song_end(void) { song_end(bl); }
// @lift 9977 near junk ax bx cx dx si di bp es flags
void regs_mt32_and_sb_end(void) { mt32_and_sb_end(); }
// @lift 9A5A near junk ax cx dx si di bp es flags
void regs_adlib_effects_end(void) { adlib_effects_end(); bx = 0; }
// @lift 9A20 near junk ax cx dx si di bp es flags
/* bx: the card to go on with */
void regs_sound_effects_end(void) { bx = sound_effects_end(); }
// @lift 9A9A near junk ax bx dx flags
void regs_mt32_sound(void) { mt32_sound(al); }
// @lift 9AA2 near junk ax bx cx dx si di bp es flags
void regs_sb_sound(void) { sb_sound(al); }
// @lift 9AED near junk ax bx si flags
void regs_speaker_sound(void) { KEEP(speaker_sound(al)); }
// @lift 9B0E near junk ax bx cx dx si di bp es flags
void regs_adlib_sound(void) { adlib_sound(al); }
// @lift 9A66 near junk flags
void regs_play_sound(void) { KEEP(play_sound(al)); }
// @lift 9B4E near junk ax bx dx flags
void regs_mt32_sound_test(void) { mt32_sound_test(al); }
// @lift 9B52 near junk ax bx cx dx si di bp es flags
void regs_sb_sound_test(void) { sb_sound_test(al); }
// @lift 9B9D near junk ax bx si flags
void regs_speaker_sound_test(void) { KEEP(speaker_sound_test(al)); }
// @lift 9BBE near junk ax bx cx dx si di bp es flags
void regs_adlib_sound_test(void) { adlib_sound_test(al); }
// @lift 9B1A near junk flags
void regs_sound_test(void) { KEEP(sound_test(al)); }
// @lift 9F8A near junk ax bx si flags
void regs_song_read(void) { KEEP(song_read()); }
// @lift 9D42 near junk ax bx si flags
void regs_song_read_2(void) { KEEP(song_read()); }
// @lift 9CD6 near junk ax bx cx dx si di bp es flags
void regs_music_play(void) { music_play(al); }
// @lift A439 near junk bx cx dx si di bp es flags
/* ax: ticks to the next */
void regs_song_play(void) { ax = song_play(); }

/* ---- midi.c ---- */

// @lift A2CE near junk dx flags
void regs_midi_send(void) { midi_send(al); }
// @lift A2E2 near junk dx flags
void regs_midi_receive(void) { al = midi_receive(); }
// @lift A29C near junk ax dx flags
void regs_midi_command(void) { midi_command(al); }
// @lift A30B near junk ax bx dx si flags
void regs_mt32_message(void) { mt32_message(si); }
// @lift A229 near junk bx cx dx flags
void regs_track_number(void) { uint16_t at = si; ax = track_number(es, &at); si = at; }
// @lift A244 near junk bx cx dx flags
void regs_track_meta(void) { uint16_t at = si; ax = track_meta(al, &at) ? 0xFFFF : 0; si = at; }
// @lift A27C near junk ax bx dx flags
void regs_midi_long(void) { uint16_t at = si; midi_long(al, &at); si = at; }
// @lift A06B near junk bx cx dx si es flags
void regs_midi_play(void) { ax = midi_play(); }
// @lift 9FD8 near junk ax bx cx dx si es flags
void regs_midi_song_begin(void) { midi_song_begin(es, si, ax); }
// @lift 9FB8 near junk ax bx cx dx si es flags
void regs_midi_song(void) { midi_song(V8(0x50F1)); }
// @lift 9F82 near junk ax cx dx flags
void midi_end_2(void) { midi_end(); }
// @lift A0E7 near junk ax bx cx dx si di es flags
void regs_midi_received(void) { midi_received(al); }
// @lift 9DAF near junk ax bx cx dx flags
void regs_midi_effect(void) { midi_effect(al); }

static void effect_event(void) { uint16_t at = si; midi_effect_event(&at); si = at; }
// @lift 9F1B near junk ax bx cx dx flags
void regs_midi_effect_event(void) { effect_event(); }
// @lift 9F17 near junk ax bx cx dx flags
void regs_midi_effect_event_2(void) { effect_event(); }
// @lift 9E78 near junk bx cx dx si es flags
void regs_midi_effects_play(void) { ax = midi_effects_play(); }

/* ---- fm.c ---- */

// @lift A9A4 near junk ax dx flags
void regs_fm_write(void) { fm_write(al, ah); }
// @lift A8AF near junk ax dx di flags
void regs_fm_pitch(void) { bx = fm_pitch(al, bl, cx, dl); cl = 5; }
// @lift A658 near junk ax dx di flags
void regs_voice_off(void) { bx = voice_off(al, bl, cl); cx = 0x2005; }
// @lift A5DC near junk ax bx cx dx di flags
void regs_voice_on(void) { voice_on(al, bl, cl); }
// @lift A6A7 near junk ax bx cx dx di bp flags
void regs_voices_off(void) { voices_off(bl); }
// @lift A7B6 near junk ax bx cx dx flags
void regs_fm_operator(void) { fm_operator(al, bl, si); }
// @lift A864 near junk ax dx flags
void regs_fm_feedback(void) { fm_feedback(si); }
// @lift A77A near junk ax bx cx dx flags
void regs_voice_sound(void) { voice_sound(al, si, di); }
// @lift A741 near junk ax bx cx dx si di bp flags
void regs_voice_sounds(void) { voice_sounds(si); }
// @lift A405 near junk ax bx cx dx si flags
void regs_fm_song_begin(void) { fm_song_begin(es, si, ax); }
// @lift A397 near junk ax bx cx dx si di bp es flags
/* the original counts these from 15 */
void regs_fm_song(void) { fm_song(al - 15); }
// @lift 9F86 near junk ax bx cx dx si di bp es flags
void regs_fm_song_2(void) { fm_song(al - 15); }
// @lift A42D near junk ax bx cx dx di bp flags
void regs_fm_end(void) { fm_end(bl); }

/* ---- adl.c ---- */

// @lift fx:0555 far junk ax cx dx di flags
void regs_adlib_fx_end(void) { adlib_fx_end(); bx = 0; }
// @lift fx:0749 far junk bx flags
void regs_adlib_fx_play(void) { adlib_fx_play(al); }

/* ---- sys.c ---- */

// @lift 2C86 near junk ax bx cx dx bp zf
/* Carry: it is not there */
void regs_stick_read(void) { set_cf(!stick_read((Stick *)&V8(si))); }
// @lift 003E far nocheck
void regs_quit(void) { quit(dx); }
