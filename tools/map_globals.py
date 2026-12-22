"""Find where a global of StarWarsI.exe (PDB RVA) lives in StarWarsG.exe.

usage: map_globals.py StarWarsI.exe StarWarsG.exe RVA [RVA ...]   (hex RVAs of I)

Scans I's code for RIP-relative displacements that land on the global (disp32 ending the
instruction, so target = end + disp). Each referencing function is matched to a G function
of the same length by masked bytes (as in match_funcs.py); the displacement at the same offset
in G gives the G address. Votes over all references; the winner is printed with its count.
"""
import collections, struct, sys
import pefile
sys.path.insert(0, __import__('os').path.dirname(__file__))
from match_funcs import funcs, mask, score


def text_range(pe):
    s = [s for s in pe.sections if s.Name.startswith(b'.text')][0]
    return s.VirtualAddress, s.VirtualAddress + s.Misc_VirtualSize


def main():
    iexe, gexe = sys.argv[1:3]
    targets = [int(a, 16) for a in sys.argv[3:]]
    ipe = pefile.PE(iexe, fast_load=True)
    iimg, ifn = funcs(iexe)
    gimg, gfn = funcs(gexe)
    t0, t1 = text_range(ipe)
    istarts = sorted(ifn)
    bylen = collections.defaultdict(list)
    for b, e in gfn.items():
        bylen[e - b].append(b)
    import bisect
    for tgt in targets:
        votes = collections.Counter()
        refs = 0
        for o in range(t0, t1 - 4):
            disp = struct.unpack_from('<i', iimg, o)[0]
            if o + 4 + disp != tgt:
                continue
            k = bisect.bisect_right(istarts, o) - 1
            if k < 0:
                continue
            fb = istarts[k]
            fe = ifn[fb]
            if not (fb <= o < fe):
                continue
            refs += 1
            icode = mask(iimg[fb:fe])
            best = None
            for d in range(-4, 5):
                for gb in bylen.get(fe - fb + d, []):
                    s = score(icode, mask(gimg[gb:gb + fe - fb + d]))
                    if s >= 0.85 and (not best or s > best[0]):
                        best = (s, gb)
            if not best:
                continue
            gb = best[1]
            rel = o - fb
            # the same instruction may sit a few bytes away; look for a disp landing in .data
            for dd in (0, -1, 1, -2, 2, -3, 3, -4, 4):
                go = gb + rel + dd
                gd = struct.unpack_from('<i', gimg, go)[0]
                gt = go + 4 + gd
                if 0x800000 <= gt < 0xCC0000:
                    votes[gt] += 1
                    break
            if refs >= 60:
                break
        top = votes.most_common(3)
        print('I %07X: %d refs, G candidates: %s' % (tgt, refs, ', '.join('%07X x%d' % v for v in top) or 'none'))


if __name__ == '__main__':
    main()
