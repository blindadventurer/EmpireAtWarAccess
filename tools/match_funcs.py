"""Find functions of StarWarsI.exe (named by its PDB) in StarWarsG.exe by their bytes.

usage: match_funcs.py PUBLICS.tsv StarWarsI.exe StarWarsG.exe name [name ...]

Each function's extent comes from .pdata. Its bytes are compared with every .pdata
function of the target with the same length (+-4 bytes); rel32 operands of call/jmp
(E8/E9) and RIP-relative displacements are masked, because they move between builds.
Prints, per name, the candidates with the share of equal bytes. A match is believable
when one candidate is clearly best (>= 0.9) and is unique.
"""
import struct, sys
import pefile


def funcs(path):
    pe = pefile.PE(path, fast_load=True)
    img = pe.get_memory_mapped_image()
    pd = [s for s in pe.sections if s.Name.startswith(b'.pdata')][0]
    d = pd.get_data()
    out = {}
    for i in range(0, len(d) - 11, 12):
        b, e, _u = struct.unpack_from('<III', d, i)
        if b and e > b:
            out[b] = e
    return img, out


def mask(code):
    """Bytes with likely-relocated operands set to None."""
    m = list(code)
    i = 0
    n = len(code)
    while i < n:
        c = code[i]
        if c in (0xE8, 0xE9) and i + 5 <= n:
            for k in range(1, 5):
                m[i + k] = None
            i += 5
            continue
        # ModRM with RIP-relative addressing: mod=00, rm=101 -> disp32 follows
        if i + 6 <= n and (code[i + 1] & 0xC7) == 0x05 and c in (0x8B, 0x89, 0x8D, 0x3B, 0x39, 0x03, 0x2B, 0x33, 0x0B, 0x23, 0x80, 0x81, 0x83, 0xC7, 0xC6, 0xFF, 0x38, 0x3A, 0x88, 0x8A, 0x0F):
            for k in range(2, 6):
                m[i + k] = None
            i += 6
            continue
        i += 1
    return m


def score(a, b):
    n = min(len(a), len(b))
    if n == 0:
        return 0.0
    same = sum(1 for x, y in zip(a, b) if x is None or y is None or x == y)
    return same / max(len(a), len(b))


def main():
    pubs, iexe, gexe = sys.argv[1:4]
    names = sys.argv[4:]
    rva = {}
    for line in open(pubs, encoding='utf-8'):
        r, code, name = line.rstrip('\n').split('\t')
        if code == '1':
            rva.setdefault(name, int(r, 16))
    iimg, ifn = funcs(iexe)
    gimg, gfn = funcs(gexe)
    glist = sorted(gfn.items())
    for name in names:
        if name not in rva or rva[name] not in ifn:
            print(name, 'not in PDB publics/.pdata')
            continue
        b = rva[name]
        e = ifn[b]
        icode = mask(iimg[b:e])
        res = []
        for gb, ge in glist:
            if abs((ge - gb) - (e - b)) > 4:
                continue
            s = score(icode, mask(gimg[gb:ge]))
            if s >= 0.75:
                res.append((s, gb))
        res.sort(reverse=True)
        print('%-24s I=%07X len=%4d -> %s' % (name, b, e - b,
              ', '.join('%07X(%.2f)' % (g, s) for s, g in res[:4]) or 'no candidate'))


if __name__ == '__main__':
    main()
