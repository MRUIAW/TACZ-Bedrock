"""Offline ADS equations, log summaries and input-pack evidence; never loads the game.

Python standard library only. Writes JSON to stdout. Source files/packs/logs/options
are read-only. This is a mathematical reference, not execution of production C++.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re


def expo(p):
    return 0.0 if p <= 0 else 1.0 if p >= 1 else 2 ** (10 * p - 10)


def cubic(p):
    p = max(0.0, min(1.0, p))
    return 4 * p ** 3 if p < .5 else 1 - (-2 * p + 2) ** 3 / 2


def fov(base, zoom):
    return math.degrees(2 * math.atan(math.tan(math.radians(base) / 2) / zoom))


def magnification(base, current):
    return math.tan(math.radians(base) / 2) / math.tan(math.radians(current) / 2)


def sensitivity(base, zoom, p, java120):
    q = expo(p) if java120 else p
    current = fov(base, 1 + (zoom - 1) * q)
    return math.atan(math.tan(math.radians(current) / 2) * 1.33) / math.atan(
        math.tan(math.radians(base) / 2) * 1.33)


class Dynamics:
    """Same discrete recurrence as Aiming.cpp / SecondOrderDynamics.java.

    Each step advances simulation .05, scheduled ideally every .006 real seconds.
    Java's actual Thread.sleep(6) adds work/scheduler latency; no bitwise claim.
    """
    def __init__(self, initial, frequency=.5):
        self.x = self.y = initial
        self.v = 0.0
        self.k1 = 1.2 / (math.pi * frequency)
        self.k2 = 1 / (2 * math.pi * frequency) ** 2
        self.k3 = .5 * 1.2 / (2 * math.pi * frequency)

    def step(self, target):
        xd = (target - self.x) / .05
        nxt = self.y + .05 * self.v
        self.v += .05 * (self.x + self.k3 * xd - self.y - self.k1 * self.v) / self.k2
        self.x, self.y = target, nxt
        return self.y + .05 * self.v


def curve_table(base=110, zoom=1.2, idle=60, aimed=60, renew=False):
    rows = []
    for i in range(11):
        p = i / 10
        qw = cubic(p) if renew else expo(p)
        qm = cubic((p - .2) / .8) if renew else expo(p)
        model = idle + (aimed - idle) * qm
        world = fov(base, 1 + (zoom - 1) * qw)
        # Independent algebraic oracle: same optics, expressed in cotangents.
        oracle = math.degrees(2 * math.atan2(math.sin(math.radians(base) / 2),
                     (1 + (zoom - 1) * qw) * math.cos(math.radians(base) / 2)))
        assert abs(world - oracle) < 1e-10
        mw, mm = Dynamics(base), Dynamics(idle)
        for _ in range(1000):
            sw, sm = mw.step(world), mm.step(model)
        assert abs(sw - world) < 1e-9 and abs(sm - model) < 1e-9
        rows.append(dict(p=p, world_curve=qw, model_curve=qm,
                         java_world=world, port_world=world,
                         java_model=model, port_model=model,
                         steady_world=sw, steady_model=sm))
    return rows


def step_response():
    d = Dynamics(0)
    hits = {}
    samples = {}
    for n in range(1, 1001):
        y = d.step(1)
        for threshold in (.1, .5, .632, .9, .98, .99):
            if y >= threshold and str(threshold) not in hits:
                hits[str(threshold)] = n * .006
        if n in (1, 5, 10, 20, 30, 50, 100):
            samples[str(n * .006)] = y
    k1, k2 = d.k1, d.k2
    trace = 2 - .05 * k1 / k2
    determinant = 1 - .05 * k1 / k2 + .05 ** 2 / k2
    disc = math.sqrt(trace * trace - 4 * determinant)
    poles = [(trace + disc) / 2, (trace - disc) / 2]
    return dict(threshold_seconds=hits, samples=samples, discrete_poles=poles,
                real_time_constants=[-.006 / math.log(x) for x in poles])


def rpg_timeline():
    # Controlled illustrative target, not a reconstruction of unlogged frames.
    # ADS modifier arrives at .05s; native base is modeled as a STEP to 106.49.
    fixed, changing = Dynamics(110), Dynamics(110)
    out = []
    for n in range(101):
        t = n * .006
        p = min(t / .2, 1)
        zoom = 1 + .2 * expo(p)
        base = 110 if t < .05 else 106.49
        a, b = fixed.step(fov(110, zoom)), changing.step(fov(base, zoom))
        if n in (0, 5, 10, 15, 20, 25, 30, 34, 40, 50, 100):
            out.append(dict(seconds=t, p=p, fixed_base_smoothed=a,
                            step_base_smoothed=b))
    return out


def jsonc(path):
    # Strip comments with string awareness; sufficient for official JSONC files.
    text = path.read_text(encoding='utf-8-sig')
    token = r'"(?:\\.|[^"\\])*"|//[^\n\r]*|/\*[\s\S]*?\*/'
    text = re.sub(token, lambda m: m[0] if m[0].startswith('"') else '', text)
    return json.loads(text)


def pack_evidence(root):
    # Inspect these loose resources only; not the production registry/zip resolver.
    result = []
    for name in ('rpg7', 'pkm', 'm320', 'm1014', 'minigun'):
        path = root / f'assets/tacz/display/guns/{name}_display.json'
        if not path.is_file():
            raise FileNotFoundError(path)
        display = jsonc(path)
        preset = display.get('ads_preset', 'tacz:legacy')
        ns, key = preset.split(':')
        preset_path = root / f'assets/{ns}/ads_presets/{key}.json'
        resource = jsonc(preset_path) if preset_path.is_file() else None
        data = jsonc(root / f'data/tacz/data/guns/{name}_data.json')
        result.append(dict(gun=name, display_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                            declared_preset=display.get('ads_preset'), preset=preset,
                            preset_sha256=hashlib.sha256(preset_path.read_bytes()).hexdigest()
                           if resource else None,
                           ads_fov=display.get('ads_fov', (resource or {}).get('ads_fov')),
                           iron_zoom=display.get('iron_zoom', 1.2),
                           model_fov=display.get('model_fov', 70),
                           zoom_model_fov=display.get('zoom_model_fov', 70),
                           aim_time=data.get('aim_time'), movement_speed=data.get('movement_speed')))
    return result


def log_evidence(path):
    # A live latest.log may grow; parse and hash the same read-only byte snapshot.
    raw = path.read_bytes()
    rows = []
    gun = None
    for line_number, line in enumerate(raw.decode('utf-8', errors='replace').splitlines(), 1):
        # Context fallback: full line can be emitted after ads-fov on the same frame.
        match = re.search(r'\[hand\] reveal (\S+)', line)
        if match:
            gun = match[1]
        match = re.search(r'\[ads\].* gun=(\S+) full', line)
        if match:
            gun = match[1]
        if '[ads-fov]' not in line:
            continue
        fields = dict(re.findall(r'(base|ironZoom|target|smoothed|variable)=([^\s]+)', line))
        if len(fields) != 5:
            raise ValueError(f'incomplete FOV log at {line_number}')
        vals = {k: float(fields[k]) for k in ('base', 'ironZoom', 'target', 'smoothed')}
        expected = fov(vals['base'], vals['ironZoom'])
        assert abs(expected - vals['target']) < .02, (line_number, expected, vals)
        rows.append(dict(line=line_number, gun_context=gun, **vals,
                         recomputed_target=expected, variable=fields['variable'],
                         instantaneous_gain_from_base=magnification(vals['base'], vals['smoothed']),
                         steady_gain_from_110=magnification(110, expected)))
    return dict(path=str(path), sha256=hashlib.sha256(raw).hexdigest(),
                count=len(rows), rows=rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--log', type=Path)
    parser.add_argument('--pack-root', type=Path, action='append', default=[])
    parser.add_argument('--options', type=Path)
    args = parser.parse_args()
    result = dict(rpg_110=curve_table(), rpg_logged_base=curve_table(106.49),
                  pkm_110=curve_table(110, 1.33, 60, 45, True),
                  dynamics=step_response(), illustrative_timeline=rpg_timeline())
    result['zoom_comparison'] = [dict(gun=g, base=b, zoom=z, java_110=fov(110, z),
        port_target=fov(b, z), extra_gain=magnification(110, b),
        total_gain=magnification(110, fov(b, z)))
        for g, b, z in [('pkm', 101.80, 1.33), ('rpg7', 106.49, 1.2), ('m1014', 109.39, 1.5)]]
    result['sensitivity'] = [dict(gun=g, p=p, java120=sensitivity(110, z, p, True),
        port_same_base=sensitivity(110, z, p, False), port_logged_base=sensitivity(b, z, p, False))
        for g, z, b in [('pkm', 1.33, 101.8), ('rpg7', 1.2, 106.49)] for p in (.1, .5, 1)]
    # Changing axis commutes with optical zoom: H=2 atan(aspect*tan(V/2)).
    axis = []
    for aspect in (4/3, 16/9, 640/346, 21/9):
        h = math.degrees(2 * math.atan(aspect * math.tan(math.radians(110) / 2)))
        for z in (1.2, 1.33):
            v2 = math.degrees(2 * math.atan(math.tan(math.radians(fov(h,z)) / 2) / aspect))
            assert abs(v2 - fov(110,z)) < 1e-10
            axis.append(dict(aspect=aspect, horizontal_base=h, zoom=z, vertical_after=v2,
                             relative_center_gain=magnification(h, fov(h,z))))
    result['axis_commutation'] = axis
    result['packs'] = {str(p): pack_evidence(p) for p in args.pack_root}
    if args.log:
        result['log'] = log_evidence(args.log)
    if args.options:
        result['options'] = dict(path=str(args.options), values=[x for x in
            args.options.read_text(encoding='utf-8-sig').splitlines()
            if x.startswith(('gfx_field_of_view:', 'gfx_field_of_view_toggle:'))])
    print(json.dumps(result, ensure_ascii=True, indent=2))


if __name__ == '__main__':
    main()
