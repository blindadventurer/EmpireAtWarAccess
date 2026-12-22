"""Callers of a StarWarsI.exe function (by PDB public name substring), through incremental-link
thunks. usage: python tools/callers_i.py <name substring> [more ...]"""
import bisect, os, struct, sys
import pefile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
pe = pefile.PE(os.path.join(ROOT, 'research', 'debugkit', 'corruption', 'StarWarsI.exe'), fast_load=True)
img = pe.get_memory_mapped_image()
text = [s for s in pe.sections if s.Name.startswith(b'.text')][0]
a, b = text.VirtualAddress, text.VirtualAddress + text.Misc_VirtualSize
names = {}
for line in open(os.path.join(ROOT, 'research', 'StarWarsI_FoC_publics.tsv'), encoding='utf-8'):
    r, c, n = line.rstrip('\n').split('\t')
    if c == '1':
        names.setdefault(int(r, 16), n)
keys = sorted(names)
rel = {}
for o in range(a, b - 5):
    op = img[o]
    if op in (0xE8, 0xE9):
        rel.setdefault(o + 5 + struct.unpack_from('<i', img, o + 1)[0], []).append((o, op))
for sub in sys.argv[1:]:
    for t, n in names.items():
        if sub not in n:
            continue
        targets = {t} | {o for o, op in rel.get(t, []) if op == 0xE9 and o not in names or True and img[o] == 0xE9}
        seen = set()
        for x in list(targets):
            for o, op in rel.get(x, []):
                if op != 0xE8:
                    continue
                k = keys[bisect.bisect_right(keys, o) - 1]
                seen.add(names[k])
        print(n)
        for s in sorted(seen):
            print('   <-', s)
