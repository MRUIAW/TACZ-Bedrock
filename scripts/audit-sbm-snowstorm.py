"""Read-only SBM/TACZ inventory; output metadata only, never vendor Java source."""
import argparse
import hashlib
import json
import re
import subprocess
import zipfile
from collections import Counter
from pathlib import Path


def git(root, *args):
    return subprocess.check_output(['git', '-C', str(root), *args]).decode('utf-8').strip()


def text(data):
    return data.decode('utf-8-sig').replace('\r\n', '\n')


def digest(data):
    return hashlib.sha256(data).hexdigest()


def pack_json(source):
    """Accept comments/trailing commas in pack displays, preserving string contents."""
    try:
        return json.loads(source), False
    except json.JSONDecodeError:
        tokens = r'"(?:\\.|[^"\\])*"|//[^\r\n]*|/\*[\s\S]*?\*/'
        clean = re.sub(tokens, lambda m: m[0] if m[0].startswith('"') else
                       re.sub(r'[^\r\n]', ' ', m[0]), source)
        clean = re.sub(r'("(?:\\.|[^"\\])*")|,(\s*[}\]])',
                       lambda m: m[1] if m[1] is not None else m[2], clean)
        return json.loads(clean), True


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--sbm', required=True, type=Path)
    ap.add_argument('--old-sources', required=True, type=Path)
    ap.add_argument('--tacz', required=True, type=Path)
    ap.add_argument('--output', required=True, type=Path)
    a = ap.parse_args()
    prefix = 'com/github/mcmodderanchor/simplebedrockmodel/'
    with zipfile.ZipFile(a.old_sources) as jar:
        old = {n: text(jar.read(n)) for n in jar.namelist()
               if n.startswith(prefix) and n.endswith('.java')}
    new = {p.relative_to(a.sbm / 'src/main/java').as_posix():
           p.read_text(encoding='utf-8-sig') for p in
            (a.sbm / 'src/main/java').rglob('*.java')
            if p.relative_to(a.sbm / 'src/main/java').as_posix().startswith(prefix)}
    changes = []
    for n in sorted(old.keys() | new.keys()):
        if n not in old:
            status = 'added'
        elif n not in new:
            status = 'removed'
        elif old[n] != new[n]:
            status = 'modified'
        else:
            continue
        if any(x in n.removeprefix(prefix).lower()
               for x in ['particle', 'model', 'animation', 'molang', 'firstperson', 'render']):
            changes.append({'path': n, 'status': status})
    particle_prefix = prefix + 'v1/particle/'
    particle_files = sorted(n.removeprefix(particle_prefix) for n in new if n.startswith(particle_prefix))
    registry = new[particle_prefix + 'data/ParticleComponentRegistry.java']
    components = []
    for match in re.finditer(r'register\("([^"]+)"', registry):
        components.append({'id': match[1], 'line': registry[:match.start()].count('\n') + 1})
    resources, failures, component_counts, variables, functions = [], [], Counter(), Counter(), Counter()
    assets = a.tacz / 'src/main/resources/assets/tacz'
    candidates = 0
    for p in sorted(assets.rglob('*.json')):
        source = p.read_text(encoding='utf-8-sig')
        if not re.search(r'"particle_effect"\s*:', source):
            continue
        candidates += 1
        try:
            data = json.loads(source)
        except json.JSONDecodeError as error:
            failures.append({'path': p.relative_to(a.tacz).as_posix(), 'error': str(error)})
            continue
        effect = data.get('particle_effect')
        if not isinstance(effect, dict):
            continue
        vs = sorted(set(re.findall(r'\b(?:v|variable)\.([a-zA-Z0-9_]+)', source)))
        fs = sorted(set(re.findall(r'\b((?:math|q|query)\.[a-zA-Z0-9_]+)', source)))
        cs = sorted(effect.get('components', {}))
        component_counts.update(cs)
        variables.update(vs)
        functions.update(fs)
        resources.append({'path': p.relative_to(a.tacz).as_posix(),
                          'sha256': digest(p.read_bytes()),
                          'identifier': effect.get('description', {}).get('identifier'),
                          'render': effect.get('description', {}).get('basic_render_parameters'),
                          'components': cs, 'variables': vs, 'functions_queries': fs,
                          'curves': sorted(effect.get('curves', {})), 'events': sorted(effect.get('events', {}))})
    tags = git(a.sbm, 'tag', '--list', '2.6.*-forge-*').splitlines()
    default_pack = assets / 'custom/tacz_default_gun'
    muzzle_rows, attachment_rows, animation_rows, pack_failures = [], [], [], []
    displays_without_muzzle = []
    attachment_data_rows, attachment_data_fields = [], Counter()
    muzzle_fields, attachment_fields, muzzle_types = Counter(), Counter(), Counter()
    relaxed_paths = []
    for p in sorted(default_pack.rglob('*.json')):
        source = p.read_text(encoding='utf-8-sig')
        relative = p.relative_to(a.tacz).as_posix()
        if not any(part in relative for part in ['/display/guns/', '/display/attachments/', '/data/attachments/', '/data/guns/']) and '"particle_effects"' not in source:
            continue
        try:
            data, relaxed = pack_json(source)
            if relaxed:
                relaxed_paths.append(relative)
        except json.JSONDecodeError as error:
            pack_failures.append({'path': relative, 'error': str(error)})
            continue
        if '/display/guns/' in relative:
            muzzle = data.get('muzzle_flash')
            if isinstance(muzzle, dict):
                muzzle_fields.update(muzzle.keys())
                muzzle_types.update([muzzle.get('type', '<absent:default>')])
                muzzle_rows.append({'path': relative, 'line': source[:source.index('"muzzle_flash"')].count('\n') + 1,
                                    'muzzle_flash': muzzle})
            else:
                displays_without_muzzle.append(relative)
        if '/display/attachments/' in relative:
            fields = {k: v for k, v in data.items() if 'smoke' in k or 'muzzle' in k}
            if fields:
                attachment_fields.update(fields.keys())
                attachment_rows.append({'path': relative, 'fields': fields})
        if any(part in relative for part in ['/data/attachments/', '/data/guns/']):
            def collect_attachment_data(value, json_path):
                if not isinstance(value, dict):
                    return
                fields = {k: v for k, v in value.items() if k == 'flash_hider' or k.startswith('smoke_')}
                if fields:
                    attachment_data_fields.update(fields.keys())
                    attachment_data_rows.append({'path': relative, 'json_path': json_path, 'fields': fields})
                for k, v in value.items():
                    if isinstance(v, dict):
                        collect_attachment_data(v, json_path + '/' + k)
            collect_attachment_data(data, '')
        if isinstance(data, dict):
            for name, animation in data.get('animations', {}).items():
                if isinstance(animation, dict) and 'particle_effects' in animation:
                    animation_rows.append({'path': relative, 'animation': name,
                                           'particle_effects': animation['particle_effects']})
    tag_rows = []
    previous = '2.5.7-forge-mc1.20.1'
    for tag in tags:
        tag_rows.append({'tag': tag, 'commit': git(a.sbm, 'rev-parse', tag + '^{}'),
                          'changes_since': previous,
                          'log': git(a.sbm, 'log', '--format=%h %s', previous + '..' + tag),
                          'full_diff_stat': git(a.sbm, 'diff', '--stat', previous, tag),
                          'particle_diff_stat': git(a.sbm, 'diff', '--stat', previous, tag, '--', 'src/main/java/com/github/mcmodderanchor/simplebedrockmodel/v1/particle')})
        previous = tag
    result = {'sbm_head': git(a.sbm, 'rev-parse', 'HEAD'),
              'tacz_head': git(a.tacz, 'rev-parse', 'HEAD'),
              'old_sources_sha256': digest(a.old_sources.read_bytes()),
              'old_java_count': len(old),
              'old_particle_files': sorted(n for n in old if '/particle/' in n),
              'particle_files': particle_files, 'components': components,
              'changes': changes, 'tags': tag_rows,
              'particle_candidate_count': candidates, 'parse_failures': failures,
              'resources': resources, 'component_counts': dict(sorted(component_counts.items())),
               'variable_counts': dict(sorted(variables.items())),
               'function_query_counts': dict(sorted(functions.items()))}
    result['default_pack_muzzle'] = {
        'display_count_parsed': len(muzzle_rows) + len(displays_without_muzzle),
        'display_count_with_muzzle_object': len(muzzle_rows),
        'displays_without_muzzle_object': displays_without_muzzle,
        'parse_failures': pack_failures,
        'comment_or_trailing_comma_paths': relaxed_paths,
        'types': dict(sorted(muzzle_types.items())),
        'field_counts': dict(sorted(muzzle_fields.items())),
        'displays': muzzle_rows,
        'attachment_field_counts': dict(sorted(attachment_fields.items())),
        'attachments': attachment_rows,
        'attachment_data_field_counts': dict(sorted(attachment_data_fields.items())),
        'attachment_data': attachment_data_rows,
        'animation_particle_channels': animation_rows}
    a.output.parent.mkdir(parents=True, exist_ok=True)
    a.output.write_bytes((json.dumps(result, ensure_ascii=False, indent=2) + '\n').replace('\n', '\r\n').encode('utf-8'))
    print(json.dumps({'particle_java_old': len(result['old_particle_files']),
                      'particle_java_new': len(particle_files), 'registered_components': len(components),
                      'particle_definitions': len(resources), 'variables': len(variables),
                      'components_used': len(component_counts), 'parse_failures': len(failures)}, indent=2))


if __name__ == '__main__':
    main()
