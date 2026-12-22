"""Prints the game's default key bindings: research/default_keys.txt (command, VK, modifier
from KeyboardMappingClass::Restore_Defaults of StarWarsI) with names from research/enums_keys.txt."""
import re

cmds, mods, cur = {}, {}, None
for line in open('research/enums_keys.txt'):
    if line.startswith('enum'):
        cur = line.split()[1]
        continue
    m = re.match(r'\s+(-?\d+) (\S+)', line)
    if m:
        (mods if cur == 'KeyboardModifierType' else cmds).setdefault(int(m.group(1)), m.group(2))
vk = {0x21: 'PageUp', 0x22: 'PageDown', 0x23: 'End', 0x24: 'Home', 0x25: 'Left', 0x26: 'Up', 0x27: 'Right',
      0x28: 'Down', 0x2D: 'Insert', 0x2E: 'Delete', 0x09: 'Tab', 0x0D: 'Enter', 0x1B: 'Esc', 0x20: 'Space',
      0x08: 'Backspace', 0xBC: 'Comma', 0xBE: 'Period', 0xBD: 'Minus', 0xBB: 'Equals', 0xC0: 'Backtick',
      0xDB: 'LBracket', 0xDD: 'RBracket', 0xBA: 'Semicolon', 0xDE: 'Quote', 0xBF: 'Slash', 0xDC: 'Backslash',
      0x2C: 'PrintScreen', 0x13: 'Pause', 0x14: 'CapsLock'}
for i in range(0x70, 0x7C):
    vk[i] = 'F%d' % (i - 0x6F)
for i in range(0x60, 0x6A):
    vk[i] = 'Num%d' % (i - 0x60)
print('modifiers:', mods)
for line in open('research/default_keys.txt'):
    c, k, mo = line.split()
    c, k = int(c), int(k)
    name = vk.get(k, chr(k) if 0x30 <= k <= 0x5A else hex(k))
    print(cmds.get(c, c), name, '' if mo == 'None' else mods.get(int(mo), mo))
