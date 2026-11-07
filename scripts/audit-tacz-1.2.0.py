"""Read-only upstream source/pack comparison. Outputs stay inside this worktree.

python scripts/audit-tacz-1.2.0.py --old <TACZ-1.1.8> --new <TACZ-1.2.0>
No pack Lua execution, build, user gunpack access, or upstream writes.
"""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]

# Changelog line numbers belong to the fixed upstream new SHA, not an evolving branch.
# A log statement without a reviewed implementation remains explicitly unverified.
LOG_COVERAGE = [
    (7, 19, 'NeoForge专属', '更新日志；非本次Forge目标', '报告§1'),
    (29, 56, '新增枪/配件/弹药', '更新日志+默认包扫描；未实机', '报告§2、§8；summary.json'),
    (60, 62, '方块子系统', '更新日志+源码抽核结构；未运行', '报告§8；block/、inventory/AmmoStorageInventory.java'),
    (66, 67, '粒子/手部光照', '更新日志+字段/调用入口；效果未核实', '报告§5、§8；MuzzleFlash.java'),
    (68, 70, '镜片/夜视/热成像', '更新日志+源码入口；渲染未核实', '报告§8；ScopeLensRenderer.java'),
    (71, 73, '测距/火控/数字弹量', '更新日志+源码diff；未实机', '报告§8；RangefinderManager.java'),
    (74, 75, '虚拟原厂配件/adapter', '更新日志+serializer/helper/network源码', '报告§5、§7、§8'),
    (76, 76, '卸弹', '更新日志+源码diff', '报告§4；GunAmmoUnloadHelper.java'),
    (77, 77, 'ADS路径/FOV', '更新日志+官方docs+源码diff', '报告§5；docs/ads-presets.md'),
    (78, 78, 'recoil push', '更新日志+源码diff', '报告§4；ModernKineticGunScriptAPI.java'),
    (79, 79, 'M1866拉栓', '更新日志+默认包Lua/data', '报告§4；P/data/tacz/scripts/'),
    (80, 80, '命中/近战粒子', '更新日志+字段/命中入口；效果未核实', '报告§5、§8；HitSurfaceParticle.java'),
    (81, 81, '枪声仇恨', '更新日志+源码diff', '报告§4；GunSoundAngerEvent.java'),
    (82, 83, '趴下/俯仰', '更新日志+输入/机制diff；未实机', '报告§4；client/gameplay/LocalPlayerCrawl.java'),
    (84, 84, '库存冷却', '更新日志+源码diff+默认包值', '报告§4；ModernKineticGunItem.java'),
    (85, 85, '创造过滤栏', '更新日志+logo字段；UI细节未核实', '报告§5、§8；PackInfo.java'),
    (86, 88, 'JEI/进度树', '更新日志；未核实行为细节', '报告§8；compat/jei、P/data/tacz/advancements'),
    (92, 92, 'VBO优化', '更新日志；性能收益未核实', '报告§8；Bedrock已有网格缓存不等价'),
    (93, 93, '枪包压缩分片', '更新日志+源码diff；未压测', '报告§7；GunPackSync.java'),
    (94, 94, 'JEI初始化', '更新日志；未核实优化细节', '报告§8'),
    (95, 95, '库存计数/Minigun', '更新日志+源码diff', '报告§4；ClientAmmoCount.java'),
    (96, 98, '旧资源/PBR/LOD', '更新日志+文件清单；逐资产视觉/性能未核实', '报告§2、§8'),
    (99, 99, '状态机v2/旧兜底', '更新日志+Lua源码diff', '报告§6；default_state_machine_v2.lua'),
    (100, 105, '脚架/遮挡/子弹显隐/模型位置/动画', '更新日志；修复效果未核实', '报告§8、§11；资产变化见changed-files.tsv'),
    (106, 106, '复活/入服拒射', '更新日志（仅称尝试）+生命周期源码；未实机', '报告§4、§6'),
    (107, 108, '鼠标/键盘修饰键/趴下输入', '更新日志+输入diff；跨键位行为未实测', '报告§4；ShootKey.java、LocalPlayerCrawl.java'),
    (109, 110, 'PlayerAnimator/模组护甲', '更新日志；兼容效果未核实', '报告§11'),
    (111, 111, '第一人称音源漂移', '更新日志+声音diff；听感未核实', '报告§5、§9；client/sound/'),
    (112, 114, '副手bob/物品光照/emissive', '更新日志；效果未核实', '报告§8、§11'),
    (115, 115, '蓄力中断逐发装弹', '更新日志+调用链源码diff', '报告§4；LocalPlayerMixin.java:chargeShoot'),
    (116, 116, '暂停统一计时', '更新日志+TACZ源码契约；外部时钟未运行', '报告§6；GunTime.java'),
    (117, 118, '工作台超限栈/改装按钮', '更新日志；修复细节未核实', '报告§8；阶段7前置'),
    (119, 119, '旁观HUD', '更新日志；Bedrock已有明确门禁', '报告§9；src-client/client/ui/GunHud.cpp'),
    (120, 120, 'reducedDebug爆头盒', '更新日志；显示细节未核实', '报告§11'),
    (121, 121, '服务端脚本错误', '更新日志+源码diff', '报告§6；GunScriptGuard.java'),
    (122, 123, '非法模式/null资源ID', '更新日志+源码防护；未崩溃复现', '报告§4、§8；EntityKineticBullet.java'),
    (124, 125, '空关键帧/constraint绝对值', '更新日志+源码diff+Bedrock现状', '报告§3、§5；src/model/Animation.cpp'),
    (126, 126, '开火/换弹完成/draw事件', '更新日志+调用链源码diff', '报告§6、§7'),
    (130, 132, '平衡/精确射手分类/斜握', '更新日志+默认包data差异；未平衡实测', '报告§5；gun-data-changes.md'),
    (133, 133, '动作强退ADS', '更新日志+双端源码diff', '报告§4、§5'),
    (134, 140, '排序/标签/tooltip/UI/icon', '更新日志；字段可见，UI行为未逐项核实', '报告§5、§8'),
    (141, 142, '配方增删', '更新日志+默认包路径统计', '报告§2；summary.json'),
    (143, 146, '腾空散布/队友穿透/忽略实体/方块破坏', '更新日志+源码diff与配置默认值', '报告§4；config/common/AmmoConfig.java'),
    (147, 151, '烟/命中粒子/镜片/第三人称隐藏/伤害倾斜配置', '更新日志；具体表现/各默认值未逐项核实', '报告§8、§11'),
    (152, 153, '声音对象/粒子关键帧', '更新日志+源码diff', '报告§5；SoundData.java、animation-sound.diff'),
    (154, 157, '默认包更新检测/debug说明/icon/翻译', '更新日志；算法与显示未核实', '报告§11；changed-files.tsv'),
]


def git(repo, *args):
    return subprocess.check_output(['git', '-C', str(repo), *args]).decode('utf-8')


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(text.replace('\r\n', '\n').replace('\n', '\r\n').encode('utf-8'))


def schema(repo):
    result = {}
    for p in sorted((repo / 'src/main/java').rglob('*.java')):
        rel = p.relative_to(repo).as_posix()
        if '/pojo/' not in rel and '/serialize/' not in rel:
            continue
        text = p.read_text(encoding='utf-8-sig')
        fields = {}
        for m in re.finditer(r'@SerializedName\("([^"\n]+)"\)\s*(?:@[\w.]+(?:\([^\n]*\))?\s*)*(?:private|public|protected)\s+([^;]+);', text):
            fields[m[1]] = re.sub(r'\s+', ' ', m[2]).strip()
        result[rel] = fields
    return result


def schema_extra(repo):
    """Review aid, NOT a complete Gson schema. Keep implicit fields and hand-written keys separate."""
    result = {}
    for p in sorted((repo / 'src/main/java').rglob('*.java')):
        rel = p.relative_to(repo).as_posix()
        if '/pojo/' not in rel and '/serialize/' not in rel:
            continue
        text = p.read_text(encoding='utf-8-sig')
        declarations = []
        for line in text.splitlines():
            stripped = line.strip()
            if re.match(r'(private|public|protected)\s+(?!static\b)', stripped) and ';' in stripped:
                declarations.append(stripped)
        keys = sorted(set(re.findall(r'\.(?:get|has|getAsJsonObject|getAsJsonArray|getAsJsonPrimitive)\("([^"\n]+)"\)', text)))
        result[rel] = {'instance_declarations': declarations, 'handwritten_json_keys': keys}
    return result


def flatten(value, prefix=''):
    result = set()
    if isinstance(value, dict):
        for k, v in value.items():
            result.update(flatten(v, prefix + ('.' if prefix else '') + k))
    elif isinstance(value, list):
        result.add(prefix + ':array')
        for v in value:
            result.update(flatten(v, prefix + '[]'))
    else:
        result.add(prefix + ':' + type(value).__name__)
    return result


def packs(repo, normalized):
    pack = repo / 'src/main/resources/assets/tacz/custom/tacz_default_gun'
    if not pack.is_dir():
        matches = list(repo.glob('**/tacz_default_gun/gunpack.meta.json'))
        if len(matches) != 1:
            raise RuntimeError(f'Cannot locate unique default pack in {repo}: {matches}')
        pack = matches[0].parent
    files = {}
    errors = []
    shapes = collections.defaultdict(set)
    for p in sorted(pack.rglob('*')):
        if not p.is_file():
            continue
        rel = p.relative_to(pack).as_posix()
        raw = p.read_bytes()
        files[rel] = hashlib.sha256(raw).hexdigest()
        if p.suffix != '.json':
            continue
        try:
            obj = normalized['json'][rel] if normalized else json.loads(raw.decode('utf-8-sig'))
        except (ValueError, UnicodeError, KeyError) as e:
            errors.append({'file': rel, 'error': str(e)})
            continue
        parts = rel.split('/')
        # Exclude large model/animation/lang trees: this is a pack-format field summary.
        if len(parts) < 4 or parts[2] not in ('index', 'data', 'display', 'ads_presets'):
            continue
        group = '/'.join(parts[:4]) if parts[2] != 'ads_presets' else '/'.join(parts[:3])
        shapes[group].update(flatten(obj))
    groups = {}
    for kind in ('guns', 'attachments', 'ammo', 'slot_adapters'):
        groups[kind] = sorted(p.stem for p in (pack / 'data/tacz/index' / kind).glob('*.json'))
    groups['recipes'] = sorted(p.relative_to(pack).as_posix() for p in (pack / 'data').glob('*/recipes/**/*.json'))
    features = collections.defaultdict(list)
    for rel, obj in (normalized or {}).get('json', {}).items():
        if '/display/guns/' in rel:
            for key in ('ads_preset', 'state_machine'):
                if key in obj:
                    features[key + '=' + str(obj[key])].append(rel)
            if any(isinstance(v, dict) for v in obj.get('sounds', {}).values()):
                features['object_sounds'].append(rel)
        if '/data/guns/' in rel:
            for key in ('allow_ammo_unload', 'force_aim_exit_on_bolt', 'force_aim_exit_on_reload', 'recoil_push'):
                if key in obj:
                    features[key + '=' + str(obj[key])].append(rel)
            if 'inventory_cooling_per_tick' in obj.get('heat', {}):
                features['inventory_cooling_per_tick=' + str(obj['heat']['inventory_cooling_per_tick'])].append(rel)
        if '/display/' in rel and any(isinstance(v, dict) for v in obj.get('sounds', {}).values()):
            features['all_object_sound_displays'].append(rel)
    for p in sorted(pack.rglob('*.lua')):
        if 'default_state_machine_v2' in p.read_text(encoding='utf-8-sig'):
            features['lua_references_v2'].append(p.relative_to(pack).as_posix())
    return pack, files, groups, {k: sorted(v) for k, v in sorted(shapes.items())}, errors, dict(sorted(features.items()))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--old', required=True, type=Path)
    ap.add_argument('--new', required=True, type=Path)
    ap.add_argument('--output', type=Path, default=ROOT / 'docs/audit-tacz-1.2.0')
    ap.add_argument('--normalized-dir', type=Path, help='production parser outputs from audit-tacz-parser.py')
    args = ap.parse_args()
    out = args.output.resolve()
    if not out.is_relative_to(ROOT.resolve()):
        ap.error('output must stay in this worktree')
    for ref in (args.old, args.new):
        if out.is_relative_to(ref.resolve()) or ref.resolve().is_relative_to(out):
            ap.error('reference and output must be disjoint')
    old_sha, new_sha = (git(r, 'rev-parse', 'HEAD').strip() for r in (args.old, args.new))
    if (old_sha, new_sha) != ('b482eff8c94a733ac8d0910193fca3893954027c', '618c927fe4b1a41ddbbfd11dfcb8af638ac570f0'):
        ap.error('this audit and changelog line mapping require the documented upstream commits')
    for ref in (args.old, args.new):
        scoped = ('src/main/java', 'src/main/resources', 'docs', 'changelogs')
        if git(ref, 'diff', 'HEAD', '--', *scoped) or git(ref, 'ls-files', '--others', '--exclude-standard', '--', *scoped):
            ap.error('audited upstream paths must match HEAD; unrelated Gradle changes are not inspected')
    changes = git(args.new, 'diff', '--name-status', '--no-renames', old_sha, new_sha).splitlines()
    write(out / 'changed-files.tsv', '\n'.join(changes) + '\n')
    log_rows = ['# 官方更新日志逐条归类', '',
                '固定来源：`changelogs/changlog-1.2.0_en.md`，新参考HEAD见summary.json。每个列表项一行，以原文行号定位，不复制日志全文；未核实项不提升为源码结论。正文路径缩写见主报告。', '',
                '| 原文行 | 分类 | 证据边界 | 入口 |', '|---:|---|---|---|']
    for line, text in enumerate((args.new / 'changelogs/changlog-1.2.0_en.md').read_text(encoding='utf-8-sig').splitlines(), 1):
        if not text.lstrip().startswith('- '):
            continue
        matches = [r for r in LOG_COVERAGE if r[0] <= line <= r[1]]
        if len(matches) != 1:
            raise RuntimeError(f'Changelog coverage needs review at line {line}')
        _, _, category, evidence, route = matches[0]
        log_rows.append(f'| {line} | {category} | {evidence} | {route} |')
    write(out / 'changelog-coverage.md', '\n'.join(log_rows) + '\n')
    old_schema, new_schema = schema(args.old), schema(args.new)
    rows = ['# SerializedName declaration differences', '', 'Extraction is static; declarations show initializers, not full getter/serializer semantics.', '', '| Java path | JSON field | 1.1.8 | 1.2.0 |', '|---|---|---|---|']
    for path in sorted(old_schema.keys() | new_schema.keys()):
        a, b = old_schema.get(path, {}), new_schema.get(path, {})
        for key in sorted(a.keys() | b.keys()):
            if a.get(key) != b.get(key):
                esc = lambda x: (x or '(absent)').replace('|', '\\|')
                rows.append(f'| `{path}` | `{key}` | `{esc(a.get(key))}` | `{esc(b.get(key))}` |')
    write(out / 'schema-fields.md', '\n'.join(rows) + '\n')
    extra_old, extra_new = schema_extra(args.old), schema_extra(args.new)
    extra = {p: {'old': extra_old.get(p), 'new': extra_new.get(p)}
             for p in sorted(extra_old.keys() | extra_new.keys()) if extra_old.get(p) != extra_new.get(p)}
    write(out / 'schema-extra.json', json.dumps(extra, ensure_ascii=False, indent=2) + '\n')
    normalized = [json.loads((args.normalized_dir / (label + '.json')).read_text(encoding='utf-8'))
                  if args.normalized_dir else None for label in ('old', 'new')]
    for expected, report in zip((old_sha, new_sha), normalized):
        if report and report.get('provenance', {}).get('reference_head') != expected:
            ap.error('normalized input does not match the reference HEAD; rerun audit-tacz-parser.py')
        if report:
            for path, expected_hash in report['provenance']['production_inputs_sha256'].items():
                if hashlib.sha256((ROOT / path).read_bytes()).hexdigest() != expected_hash:
                    ap.error('production scanner input changed: ' + path)
    a, b = packs(args.old, normalized[0]), packs(args.new, normalized[1])
    counts = {}
    for kind in sorted(a[2].keys() | b[2].keys()):
        x, y = set(a[2][kind]), set(b[2][kind])
        counts[kind] = {'old': len(x), 'new': len(y), 'added': sorted(y-x), 'removed': sorted(x-y)}
    shape_delta = {}
    for group in sorted(a[3].keys() | b[3].keys()):
        x, y = set(a[3].get(group, [])), set(b[3].get(group, []))
        if x != y:
            shape_delta[group] = {'added': sorted(y-x), 'removed': sorted(x-y)}
    summary = {'baseline': '955b5a48bf9a69f2c691957b874211a496ed610b', 'old': old_sha, 'new': new_sha,
               'default_pack_paths': [a[0].relative_to(args.old).as_posix(), b[0].relative_to(args.new).as_posix()],
               'changed_files': len(changes), 'java_changed': sum('/java/' in x for x in changes),
               'counts': counts, 'json_mode': 'production parseJsonText' if args.normalized_dir else 'strict (comments are not pack errors)',
               'json_scan_errors': {'old': a[4], 'new': b[4]},
               'features': {'old': a[5], 'new': b[5]},
               'pack_files': {'old': len(a[1]), 'new': len(b[1]), 'added': len(b[1].keys()-a[1].keys()),
                              'removed': len(a[1].keys()-b[1].keys()), 'changed': sum(a[1][p] != b[1][p] for p in a[1].keys() & b[1].keys())}}
    write(out / 'summary.json', json.dumps(summary, ensure_ascii=False, indent=2) + '\n')
    write(out / 'json-shapes.json', json.dumps(shape_delta, ensure_ascii=False, indent=2, sort_keys=True) + '\n')
    for label, report in zip(('old', 'new'), normalized):
        if report:
            compact = {k: v for k, v in report.items() if k != 'json'}
            compact['json_parsed'] = len(report['json'])
            compact['models_parsed'] = sum('/geo_models/' in p for p in report['json'])
            compact['animations_parsed'] = sum(p.endswith('.animation.json') for p in report['json'])
            write(out / ('parser-' + label + '.json'), json.dumps(compact, ensure_ascii=False, indent=2) + '\n')
    lua_report = {}
    for label, ref in [('old', args.old), ('new', args.new)]:
        pack = ref / 'src/main/resources/assets/tacz/custom/tacz_default_gun'
        files, modules = {}, {}
        for p in sorted(pack.rglob('*.lua')):
            # Static receiver scan only. Local table calls may be false positives.
            text = p.read_text(encoding='utf-8-sig')
            rel = p.relative_to(pack).as_posix()
            calls = sorted(set(re.findall(r'\b(?:context|ctx|api|data):([A-Za-z_]\w*)\s*\(', text)))
            parts = rel.split('/')
            modules[parts[0] + '/' + parts[1] + '_' + '/'.join(parts[3:])[:-4]] = {
                'file': rel, 'calls': calls, 'requires': sorted(set(re.findall(r'require\s*\(?\s*[\"\x27]([^\"\x27]+)', text)))}
            if calls:
                files[rel] = calls
        bridge_anim = (ROOT / 'src/lua/AnimationStateMachine.cpp').read_text(encoding='utf-8')
        bridge_logic = (ROOT / 'src/lua/GunLogic.cpp').read_text(encoding='utf-8')
        missing = {
            p: [c for c in calls if '"' + c + '"' not in (bridge_anim if p.startswith('assets/') else bridge_logic)]
            for p, calls in files.items()
            if any('"' + c + '"' not in (bridge_anim if p.startswith('assets/') else bridge_logic) for c in calls)}
        affected = {}
        tree = normalized[0 if label == 'old' else 1]
        for path, obj in (tree or {}).get('json', {}).items():
            if '/data/guns/' not in path or not obj.get('script'):
                continue
            pending = ['data/' + obj['script'].replace(':', '_')]
            seen, issues = set(), {}
            while pending:
                key = pending.pop()
                if key in seen:
                    continue
                seen.add(key)
                module = modules.get(key)
                if not module:
                    issues[key] = ['module not found by static scan']
                    continue
                if module['file'] in missing:
                    issues[module['file']] = missing[module['file']]
                pending.extend('data/' + name for name in module['requires'])
            if issues:
                affected[path] = issues
        lua_report[label] = {'files': files, 'missing_literal_bridge_names': missing,
                             'guns_referencing_missing_names': affected,
                             'requires_v2': sorted(m['file'] for m in modules.values() if 'tacz_default_state_machine_v2' in m['requires'])}
    write(out / 'lua-api.json', json.dumps(lua_report, ensure_ascii=False, indent=2) + '\n')
    if all(normalized):
        data_rows = ['# Default gun data changes', '', 'Production JSON tree; changed top-level keys only. Full values remain in the upstream files.', '',
                     '| File | Changed keys |', '|---|---|']
        old_trees, new_trees = (n['json'] for n in normalized)
        for path in sorted(old_trees.keys() & new_trees.keys()):
            if '/data/guns/' not in path:
                continue
            x, y = old_trees[path], new_trees[path]
            keys = sorted(k for k in x.keys() | y.keys() if x.get(k) != y.get(k))
            if keys:
                data_rows.append(f'| `{path}` | {", ".join("`" + k + "`" for k in keys)} |')
        write(out / 'gun-data-changes.md', '\n'.join(data_rows) + '\n')
    buckets = {
        'mechanics': ['src/main/java/com/tacz/guns/entity/shooter', 'src/main/java/com/tacz/guns/client/gameplay', 'src/main/java/com/tacz/guns/item/ModernKineticGunScriptAPI.java', 'src/main/java/com/tacz/guns/entity/EntityKineticBullet.java', 'src/main/java/com/tacz/guns/event/GunSoundAngerEvent.java', 'src/main/java/com/tacz/guns/event/ammo/DestroyGlassBlock.java', 'src/main/java/com/tacz/guns/config/common', 'src/main/java/com/tacz/guns/config/sync/SyncConfig.java', 'src/main/java/com/tacz/guns/resource/pojo/data/gun/InaccuracyType.java', 'src/main/java/com/tacz/guns/util/block/ProjectileExplosion.java'],
        'network': ['src/main/java/com/tacz/guns/network', 'src/main/java/com/tacz/guns/resource/network', 'src/main/java/com/tacz/guns/api/entity'],
        'schema': ['src/main/java/com/tacz/guns/resource/pojo', 'src/main/java/com/tacz/guns/client/resource/pojo', 'src/main/java/com/tacz/guns/resource/serialize', 'src/main/java/com/tacz/guns/client/resource/serialize'],
        'animation-sound': ['src/main/java/com/tacz/guns/api/client/animation', 'src/main/java/com/tacz/guns/client/animation/statemachine', 'src/main/java/com/tacz/guns/client/sound', 'src/main/java/com/tacz/guns/client/resource/GunDisplayInstance.java'],
    }
    for name, paths in buckets.items():
        write(out / (name + '.diff'), git(args.new, 'diff', '--no-ext-diff', '--unified=4', old_sha, new_sha, '--', *paths))
    print(json.dumps({k: summary[k] for k in ('old', 'new', 'changed_files', 'java_changed', 'pack_files', 'json_mode')}, indent=2))
    print('counts:', {kind: (value['old'], value['new']) for kind, value in sorted(counts.items())})
    print('JSON scan skips:', len(a[4]), len(b[4]))


if __name__ == '__main__':
    main()
