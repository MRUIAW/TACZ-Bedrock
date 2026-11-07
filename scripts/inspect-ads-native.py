"""Read-only PE and prelink import-library inspection for ADS diagnostics.

Optional capstone is required for disassembly. No process or DLL is loaded.
RVAs and byte matches are offline candidates, not resolved callable symbols.
This tool does not prove function names, field identities or runtime execution.
"""
import argparse
import hashlib
from pathlib import Path
import struct
import bisect
import re


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('path', type=Path)
    parser.add_argument('--rva', type=lambda x: int(x, 0))
    parser.add_argument('--size', type=lambda x: int(x, 0), default=0x300)
    parser.add_argument('--find70', action='store_true', help='list candidate functions referencing float 70')
    parser.add_argument('--callers', type=lambda x: int(x, 0))
    parser.add_argument('--field', help='hex displacement bytes, e.g. 080f0000; candidate owners')
    args = parser.parse_args()
    data = args.path.read_bytes()
    print('sha256', hashlib.sha256(data).hexdigest())
    if data.startswith(b'!<arch>\n'):
        pos = 8
        while pos < len(data):
            header = data[pos:pos+60]
            size = int(header[48:58])
            body = data[pos+60:pos+60+size]
            if body.startswith(b'\0\0\xff\xff'):
                print('import', struct.unpack_from('<HHHHIIHH', body), repr(body[20:]))
            pos += 60 + size + size % 2
        return
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    count = struct.unpack_from('<H', data, pe+6)[0]
    optional_size = struct.unpack_from('<H', data, pe+20)[0]
    image_base = struct.unpack_from('<Q', data, pe+48)[0]
    sections = []
    for i in range(count):
        at = pe + 24 + optional_size + 40*i
        name = data[at:at+8].rstrip(b'\0').decode()
        size, rva, raw_size, raw = struct.unpack_from('<IIII', data, at+8)
        sections.append((name, rva, max(size, raw_size), raw))
    print('image_base', hex(image_base))
    if args.rva is None and not args.find70 and args.callers is None and args.field is None:
        print('sections', sections)
        return
    def offset(rva):
        for name, start, size, raw in sections:
            if start <= rva < start + size:
                return raw + rva - start
        raise ValueError(hex(rva))
    from capstone import Cs, CS_ARCH_X86, CS_MODE_64, x86
    dis = Cs(CS_ARCH_X86, CS_MODE_64)
    dis.detail = True
    if args.find70 or args.callers is not None or args.field is not None:
        text = next(s for s in sections if s[0] == '.text')
        pdata = next(s for s in sections if s[0] == '.pdata')
        ranges = [struct.unpack_from('<III', data, p)[:2]
                  for p in range(pdata[3], pdata[3]+pdata[2]-11, 12)]
        ranges = sorted((a,b) for a,b in ranges if a and b > a)
        starts = [a for a,b in ranges]
        found = set()
        raw = data[text[3]:text[3]+text[2]]
        if args.callers is not None or args.field is not None:
            needle = b'\xe8' if args.callers is not None else bytes.fromhex(args.field)
            for m in re.finditer(re.escape(needle), raw):
                rva = text[1]+m.start()
                if args.callers is not None:
                    if m.start()+5 > len(raw) or rva+5+struct.unpack_from('<i', raw, m.start()+1)[0] != args.callers:
                        continue
                index = bisect.bisect_right(starts, rva)-1
                if index < 0:
                    continue
                a,b = ranges[index]
                if a not in found and a <= rva < b:
                    found.add(a)
                    print('candidate_owner', hex(a), hex(b), 'ref', hex(rva))
            return
        for m in re.finditer(rb'\xf3\x0f\x10[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]', raw):
            target = text[1]+m.start()+8+struct.unpack_from('<i', raw, m.start()+4)[0]
            try:
                if struct.unpack_from('<f', data, offset(target))[0] != 70:
                    continue
                rva = text[1]+m.start()
                index = bisect.bisect_right(starts, rva)-1
                if index < 0:
                    continue
                a,b = ranges[index]
                if a in found or not a <= rva < b or b-a > 2000:
                    continue
                found.add(a)
                ins = list(dis.disasm(data[offset(a):offset(b-1)+1], image_base+a))
                print('candidate', hex(a), hex(b), 'ref', hex(rva),
                      'r8b', any('r8b' in i.op_str for i in ins))
            except (ValueError, struct.error):
                continue
        return
    at = offset(args.rva)
    for ins in dis.disasm(data[at:at+args.size], image_base+args.rva):
        notes = []
        for op in ins.operands:
            if op.type == x86.X86_OP_MEM and op.mem.base == x86.X86_REG_RIP:
                target = ins.address + ins.size + op.mem.disp - image_base
                try:
                    loc = offset(target)
                    value = struct.unpack_from('<f', data, loc)[0]
                    notes.append(f'RVA={target:#x} float={value:.9g}')
                except (ValueError, struct.error):
                    pass
        print(f'{ins.address-image_base:#x}: {ins.mnemonic} {ins.op_str}', '; '.join(notes))


if __name__ == '__main__':
    main()
