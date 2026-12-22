"""Read, write and merge Empire at War text files (MasterTextFile_*.dat).

Format (checked on FoC's mastertextfile_english.dat, 2026-11-29): uint32 count; count records of
{uint32 crc32(key), uint32 value length in UTF-16 units, uint32 key length in bytes}; then all
values (UTF-16LE, no terminators) in record order; then all keys (ASCII) in the same order.
Records are sorted by crc32 so the game can binary-search them.

usage:
  mastertext.py stats FILE
  mastertext.py merge BASE.dat OVER.dat OUT.dat   # BASE's entries, OVER's values where OVER has the key
  mastertext.py diff A.dat B.dat                  # keys only in A, only in B
"""
import struct, sys, zlib


def read(path):
    d = open(path, 'rb').read()
    n, = struct.unpack_from('<I', d, 0)
    recs = [struct.unpack_from('<III', d, 4 + 12 * i) for i in range(n)]
    o = 4 + 12 * n
    vals = []
    for _crc, vl, _kl in recs:
        vals.append(d[o:o + 2 * vl].decode('utf-16-le'))
        o += 2 * vl
    keys = []
    for _crc, _vl, kl in recs:
        keys.append(d[o:o + kl].decode('latin-1'))
        o += kl
    if o != len(d):
        raise ValueError('%s: %d trailing bytes, not a text file of this format' % (path, len(d) - o))
    return list(zip(keys, vals))  # a list: the game's files repeat a few keys


def write(path, items):
    items = sorted(items, key=lambda kv: zlib.crc32(kv[0].encode('latin-1')) & 0xFFFFFFFF)
    out = [struct.pack('<I', len(items))]
    for k, v in items:
        out.append(struct.pack('<III', zlib.crc32(k.encode('latin-1')) & 0xFFFFFFFF, len(v.encode('utf-16-le')) // 2,
                               len(k.encode('latin-1'))))
    for _k, v in items:
        out.append(v.encode('utf-16-le'))
    for k, _v in items:
        out.append(k.encode('latin-1'))
    open(path, 'wb').write(b''.join(out))


def main():
    cmd = sys.argv[1]
    if cmd == 'stats':
        t = read(sys.argv[2])
        print(len(t), 'strings')
        for k, v in t[:5]:
            print(' ', k, '=', v[:80])
    elif cmd == 'merge':
        base, over = read(sys.argv[2]), dict(read(sys.argv[3]))
        n = 0
        for i, (k, v) in enumerate(base):
            if over.get(k):
                base[i] = (k, over[k])
                n += 1
        write(sys.argv[4], base)
        print('merged: %d of %d strings from %s' % (n, len(base), sys.argv[3]))
    elif cmd == 'diff':
        a, b = dict(read(sys.argv[2])), dict(read(sys.argv[3]))
        print('only in A:', len(set(a) - set(b)), ' only in B:', len(set(b) - set(a)), ' both:', len(set(a) & set(b)))
    else:
        print(__doc__)


if __name__ == '__main__':
    main()
