#!/usr/bin/env python3
"""Check direct LL packet/handler declarations without SDK headers or a build.

Understands the repository's literal Side/Optional and direct CRTP inheritance.
Comments/strings are masked; unknown metadata fails closed. This is not a C++
preprocessor: build exclusions, aliases and conditional compilation need review.
"""

import argparse
from pathlib import Path
import re
import sys


def mask(text):
    pattern = r'//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\''
    return re.sub(pattern, lambda m: re.sub(r'[^\n]', ' ', m[0]), text)


def declarations(text, base):
    pattern = (r'\b(?:class|struct)\s+(\w+)\s*(?:final\s*)?:\s*'
               r'[^;{}]*?\b' + base + r'\s*<([^;{}]+?)>[^;{}]*\{')
    for match in re.finditer(pattern, text):
        depth, end = 1, match.end()
        while end < len(text) and depth:
            depth += (text[end] == '{') - (text[end] == '}')
            end += 1
        if depth:
            raise ValueError(f'unclosed {base} declaration: {match[1]}')
        yield match[1], [arg.strip() for arg in match[2].split(',')], text[match.end():end - 1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=Path(__file__).resolve().parents[1])
    root = parser.parse_args().root.resolve()
    packets, handlers, errors = [], [], []
    directories = sorted(p for p in root.glob('src*') if p.is_dir())
    if (root / 'tests').is_dir():
        directories.append(root / 'tests')
    for directory in directories:
        for path in sorted(directory.rglob('*')):
            if path.suffix not in {'.h', '.hpp', '.cpp', '.cc', '.cxx'}:
                continue
            text = mask(path.read_text(encoding='utf-8-sig'))
            relative = path.relative_to(root).as_posix()
            for name, args, body in declarations(text, 'PacketBase'):
                side = re.search(r'\bSide\s*(?:\{\s*|=\s*)[^;{}]*?PacketSide::(Server|Client|Both)', body)
                optional = re.search(r'\bOptional\s*(?:\{\s*|=\s*)(true|false)\b', body)
                unknown_optional = re.search(r'\bOptional\b', body) and not optional
                if not side or unknown_optional or args != [name]:
                    errors.append(f'{relative}: cannot resolve metadata for {name}')
                packets.append((name, side[1] if side else 'UNKNOWN',
                                bool(optional and optional[1] == 'true'), relative))
            for name, args, _ in declarations(text, 'PacketHandlerBase'):
                if len(args) not in {2, 3}:
                    errors.append(f'{relative}: cannot resolve handler {name}')
                    continue
                packet = args[1].split('::')[-1]
                explicit_side = args[2].split('::')[-1] if len(args) == 3 else None
                handlers.append((packet, name, directory.name, relative, explicit_side))

    if not packets:
        errors.append('No PacketBase declarations found; check --root')
    print('| Packet | Side | Optional | Receiving handler(s) |')
    print('| --- | --- | --- | --- |')
    missing = 0
    for name, side, optional, _ in sorted(packets):
        matches = []
        for endpoint in (['Server', 'Client'] if side == 'Both' else [side]):
            # xmake.lua compiles src + src-server into both variants; src-client only into client.
            included = {'src', 'src-server'} | ({'src-client'} if endpoint == 'Client' else set())
            found = [f'{handler} ({path})' for packet, handler, directory, path, override in handlers
                     if packet == name and directory in included
                     and (override or side) in {endpoint, 'Both'}]
            matches.extend(found)
            if not found and not optional:
                errors.append(f'{name}: missing {endpoint} handler')
                missing += 1
        print(f'| {name} | {side} | {str(optional).lower()} | {"; ".join(matches) or "none"} |')
    print(f'\n{len(packets)} packets; {missing} missing required receiving handlers; {len(errors)} error(s).')
    for error in errors:
        print(f'ERROR: {error}', file=sys.stderr)
    return 1 if errors else 0


if __name__ == '__main__':
    sys.exit(main())
