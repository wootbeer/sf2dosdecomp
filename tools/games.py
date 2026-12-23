"""What the tools know about the game. SF2.EXE is the shipped program. SF2.EX_ is an earlier
build of it that came in the same folder: optional, and built the same way."""
GAMES = {
    'sf2': {
        'title': 'Street Fighter II (1992, U.S. Gold / Creative Materials) - SF2.EXE',
        'exe': 'SF2.EXE', 'asm': 'SF2.ASM',
        'sha1': 'b9e0deaa13a8053836fa048dab012e78c0b0d00f',
        # name, paragraph, end (linear), has code. A segment starts where the one before ends,
        # which can be inside its first paragraph (the linker packed them)
        'segments': [('code', 0x0000, 0xAA43, True), ('data', 0x0AA4, 0x12A40, False),
                     ('errors', 0x12A4, 0x137EC, False)],
        'entries': [('code', 0x04E6)],
        # tables of routines: segment, offset, entries, step in bytes
        'tables': [('data', 0x0322, 6, 4), ('data', 0x25CC, 15, 2), ('data', 0x25EA, 15, 2), ('data', 0x2608, 15, 2),
                   ('data', 0x2F37, 5, 2), ('data', 0x3BF9, 12, 2), ('data', 0x4494, 16, 2),
                   ('code', 0x0918, 4, 2), ('code', 0x45C0, 4, 2), ('code', 0x5029, 4, 2), ('code', 0x22B3, 12, 2)] +
                  [('code', t, 5, 2) for t in (0x602C, 0x6999, 0x6AF9, 0x6D25, 0x6E69, 0x6EAA, 0x701C, 0x7081,
                                               0x70B9, 0x7E11)] +
                  [('code', t, 6, 2) for t in (0x9875, 0x996B, 0x99FF, 0x9A2A, 0x9A8E, 0x9B42, 0x9C13)],
        # "push cs / call fatal / dw message": the message's offset in the errors segment follows the
        # call, which does not return
        'fatal': 0x0134,
        # variables kept in the code segment: start, end
        'code_data': [(0x02D0, 0x04E6), (0x2EE2, 0x2EE6), (0x34EE, 0x34F2), (0x55C3, 0x55C4), (0x56E6, 0x56E7),
                      (0x8937, 0x893F), (0x9CD2, 0x9CD6), (0xA9D7, 0xA9DF), (0xAA08, 0xAA09)],
        # the order the linker wrote the relocations in (indices into the list sorted by address)
        'reloc_order': [2, 1, 0, 3, 6, 5, 4, 7, 13, 12, 11, 10, 9, 8, 15, 14],
        'exe_hdr': dict(cs=0, ip=0x04E6, ss=0x137F, sp=0x0400, minalloc=0x40, maxalloc=0x40),
    },
    'sf2old': {
        'title': 'Street Fighter II (1992, U.S. Gold / Creative Materials) - SF2.EX_, an earlier build',
        # how far its code and variables are from SF2.EXE's: first, end, by. hit_shots and blanka_move differ
        'code_moved': [(0, 0x25AD, 0), (0x26A4, 0x6E77, -0x7D), (0x6E77, 0xAA44, -0x76)], 'data_moved': 0x0A,
        'exe': 'SF2.EX_', 'asm': 'SF2OLD.ASM',
        'sha1': 'e859f629444e658d42c32c73f9fc7e8f7bacc678',
        'segments': [('code', 0x0000, 0xA9CD, True), ('data', 0x0A9C, 0x129D0, False),
                     ('errors', 0x129D, 0x13776, False)],
        'entries': [('code', 0x04E6)],
        'tables': [('data', 0x032C, 6, 4), ('data', 0x25D6, 15, 2), ('data', 0x25F4, 15, 2), ('data', 0x2612, 15, 2),
                   ('data', 0x2F41, 5, 2), ('data', 0x3C03, 12, 2), ('data', 0x449E, 16, 2),
                   ('code', 0x0918, 4, 2), ('code', 0x4543, 4, 2), ('code', 0x4FAC, 4, 2), ('code', 0x22B3, 12, 2)] +
                  [('code', t, 5, 2) for t in (0x5FAF, 0x691C, 0x6A7C, 0x6CA8, 0x6DEC, 0x6E34, 0x6FA6, 0x700B,
                                               0x7043, 0x7D9B)] +
                  [('code', t, 6, 2) for t in (0x97FF, 0x98F5, 0x9989, 0x99B4, 0x9A18, 0x9ACC, 0x9B9D)],
        'fatal': 0x0134,
        'code_data': [(0x02D0, 0x04E6), (0x2E65, 0x2E69), (0x3471, 0x3475), (0x5546, 0x5547), (0x5669, 0x566A),
                      (0x88C1, 0x88C9), (0x9C5C, 0x9C60), (0xA961, 0xA969), (0xA992, 0xA993)],
        # the order the linker wrote the relocations in (indices into the list sorted by address)
        'reloc_order': [2, 1, 0, 3, 6, 5, 4, 7, 13, 12, 11, 10, 9, 8, 15, 14],
        'exe_hdr': dict(cs=0, ip=0x04E6, ss=0x1378, sp=0x0400, minalloc=0x40, maxalloc=0x40),
        'optional': True,
    },
}
