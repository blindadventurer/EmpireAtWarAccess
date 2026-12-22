"""Port addresses from one StarWarsG.exe build to another (Forces of Corruption -> Empire at War).

usage: port_rvas.py FROM.exe TO.exe RVA [RVA ...]

Functions (an RVA that starts a .pdata function in FROM): compared by masked bytes with every
TO function of about the same length (tools\\match_funcs.py's mask: call/jmp rel32 and
RIP-relative displacements ignored). Prints the best candidates with their share of equal bytes.

Data (any other RVA: globals, vtables): every FROM .text spot whose disp32 points at it (disp
ends the instruction, RIP = spot + 4) is found; its function is matched as above, and the disp32
at the same offset of the matched TO function gives the TO address. Votes are counted.
"""
import struct, sys
from collections import Counter
import pefile
sys.path.insert(0, __file__.rsplit('\\', 1)[0])
from match_funcs import funcs, mask, score


def best_match(fimg, ffn, timg, tlist, b):
    e = ffn[b]
    code = mask(fimg[b:e])
    res = []
    for tb, te in tlist:
        if abs((te - tb) - (e - b)) > 4:
            continue
        s = score(code, mask(timg[tb:te]))
        if s >= 0.75:
            res.append((s, tb))
    res.sort(reverse=True)
    return res


def text_range(path):
    pe = pefile.PE(path, fast_load=True)
    t = [s for s in pe.sections if s.Name.startswith(b'.text')][0]
    return t.VirtualAddress, t.VirtualAddress + t.Misc_VirtualSize


def main():
    fexe, texe = sys.argv[1:3]
    rvas = [int(a, 16) for a in sys.argv[3:]]
    fimg, ffn = funcs(fexe)
    timg, tfn = funcs(texe)
    tlist = sorted(tfn.items())
    fstarts = sorted(ffn)
    ft0, ft1 = text_range(fexe)
    import bisect
    import numpy as np
    # every .text spot p whose disp32 points at one of the wanted RVAs (RIP = p + 4)
    buf = np.frombuffer(bytes(fimg[ft0:ft1]), dtype=np.uint8)
    n = len(buf) - 3
    d = (buf[0:n].astype(np.int64) | (buf[1:n + 1].astype(np.int64) << 8) |
         (buf[2:n + 2].astype(np.int64) << 16) | (buf[3:n + 3].astype(np.int64) << 24))
    d = np.where(d >= 2**31, d - 2**32, d)
    target = np.arange(n, dtype=np.int64) + ft0 + 4 + d
    want = np.array(rvas, dtype=np.int64)
    hit = np.nonzero(np.isin(target, want))[0]
    spots = {}
    for i in hit:
        spots.setdefault(int(target[i]), []).append(int(i) + ft0)
    cache = {}
    for r in rvas:
        if r in ffn:
            res = best_match(fimg, ffn, timg, tlist, r)
            uniq = len(res) == 1 or (len(res) > 1 and res[0][0] - res[1][0] >= 0.05)
            print('F %07X -> %s%s' % (r, ', '.join('%07X(%.2f)' % (g, s) for s, g in res[:3]) or 'none',
                                      '' if uniq else '  AMBIGUOUS'), flush=True)
        votes = Counter()
        refs = 0
        for p in spots.get(r, []):
            i = bisect.bisect_right(fstarts, p) - 1
            if i < 0:
                continue
            fb = fstarts[i]
            if p >= ffn[fb]:
                continue
            refs += 1
            if fb not in cache:
                cache[fb] = best_match(fimg, ffn, timg, tlist, fb)
            res = cache[fb]
            if not res or (len(res) > 1 and res[0][0] - res[1][0] < 0.05) or res[0][0] < 0.9:
                continue
            tb = res[0][1]
            q = tb + (p - fb)
            td = struct.unpack_from('<i', timg, q)[0]
            votes[q + 4 + td] += 1
            if sum(votes.values()) >= 12:
                break
        print('D %07X refs=%d -> %s' % (r, refs, ', '.join('%07X x%d' % (a, n) for a, n in votes.most_common(3)) or 'none'),
              flush=True)


if __name__ == '__main__':
    main()
