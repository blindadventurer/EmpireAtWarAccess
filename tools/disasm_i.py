"""Disassemble a function of StarWarsI.exe with call and data targets named from the PDB publics.

usage (with the pdbtools venv, which has capstone):
  C:/tools/pdbtools/Scripts/python tools/disasm_i.py <name or hex RVA> [max lines]
"""
import bisect, os, struct, sys
import capstone

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = os.path.join(ROOT, 'research', 'debugkit', 'corruption', 'StarWarsI.exe')
PUB = os.path.join(ROOT, 'research', 'StarWarsI_FoC_publics.tsv')


def load():
    d = open(EXE, 'rb').read()
    e = struct.unpack_from('<I', d, 0x3c)[0]
    n = struct.unpack_from('<H', d, e + 6)[0]
    opt = struct.unpack_from('<H', d, e + 20)[0]
    secs = []
    o = e + 24 + opt
    for _ in range(n):
        vs, va, rs, raw = struct.unpack_from('<IIII', d, o + 8)
        secs.append((va, vs, raw))
        o += 40
    names = {}
    for line in open(PUB, encoding='utf-8'):
        r, _c, name = line.rstrip('\n').split('\t')
        names.setdefault(int(r, 16), name)
    return d, secs, names


def main():
    d, secs, names = load()
    target = sys.argv[1]
    maxl = int(sys.argv[2]) if len(sys.argv) > 2 else 200
    try:
        rva = int(target, 16)
    except ValueError:
        rva = next(r for r, n in names.items() if target in n)
    off = next(rva - va + raw for va, vs, raw in secs if va <= rva < va + vs)
    keys = sorted(names)
    print('%07X %s' % (rva, names.get(rva, '?')))
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    md.detail = False
    count = 0
    for ins in md.disasm(d[off:off + 0x4000], rva):
        txt = '%07X  %-6s %s' % (ins.address, ins.mnemonic, ins.op_str)
        if ins.mnemonic in ('call', 'jmp') and ins.op_str.startswith('0x'):
            t = int(ins.op_str, 16)
            # follow an incremental-link thunk (jmp rel32) to its function
            toff = next((t - va + raw for va, vs, raw in secs if va <= t < va + vs), None)
            if toff is not None and d[toff] == 0xE9:
                t = t + 5 + struct.unpack_from('<i', d, toff + 1)[0]
            txt += '   ; ' + names.get(t, '?')
        elif 'rip +' in ins.op_str:
            disp = int(ins.op_str.split('rip + ')[1].split(']')[0], 16)
            t = ins.address + ins.size + disp
            k = bisect.bisect_right(keys, t) - 1
            if k >= 0:
                base = keys[k]
                txt += '   ; ' + names[base] + ('+%X' % (t - base) if t != base else '')
        print(txt)
        count += 1
        if ins.mnemonic == 'ret' and count > 3 or count >= maxl:
            break
        if ins.mnemonic == 'int3':
            break


if __name__ == '__main__':
    main()
