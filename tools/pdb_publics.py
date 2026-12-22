"""Dump public symbols (S_PUB32) of an MSF 7.0 PDB as "RVA<TAB>name" lines.

usage: pdb_publics.py PDB EXE OUT.tsv
The EXE gives the section table that turns segment:offset into an RVA.
"""
import struct, sys
import pefile


def read_msf(path):
    d = open(path, 'rb').read()
    magic = b'Microsoft C/C++ MSF 7.00\r\n\x1aDS\0\0\0'
    assert d[:len(magic)] == magic, 'not an MSF 7.0 PDB'
    bs, _fpm, nblocks, dirbytes, _unk, blockmap = struct.unpack_from('<6I', d, 32)
    ndirblocks = (dirbytes + bs - 1) // bs
    dir_block_idx = struct.unpack_from('<%dI' % ndirblocks, d, blockmap * bs)
    dirdata = b''.join(d[b * bs:(b + 1) * bs] for b in dir_block_idx)[:dirbytes]
    nstreams, = struct.unpack_from('<I', dirdata, 0)
    sizes = struct.unpack_from('<%dI' % nstreams, dirdata, 4)
    o = 4 + 4 * nstreams
    streams = []
    for sz in sizes:
        if sz == 0xFFFFFFFF:
            streams.append(b'')
            continue
        n = (sz + bs - 1) // bs
        blocks = struct.unpack_from('<%dI' % n, dirdata, o)
        o += 4 * n
        streams.append(b''.join(d[b * bs:(b + 1) * bs] for b in blocks)[:sz])
    return streams


def main():
    pdb, exe, out = sys.argv[1:4]
    streams = read_msf(pdb)
    dbi = streams[3]
    symrec = struct.unpack_from('<H', dbi, 20)[0]
    pe = pefile.PE(exe, fast_load=True)
    secva = [s.VirtualAddress for s in pe.sections]
    data = streams[symrec]
    o = 0
    n = 0
    with open(out, 'w', encoding='utf-8') as f:
        while o + 4 <= len(data):
            reclen, kind = struct.unpack_from('<HH', data, o)
            if reclen < 2:
                break
            if kind == 0x110E:  # S_PUB32
                flags, off, seg = struct.unpack_from('<IIH', data, o + 4)
                name = data[o + 14:data.index(b'\0', o + 14)].decode('latin1')
                if 1 <= seg <= len(secva):
                    f.write('%08X\t%d\t%s\n' % (secva[seg - 1] + off, flags & 2 and 1 or 0, name))
                    n += 1
            o += reclen + 2
    print(n, 'publics written')


if __name__ == '__main__':
    main()
