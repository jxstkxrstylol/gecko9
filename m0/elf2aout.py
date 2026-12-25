#!/usr/bin/env python3
"""Static x86-64 ELF (linked with plan9.ld) -> Plan 9 amd64 a.out, no symbols."""
import struct, sys

S_MAGIC, HDR, UTZERO, BIG = 0x8a97, 40, 0x200000, 0x200000

def die(msg):
    sys.exit('elf2aout: ' + msg)

if len(sys.argv) != 3:
    die('usage: elf2aout.py in.elf out')
e = open(sys.argv[1], 'rb').read()
if e[:6] != b'\x7fELF\x02\x01' or struct.unpack_from('<HH', e, 16) != (2, 62):
    die('need a static x86-64 ELF executable')
entry, phoff = struct.unpack_from('<QQ', e, 24)
phentsize, phnum = struct.unpack_from('<HH', e, 54)
load = []
for i in range(phnum):
    typ, flags, off, va, _, filesz, memsz, _ = struct.unpack_from('<IIQQQQQQ', e, phoff + i*phentsize)
    if typ in (2, 3, 7):
        die('dynamic linking and ELF TLS are not supported')
    if typ == 1:
        load.append((va, off, filesz, memsz, flags))
if len(load) != 2:
    die('expected exactly text and data segments')
(tva, toff, tsz, tmem, _), (dva, doff, dsz, dmem, _) = sorted(load)
pad = tva - (UTZERO + HDR)
if not 0 <= pad < 4096 or tsz != tmem:
    die('text must start just after the header at 0x200028')
if dva != (tva + tsz + BIG - 1) & ~(BIG - 1):
    die('data is not on the next 2MB boundary')
hdr = struct.pack('>8IQ', S_MAGIC, pad + tsz, dsz, dmem - dsz, 0, entry & 0xffffffff, 0, 0, entry)
open(sys.argv[2], 'wb').write(hdr + bytes(pad) + e[toff:toff+tsz] + e[doff:doff+dsz])
print(f'text {pad + tsz} data {dsz} bss {dmem - dsz} entry {entry:#x}')
