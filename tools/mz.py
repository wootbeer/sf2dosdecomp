"""A plain (not packed) DOS EXE: header, relocations, image."""
import struct


class Exe:
    def __init__(self, data):
        h = struct.unpack('<2s13H', data[:28])
        if h[0] != b'MZ':
            raise SystemExit('not an EXE')
        self.last, self.pages, n, self.hdr = h[1], h[2], h[3], h[4] * 16
        self.minalloc, self.maxalloc, self.ss, self.sp = h[5:9]
        self.ip, self.cs, reltab = h[10], h[11], h[12]
        self.header = data[:self.hdr]
        size = self.pages * 512 - (512 - self.last if self.last else 0)
        self.image = data[self.hdr:size]
        self.tail = data[size:]
        # (offset, segment), in the file's order
        self.relocs = [struct.unpack_from('<HH', data, reltab + 4 * i) for i in range(n)]


def pack(image, relocs, h):
    """The EXE of an image: a 1Eh byte header, the relocations, padding to a paragraph."""
    hdr = (0x1E + 4 * len(relocs) + 15) // 16 * 16
    total = hdr + len(image)
    out = bytearray(hdr)
    struct.pack_into('<2s13H', out, 0, b'MZ', total % 512, (total + 511) // 512, len(relocs), hdr // 16,
                     h['minalloc'], h['maxalloc'], h['ss'], h['sp'], 0, h['ip'], h['cs'], 0x1E, 0)
    for i, (o, s) in enumerate(relocs):
        struct.pack_into('<HH', out, 0x1E + 4 * i, o, s)
    return bytes(out) + image
