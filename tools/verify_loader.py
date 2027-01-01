"""Verify loader PE/TLS layout without launching the game (Python standard library)."""
import argparse
import struct
from pathlib import Path


class PE:
    def __init__(self, filename):
        self.data = Path(filename).read_bytes()
        assert self.data[:2] == b'MZ', 'Missing DOS signature'
        self.nt = self.u32(0x3C)
        assert self.data[self.nt:self.nt + 4] == b'PE\0\0', 'Missing PE signature'
        assert self.u16(self.nt + 4) == 0x8664, 'Expected AMD64 image'
        self.opt = self.nt + 24
        assert self.u16(self.opt) == 0x20B, 'Expected PE32+'
        self.base = self.u64(self.opt + 24)
        self.sections = self.opt + self.u16(self.nt + 20)

    def u16(self, offset):
        return struct.unpack_from('<H', self.data, offset)[0]

    def u32(self, offset):
        return struct.unpack_from('<I', self.data, offset)[0]

    def u64(self, offset):
        return struct.unpack_from('<Q', self.data, offset)[0]

    def raw(self, rva):
        for i in range(self.u16(self.nt + 6)):
            section = self.sections + 40 * i
            va = self.u32(section + 12)
            size = self.u32(section + 16)
            if va <= rva < va + size:
                return rva - va + self.u32(section + 20)
        raise AssertionError(f'RVA {rva:#x} has no file data')

    def tls(self):
        rva = self.u32(self.opt + 112 + 9 * 8)
        assert rva, 'Missing TLS directory'
        return struct.unpack_from('<QQQQII', self.data, self.raw(rva))

    def mapped_u32(self, rva):
        for i in range(self.u16(self.nt + 6)):
            section = self.sections + 40 * i
            va = self.u32(section + 12)
            virtual_size = self.u32(section + 8)
            raw_size = self.u32(section + 16)
            if va <= rva and rva + 4 <= va + virtual_size:
                offset = rva - va
                raw = self.u32(section + 20)
                stored = self.data[raw + offset:raw + min(offset + 4, raw_size)] if offset < raw_size else b''
                return int.from_bytes(stored.ljust(4, b'\0'), 'little')
        raise AssertionError(f'RVA {rva:#x} is outside mapped sections')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('loader', type=Path)
    parser.add_argument('--game', type=Path)
    parser.add_argument('--tlsdll', type=Path)
    args = parser.parse_args()
    image = PE(args.loader)
    assert image.base == 0x160000000, 'Loader overlaps the game preferred base'
    assert not image.u16(image.nt + 22) & 0x2000, 'Loader must be an EXE'
    assert not image.u16(image.opt + 70) & 0x40, 'ASLR must be disabled'
    assert image.u16(image.opt + 68) == 3, 'Expected Windows console subsystem'
    _, _, index, callbacks, _, _ = image.tls()
    assert image.mapped_u32(index - image.base) == 0, 'Unexpected initial client TLS index'
    assert image.u64(image.raw(callbacks - image.base)), 'Missing client TLS callbacks'
    helper_path = args.tlsdll or args.loader.parent / 'tlsdll.dll'
    helper = PE(helper_path)
    assert helper.u16(helper.nt + 22) & 0x2000, 'TLS helper must be a DLL'
    assert helper.u32(helper.opt + 16), 'TLS helper requires an entry point'
    assert helper.u32(helper.opt + 120), 'TLS helper requires its KERNEL32 dependency'
    start, end, helper_index, _, _, _ = helper.tls()
    assert end - start >= 0x2000, 'TLS helper is missing its backing storage'
    assert helper.mapped_u32(helper_index - helper.base) == 0, 'Unexpected initial helper TLS index'
    assert helper.data in image.data, 'Built TLS DLL is not embedded in the client'
    if args.game:
        game = PE(args.game)
        assert game.base == 0x140000000, 'Unsupported game base'
        assert game.u32(game.raw(0x6666)) == 0x68A94424, 'Unsupported game signature'
        game_start, game_end, _, _, zero_fill, _ = game.tls()
        assert game_end - game_start + zero_fill <= 0x2000, 'Game TLS exceeds TLS DLL capacity'
    print(f'PASS: {args.loader} (base, EXE flags, subsystem, TLS callbacks, embedded TLS DLL)')


if __name__ == '__main__':
    main()
