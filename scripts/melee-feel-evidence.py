"""Read-only installed-pack numbers; writes derived evidence, never pack assets."""
import json
import pathlib
import sys
import struct

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from importlib.machinery import SourceFileLoader

audit = SourceFileLoader('melee_audit', str(pathlib.Path(__file__).with_name('audit-melee.py'))).load_module()
root = pathlib.Path(r'F:\Games\Minecraft\LeviLauncher\versions\1.26.60.05-LeviLamina-hi2\mods\tacz\gunpacks')
f32 = lambda x: struct.unpack('f', struct.pack('f', x))[0]
names = {'katana', 'mantis_blade', 'sword_life', 'emergency_baton', 'trident_dea', 'ak47', 'm870'}
rows = []
for p in root.rglob('*_data.json'):
    if p.stem.removesuffix('_data') not in names:
        continue
    data = audit.load(p)
    b = data['bullet']
    speed = f32(f32(b['speed'] * 2) / 20)
    life = int(f32(f32(b['life']) * 20))
    count = max(1, life - 1)
    v, distance = speed, 0
    for i in range(count):
        distance += v
        v *= f32(1 - f32(b.get('friction', 0)))
    rows.append(dict(file=str(p.relative_to(root)), speed=b['speed'], life=b['life'],
        processedSpeed=speed, lifeTicks=life, segments=count, range=distance,
        knockback=b.get('knockback', 0), pellets=b.get('bullet_amount', 1),
        pierce=b.get('pierce', 1), script=data.get('script'), script_param=data.get('script_param')))
print(json.dumps(rows, ensure_ascii=False, indent=2))
