"""Read-only hi2 PE inspection. Addresses are research citations, never runtime calls."""
import argparse
import bisect
import hashlib
import json
import re
import struct
from pathlib import Path

from capstone import Cs, CS_ARCH_X86, CS_MODE_64


class Image:
    def __init__(self, path):
        self.data = Path(path).read_bytes()
        pe = struct.unpack_from('<I', self.data, 0x3c)[0]
        count = struct.unpack_from('<H', self.data, pe + 6)[0]
        optional_size = struct.unpack_from('<H', self.data, pe + 20)[0]
        self.base = struct.unpack_from('<Q', self.data, pe + 48)[0]
        self.sections = {}
        for i in range(count):
            pos = pe + 24 + optional_size + 40 * i
            name = self.data[pos:pos + 8].rstrip(b'\0').decode()
            size, rva, raw_size, raw = struct.unpack_from('<IIII', self.data, pos + 8)
            self.sections[name] = (self.base + rva, size, raw, raw_size)
        va, _, raw, size = self.sections['.pdata']
        self.functions = [struct.unpack_from('<III', self.data, pos)[:2]
                          for pos in range(raw, raw + size - 11, 12)]
        self.functions = sorted((self.base + a, self.base + b)
                                for a, b in self.functions if a and b > a)
        self.starts = [a for a, _ in self.functions]
        self.dis = Cs(CS_ARCH_X86, CS_MODE_64)

    def offset(self, va):
        for start, _, raw, size in self.sections.values():
            if start <= va < start + size:
                return raw + va - start
        raise ValueError(hex(va))

    def bounds(self, va):
        i = bisect.bisect_right(self.starts, va) - 1
        if i >= 0 and va < self.functions[i][1]:
            return self.functions[i]
        raise ValueError('No pdata range: ' + hex(va))

    def instructions(self, va):
        start, end = self.bounds(va)
        return list(self.dis.disasm(self.data[self.offset(start):self.offset(end - 1) + 1], start))

    def callers(self, va):
        start, _, raw, size = self.sections['.text']
        data = self.data[raw:raw + size]
        result = []
        pos = data.find(b'\xe8')
        while pos >= 0 and pos + 5 <= len(data):
            target = start + pos + 5 + struct.unpack_from('<i', data, pos + 1)[0]
            if target == va:
                try:
                    owner, _ = self.bounds(start + pos)
                    # Confirm the candidate is an instruction boundary, not an immediate.
                    if any(i.address == start + pos and i.mnemonic == 'call'
                           for i in self.instructions(owner)):
                        result.append({'call': hex(start + pos), 'function': hex(owner)})
                except ValueError:
                    pass
            pos = data.find(b'\xe8', pos + 1)
        return result

    def strings(self, instructions):
        result = []
        for ins in instructions:
            match = re.search(r'\[rip ([+-]) (0x[0-9a-f]+)\]', ins.op_str)
            if not match:
                continue
            displacement = int(match[2], 16) * (1 if match[1] == '+' else -1)
            target = ins.address + ins.size + displacement
            try:
                pos = self.offset(target)
            except ValueError:
                continue
            raw = self.data[pos:pos + 2048].split(b'\0')[0]
            if len(raw) >= 5 and all(32 <= b < 127 for b in raw):
                result.append({'at': hex(ins.address), 'target': hex(target), 'text': raw.decode()})
        return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('image')
    parser.add_argument('output')
    parser.add_argument('addresses', nargs='+', type=lambda s: int(s, 0))
    args = parser.parse_args()
    image = Image(args.image)
    expected = 'e3bd6b85f5f37c7814b131ba4e0c412957397e2804b71871e6180c773f69605b'
    digest = hashlib.sha256(image.data).hexdigest()
    if digest != expected:
        raise SystemExit('Wrong image: ' + digest)
    output = Path(args.output)
    output.mkdir(parents=True, exist_ok=True)
    index = output / 'native-index.json'
    records = json.loads(index.read_text()) if index.exists() else {
        'sha256': digest, 'imagebase': hex(image.base), 'functions': {}}
    if records['sha256'] != digest:
        raise SystemExit('Existing evidence belongs to another image')
    for address in args.addresses:
        instructions = image.instructions(address)
        record = {'range': [hex(v) for v in image.bounds(address)],
                  'direct_callers': image.callers(address),
                  'strings': image.strings(instructions),
                  'direct_calls': [{'at': hex(i.address), 'target': i.op_str}
                                   for i in instructions if i.mnemonic == 'call' and i.op_str.startswith('0x')]}
        records['functions'][hex(address)] = record
        (output / (hex(address) + '.asm')).write_text(
            '\n'.join(f'{i.address:#x}: {i.mnemonic} {i.op_str}' for i in instructions) + '\n', encoding='utf-8')
    index.write_text(json.dumps(records, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({hex(a): records['functions'][hex(a)] for a in args.addresses}, indent=2))


if __name__ == '__main__':
    main()
