"""Generate the diagnostic ladder from the verified probe; no installation I/O."""
import copy
import json
from pathlib import Path

root = Path(__file__).resolve().parents[1]
folder = root / 'packs/resource_packs/tacz_rp/particles/tacz'
probe = json.loads((folder / 'smoke_probe.particle.json').read_text())
original = json.loads((folder / 'trail_campfire_signal_smoke.particle.json').read_text())
# Variant 0 changes variable names only; preserve the proven expressions.
current = json.loads(json.dumps(probe).replace('tacz_probe_', 'tacz_trail_'))
collision = dict(enabled=True, collision_drag=0, coefficient_of_restitution=0,
                 collision_radius=0.125, expire_on_contact=False)
for stage in range(6):
    c = current['particle_effect']['components']
    target = original['particle_effect']['components']
    if stage == 1:
        c['minecraft:particle_lifetime_expression'] = copy.deepcopy(target['minecraft:particle_lifetime_expression'])
    if stage == 2:
        c['minecraft:particle_appearance_billboard']['size'] = copy.deepcopy(target['minecraft:particle_appearance_billboard']['size'])
    if stage == 3:
        c['minecraft:particle_motion_dynamic'] = copy.deepcopy(target['minecraft:particle_motion_dynamic'])
    if stage == 4:
        c['minecraft:particle_appearance_tinting'] = copy.deepcopy(target['minecraft:particle_appearance_tinting'])
    if stage == 5:
        c['minecraft:particle_motion_collision'] = collision
    current['particle_effect']['description']['identifier'] = f'tacz:trail_exp_{stage}'
    text = json.dumps(current, indent=2) + '\n'
    (folder / f'trail_exp_{stage}.particle.json').write_bytes(text.replace('\n', '\r\n').encode())
