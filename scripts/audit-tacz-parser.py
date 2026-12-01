"""Compile the current production parser/registry/model code and scan two upstream default packs.

All generated headers, executables and normalized JSON stay in build/audit-tacz-1.2.0.
No game, mod build, Lua execution, parent gunpack discovery, or upstream writes.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--old', required=True, type=Path)
    ap.add_argument('--new', required=True, type=Path)
    ap.add_argument('--clang', required=True)
    ap.add_argument('--json-include', required=True, type=Path)
    ap.add_argument('--glm-include', required=True, type=Path)
    args = ap.parse_args()
    out = ROOT / 'build/audit-tacz-1.2.0'
    out.mkdir(parents=True, exist_ok=True)
    header = ['#pragma once', '#include <cstddef>', 'namespace tacz::pack::builtin {']
    for name, path in [(n, f'{n}.animation.json') for n in ('rifle_default', 'pistol_default')] + [
        ('default_state_machine', 'default_state_machine.lua'), ('lang_en_us', 'lang/en_us.json'),
        ('lang_zh_cn', 'lang/zh_cn.json')]:
        text = (ROOT / 'resources/tacz' / path).read_text(encoding='utf-8-sig')
        header.append(f'inline constexpr char {name}[] = R"tacz_asset({text})tacz_asset";')
    header.append('struct LangAsset { char const* code; char const* path; char const* text; };')
    header.append('inline constexpr LangAsset langs[] = {')
    header.append('{"en_us","assets/tacz/lang/en_us.json",lang_en_us},')
    header.append('{"zh_cn","assets/tacz/lang/zh_cn.json",lang_zh_cn},')
    header.append('};')
    recipe_root = ROOT / 'resources/tacz/data/recipes'
    recipe_files = sorted(recipe_root.rglob('*.json'))
    for i, path in enumerate(recipe_files):
        text = path.read_text(encoding='utf-8-sig')
        header.append(f'inline constexpr char recipe_{i}[] = R"tacz_asset({text})tacz_asset";')
    header.append('struct RecipeAsset { char const* ns; char const* idPath; char const* path; char const* text; };')
    header.append('inline constexpr RecipeAsset recipes[] = {')
    for i, path in enumerate(recipe_files):
        rel = path.relative_to(recipe_root).as_posix()[:-5]
        header.append(f'{{"tacz","{rel}","data/tacz/recipes/{rel}.json",recipe_{i}}},')
    header.append('};')
    images = sorted((ROOT / 'resources/tacz/textures').rglob('*.png'))
    for i, path in enumerate(images):
        header.append(f'inline constexpr unsigned char image_{i}[] = {{{",".join(map(str, path.read_bytes()))}}};')
    header.append('struct Image { char const* path; unsigned char const* data; std::size_t size; };')
    header.append('inline constexpr Image images[] = {')
    for i, path in enumerate(images):
        header.append(f'{{"assets/tacz/{path.relative_to(ROOT / "resources/tacz").as_posix()}",image_{i},sizeof(image_{i})}},')
    header.append('};\n}')
    (out / 'TaczBuiltinAssets.h').write_text('\n'.join(header), encoding='utf-8')
    sources = sorted((ROOT / 'src/pack').glob('*.cpp')) + sorted((ROOT / 'src/model').glob('*.cpp'))
    exe = out / 'audit-tacz-parser.exe'
    command = [args.clang, '-std=c++20', '-O1', '-DNOMINMAX', '-I' + str(ROOT / 'src'),
               '-I' + str(out), '-I' + str(args.json_include), '-I' + str(args.glm_include),
               *map(str, sources), str(ROOT / 'scripts/audit-tacz-parser.cpp'), '-o', str(exe)]
    subprocess.run(command, cwd=out, check=True)
    for label, ref in [('old', args.old), ('new', args.new)]:
        pack = ref / 'src/main/resources/assets/tacz/custom/tacz_default_gun'
        destination = out / (label + '.json')
        subprocess.run([str(exe), str(pack), str(destination)], cwd=out, check=True)
        report = json.loads(destination.read_text(encoding='utf-8'))
        tracked_inputs = sources + sorted((ROOT / 'src/pack').glob('*.h')) + sorted((ROOT / 'src/model').glob('*.h'))
        tracked_inputs += sorted((ROOT / 'src/gun').glob('*.h'))
        tracked_inputs += [ROOT / 'scripts/audit-tacz-parser.cpp', ROOT / 'scripts/audit-tacz-parser.py']
        tracked_inputs += sorted(p for p in (ROOT / 'resources/tacz').rglob('*') if p.is_file())
        report['provenance'] = {'reference_head': subprocess.check_output(['git', '-C', str(ref), 'rev-parse', 'HEAD']).decode().strip(),
            'production_inputs_sha256': {p.relative_to(ROOT).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in tracked_inputs},
            'compiler': subprocess.check_output([args.clang, '--version']).decode().splitlines()[0]}
        destination.write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
        print(label, json.dumps({'guns': len(report['guns']), 'displays': sum(g['display_loaded'] for g in report['guns']),
              'json_errors': len(report['json_errors']), 'warnings': len(report['warnings']),
              'model_errors': len(report['model_errors']), 'animation_errors': len(report['animation_errors'])}))


if __name__ == '__main__':
    main()
