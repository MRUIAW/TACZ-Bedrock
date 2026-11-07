"""Offline, standard-library-only geometry audit. Never edits reference assets.

Coordinates: GeoModel model units (16 per block), y down, root y=24-rawY.
Geometry uses binary64 for robust intersection, NOT a GPU/GLM/JOML emulator.
Source formula references and limitations are in docs/ZFIGHT-AK12-PKM.md.
"""
import argparse
import collections
import csv
import hashlib
import itertools
import json
import math
from pathlib import Path
import struct

FACES = [('west', (5, 1, 2, 6)), ('east', (0, 4, 7, 3)),
         ('up', (5, 4, 0, 1)), ('down', (2, 3, 7, 6)),
         ('north', (1, 0, 3, 2)), ('south', (4, 5, 6, 7))]
ZERO = (0, 0, 0)


def add(a, b): return tuple(x+y for x, y in zip(a, b))
def sub(a, b): return tuple(x-y for x, y in zip(a, b))
def mul(a, s): return tuple(x*s for x in a)
def dot(a, b): return sum(x*y for x, y in zip(a, b))
def cross(a, b): return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])
def length(a): return math.sqrt(dot(a, a))
def half(x): return struct.unpack('<e', struct.pack('<e', x))[0]
def f32(x): return struct.unpack('<f', struct.pack('<f', x))[0]


def rotate(p, degrees, java=False):
    r = [math.radians(x) for x in degrees]
    if java:
        # Independent quaternion-vector formula, PoseStack Z,Y,X postmultiplication.
        for axis, angle in zip(((1, 0, 0), (0, 1, 0), (0, 0, 1)), r):
            v, w = mul(axis, math.sin(angle/2)), math.cos(angle/2)
            t = mul(cross(v, p), 2)
            p = add(p, add(mul(t, w), cross(v, t)))
        return p
    x, y, z = p
    a, b, c = r
    y, z = y*math.cos(a)-z*math.sin(a), y*math.sin(a)+z*math.cos(a)
    x, z = x*math.cos(b)+z*math.sin(b), -x*math.sin(b)+z*math.cos(b)
    return (x*math.cos(c)-y*math.sin(c), x*math.sin(c)+y*math.cos(c), z)


def vertices(cube, frame, mirror, java=False, no_inflate=False):
    o, s = cube['origin'], cube['size']
    d = 0 if no_inflate else cube.get('inflate', 0)
    if java:
        # BedrockModel.convertOrigin; BedrockCube{Box,PerFace} xEnd before delta.
        x, y, z = o[0]-frame[0], frame[1]-o[1]-s[1], o[2]-frame[2]
        xe, ye, ze = x+s[0]+d, y+s[1]+d, z+s[2]+d
        x, y, z = x-d, y-d, z-d
        if mirror: x, xe = xe, x
        return [(x, y, z), (xe, y, z), (xe, ye, z), (x, ye, z),
                (x, y, ze), (xe, y, ze), (xe, ye, ze), (x, ye, ze)]
    local = (o[0]-frame[0], frame[1]-o[1]-s[1], o[2]-frame[2])
    lo, hi = sub(local, (d, d, d)), add(add(local, s), (d, d, d))
    if mirror: lo, hi = (hi[0], lo[1], lo[2]), (lo[0], hi[1], hi[2])
    return [(lo[0], lo[1], lo[2]), (hi[0], lo[1], lo[2]),
            (hi[0], hi[1], lo[2]), (lo[0], hi[1], lo[2]),
            (lo[0], lo[1], hi[2]), (hi[0], lo[1], hi[2]),
            (hi[0], hi[1], hi[2]), (lo[0], hi[1], hi[2])]


def hidden(name, parent):
    # GunModelRules.h:44-66; full ammo, standard mag, no attachments, no extra mag.
    return (parent == 'attachment_adapter' or name in {
        'lefthand_pos', 'righthand_pos', 'muzzle_flash', 'shell', 'additional_magazine',
        'mag_extended_1', 'mag_extended_2', 'mag_extended_3', 'mount', 'sight_folded',
        'handguard_tactical', 'muzzle_pos', 'stock_pos', 'grip_pos', 'laser_pos', 'extended_mag_pos'}
        or (name.startswith('shell_') and name[6:].isdigit()))


def make_model(bones, java=False, no_inflate=False, tex_size=(1,1)):
    nodes = {b['name']: dict(raw=b['pivot'], rotation=b.get('rotation', ZERO),
                            parent=b.get('parent'), children=[], quads=[], visible=True)
             for b in bones}
    roots, all_quads, missing = [], [], 0
    for b in bones:
        name, node = b['name'], nodes[b['name']]
        p = b['pivot']
        if node['parent']:
            par = nodes[node['parent']]
            node['pivot'] = (p[0]-par['raw'][0], par['raw'][1]-p[1], p[2]-par['raw'][2])
            par['children'].append(name)
        else:
            node['pivot'] = (p[0], 24-p[1], p[2]); roots.append(name)
        for ci, c in enumerate(b.get('cubes', [])):
            target, frame = node, p
            if 'rotation' in c:
                cp = c['pivot']; helper = f'@{name}:{ci}'
                target = dict(pivot=(cp[0]-p[0], p[1]-cp[1], cp[2]-p[2]),
                              rotation=c['rotation'], parent=name, children=[], quads=[], visible=True)
                nodes[helper] = target; node['children'].append(helper); frame = cp
            box = isinstance(c['uv'], list)
            mirror = box and c.get('mirror', b.get('mirror', False))
            points = vertices(c, frame, mirror, java, no_inflate)
            for face, order in FACES:
                if not box and not c['uv'].get(face):
                    missing += 1
                    # Java emits a degenerate quad at local 0, C++ skips it.
                    continue
                q = dict(bone=name, cube=ci, face=face, source=c,
                         local=[points[i] for i in (order[::-1] if mirror else order)])
                if not box:
                    uv = c['uv'][face]
                    q['uv_outside'] = any(x<0 or x>tex_size[k] for k in range(2)
                        for x in (uv['uv'][k], uv['uv'][k]+uv['uv_size'][k]))
                else:
                    dx,dy,dz = map(math.trunc,c['size']); u,v=c['uv']
                    p1,p2,p3,p4,p5 = u+dz,u+dz+dx,u+dz+2*dx,u+2*dz+dx,u+2*dz+2*dx
                    rects = [(p2,v+dz,p4,v+dz+dy),(u,v+dz,p1,v+dz+dy),
                             (p1,v,p2,v+dz),(p2,v+dz,p3,v),
                             (p1,v+dz,p2,v+dz+dy),(p4,v+dz,p5,v+dz+dy)]
                    rect = rects[[f for f,_ in FACES].index(face)]
                    q['uv_outside'] = any(x<0 or x>tex_size[k%2] for k,x in enumerate(rect))
                target['quads'].append(q); all_quads.append(q)
    groups = []

    def visit(name, chain, invisible, anchor, relative):
        n = nodes[name]
        invisible = invisible or hidden(name, n['parent'])
        n['visible'] = not invisible
        chain = [(n['pivot'], n['rotation'])] + chain
        helper = name.startswith('@')
        if not helper or anchor is None or anchor == 'attachment_adapter' or anchor.endswith('_illuminated'):
            anchor, relative = name, []
        else:
            relative = [(n['pivot'], n['rotation'])] + relative

        def transform(p, steps):
            for pivot, r in steps: p = add(rotate(p, r, java), pivot)
            return p

        for q in n['quads']:
            q['points'] = [transform(p, chain) for p in q['local']]
            q['visible'] = not invisible
            q['rigid'] = [transform(p, relative) for p in q['local']]
            q['anchor_chain'] = chain[len(relative):]
            if not groups or groups[-1]['anchor'] != anchor:
                groups.append(dict(anchor=anchor, quads=[]))
            groups[-1]['quads'].append(q)
        for child in n['children']: visit(child, chain, invisible, anchor, relative)
    for root in roots: visit(root, [], False, None, [])
    for group in groups:
        ps = [p for q in group['quads'] for p in q['rigid']]
        origin = [0., 0., 0.]
        for k in range(3):
            lo, hi = min(p[k]/16 for p in ps), max(p[k]/16 for p in ps)
            center = (lo+hi)/2
            if abs(center)>1024 or abs(center)<=.125 or abs(center)<=4*(hi-lo): continue
            shift = math.copysign(math.floor(abs(center)*16+.5), center)/16
            before = max(abs(half(p[k]/16)-p[k]/16) for p in ps)
            after = max(abs(half(p[k]/16-shift)+shift-p[k]/16) for p in ps)
            if after < before*.5: origin[k] = shift
        precision_axes = []
        for k in range(3):
            values = [p[k]/16 for p in ps]
            center = (min(values)+max(values))/2
            shift = math.copysign(math.floor(abs(center)*16+.5),center)/16
            precision_axes.append(dict(axis=k,center=center,span=max(values)-min(values),
                proposed_shift=shift,before=max(abs(half(p)-p) for p in values),
                after=max(abs(half(p-shift)+shift-p) for p in values)))
        for q in group['quads']:
            q['origin'] = origin
            q['group_span'] = [(max(p[k] for p in ps)-min(p[k] for p in ps))/16 for k in range(3)]
            q['group_center'] = [(max(p[k] for p in ps)+min(p[k] for p in ps))/32 for k in range(3)]
            q['precision_axes'] = precision_axes
            q['packed'] = []
            for p in q['rigid']:
                p = tuple((half(p[k]/16-origin[k])+origin[k])*16 for k in range(3))
                for pivot, r in q['anchor_chain']: p = add(rotate(p, r), pivot)
                q['packed'].append(p)
    return all_quads, missing, len(groups)


def area2(poly):
    return sum(a[0]*b[1]-b[0]*a[1] for a, b in zip(poly, poly[1:]+poly[:1]))/2


def overlap_area(a, b, n):
    # Orthonormal plane basis + Sutherland-Hodgman convex clipping.
    u = mul(sub(a[1], a[0]), 1/length(sub(a[1], a[0])))
    v = cross(n, u)
    project = lambda ps: [(dot(sub(p, a[0]), u), dot(sub(p, a[0]), v)) for p in ps]
    subject, clip = project(a), project(b)
    if area2(clip)<0: clip.reverse()
    for c, d in zip(clip, clip[1:]+clip[:1]):
        if not subject: return 0.
        signed = lambda p: (d[0]-c[0])*(p[1]-c[1])-(d[1]-c[1])*(p[0]-c[0])
        result = []
        for p, q in zip(subject, subject[1:]+subject[:1]):
            dp, dq = signed(p), signed(q)
            if dp>=0: result.append(p)
            if (dp>=0) != (dq>=0):
                t = dp/(dp-dq)
                result.append((p[0]+t*(q[0]-p[0]), p[1]+t*(q[1]-p[1])))
        subject = result
    return abs(area2(subject))


def find_pairs(quads, tolerance=.001, field='points'):
    # Signed normal index; query both signs and neighbors (no sign-canonical seam).
    buckets, prepared = collections.defaultdict(list), []
    for qi, q in enumerate(quads):
        p = q[field]; n = cross(sub(p[1], p[0]), sub(p[2], p[0])); ln = length(n)
        if ln<1e-12: continue
        n = mul(n, 1/ln)
        key = tuple(round(x*1e6) for x in n)
        lo = tuple(min(x[k] for x in p) for k in range(3))
        hi = tuple(max(x[k] for x in p) for k in range(3))
        item = (qi, p, n, lo, hi)
        for sign, delta in itertools.product((-1,1),itertools.product((-1, 0, 1), repeat=3)):
            for j, b, nb, blo, bhi in buckets.get(tuple(sign*key[k]+delta[k] for k in range(3)), ()):
                if length(cross(n, nb))>1e-7: continue
                if any(lo[k]>bhi[k]+tolerance+1e-10 or blo[k]>hi[k]+tolerance+1e-10 for k in range(3)): continue
                gap = max(abs(dot(sub(v, p[0]), n)) for v in b)
                if gap>tolerance+1e-10: continue
                area = overlap_area(p, b, n)
                if area>1e-9: prepared.append((j, qi, gap, area))
        buckets[key].append(item)
    return sorted(prepared)


def pair_stats(quads, pairs):
    result = collections.Counter()
    bones = collections.Counter()
    for i, j, gap, area in pairs:
        a, b = quads[i], quads[j]
        result['pairs'] += 1
        result['within_1e-4'] += gap<=.0001+1e-10
        result['within_1e-7'] += gap<=1e-7+1e-10
        result['same_bone' if a['bone']==b['bone'] else 'cross_bone'] += 1
        result['same_cube'] += a['bone']==b['bone'] and a['cube']==b['cube']
        for key, pred in [('inflate', lambda c: c.get('inflate', 0)!=0),
                          ('rotation', lambda c: 'rotation' in c),
                          ('zero_size', lambda c: 0 in c['size'])]:
            result[key] += pred(a['source']) or pred(b['source'])
        na = cross(sub(a['points'][1], a['points'][0]), sub(a['points'][2], a['points'][0]))
        nb = cross(sub(b['points'][1], b['points'][0]), sub(b['points'][2], b['points'][0]))
        result['same_facing' if dot(na, nb)>0 else 'opposite_facing'] += 1
        result['both_visible'] += a['visible'] and b['visible']
        bones[' / '.join(sorted({a['bone'], b['bone']}))] += 1
    return dict(sorted(result.items())), dict(bones.most_common())


def bounds(ps):
    return [[round(min(p[k] for p in ps), 8) for k in range(3)],
            [round(max(p[k] for p in ps), 8) for k in range(3)]]


def repack(q, origin):
    result=[]
    for p in q['rigid']:
        p=tuple((half(p[k]/16-origin[k])+origin[k])*16 for k in range(3))
        for pivot,r in q['anchor_chain']: p=add(rotate(p,r),pivot)
        result.append(p)
    return result


def plane_gap(a,b):
    n=cross(sub(a[1],a[0]),sub(a[2],a[0])); ln=length(n)
    return max(abs(dot(sub(p,a[0]),n))/ln for p in b) if ln else -1


def write_csv(path, rows):
    with path.open('w', encoding='utf-8', newline='') as f:
        writer = csv.writer(f, lineterminator='\r\n'); writer.writerows(rows)


def self_test():
    a = [(0, 0, 0), (2, 0, 0), (2, 2, 0), (0, 2, 0)]
    assert abs(overlap_area(a, a[::-1], (0, 0, 1))-4)<1e-10
    assert overlap_area(a, [add(p, (2, 0, 0)) for p in a], (0, 0, 1))==0
    assert abs(overlap_area(a, [add(p, (1, 1, 0)) for p in a], (0, 0, 1))-1)<1e-10
    c = dict(origin=[1, 2, 3], size=[2, 3, 4], inflate=.1)
    for mirror in (False, True):
        assert vertices(c, (2, 4, 6), mirror)==vertices(c, (2, 4, 6), mirror, True)
    for r in [(22.5, -37, 80), ZERO]:
        assert length(sub(rotate((1, 2, 3), r), rotate((1, 2, 3), r, True)))<1e-12
    # Parent rotation + child pivot + cube pivot, mirrored box, missing per-face UV.
    bones = [dict(name='root',pivot=[0,0,0],rotation=[5,15,-30]),
             dict(name='child',parent='root',pivot=[1,2,3],rotation=[30,20,10],cubes=[
                 dict(origin=[1,2,3],size=[1,2,3],uv=[0,0],inflate=.001,mirror=True,
                      rotation=[10,20,30],pivot=[2,3,4]),
                 dict(origin=[0,0,0],size=[0,1,1],uv={'west':{'uv':[0,0],'uv_size':[1,1]}})])]
    a,missing,_=make_model(bones); b,_,_=make_model(bones,java=True)
    assert len(a)==7 and missing==5
    assert max(length(sub(x,y)) for q,j in zip(a,b) for x,y in zip(q['points'],j['points']))<1e-12
    # Pair search must include opposite normals, not edge-only contact, and threshold ties.
    quad=[(0,0,0),(1,0,0),(1,1,0),(0,1,0)]
    assert len(find_pairs([dict(points=quad),dict(points=[add(p,(0,0,.001)) for p in quad[::-1]])]))==1
    assert not find_pairs([dict(points=quad),dict(points=[add(p,(1,0,0)) for p in quad])])
    # Actual scale of source gaps: f32 local conversion does not prevent half collapse.
    assert half(f32((.751+8)/16)) == half(f32((.749+8)/16))
    assert half(f32((.751+8)/16)-.5) != half(f32((.749+8)/16)-.5)
    assert half(f32((4.5+.0625)/16)) == half(f32((4.5005+.0625)/16))
    assert half(f32((4.5+.0625)/16)-.28125) != half(f32((4.5005+.0625)/16)-.28125)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference-root', type=Path, required=True)
    parser.add_argument('--output', type=Path, default=Path('docs/zfight-ak12-pkm'))
    args = parser.parse_args(); self_test(); args.output.mkdir(parents=True, exist_ok=True)
    summaries = {}
    for version, gun in [('1.2.0', 'ak12'), ('1.2.0', 'pkm'), ('1.1.8', 'ak47'),
                         ('1.1.8', 'm4a1'), ('1.1.8', 'ai_awp')]:
        rel = f'TACZ-{version}/src/main/resources/assets/tacz/custom/tacz_default_gun/assets/tacz/geo_models/gun/{gun}_geo.json'
        path = args.reference_root / rel
        geo = json.loads(path.read_text(encoding='utf-8'))['minecraft:geometry'][0]
        bones = geo['bones']; desc=geo['description']
        tex_size = (desc['texture_width'],desc['texture_height'])
        quads, missing, groups = make_model(bones,tex_size=tex_size)
        java, _, _ = make_model(bones, java=True,tex_size=tex_size)
        noinflate, _, _ = make_model(bones, no_inflate=True,tex_size=tex_size)
        pairs, jpairs = find_pairs(quads), find_pairs(java)
        stats, bybone = pair_stats(quads, pairs)
        vis = [q for q in quads if q['visible']]
        vpairs = find_pairs(vis)
        packed_pairs = find_pairs(vis, field='packed')
        oldset = {(i, j) for i, j, _, _ in vpairs}
        packed_new = [p for p in packed_pairs if (p[0], p[1]) not in oldset]
        ni = {(i, j) for i, j, _, _ in find_pairs(noinflate)}
        stats['inflate_dependent'] = sum((i, j) not in ni and
            (quads[i]['source'].get('inflate', 0)!=0 or quads[j]['source'].get('inflate', 0)!=0)
            for i, j, _, _ in pairs)
        cubes = [c for b in bones for c in b.get('cubes', [])]
        summary = dict(source=rel, sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
            bones=len(bones), cubes=len(cubes), inflate=sum(c.get('inflate', 0)!=0 for c in cubes),
            rotation=sum('rotation' in c for c in cubes), zero_size=sum(0 in c['size'] for c in cubes),
            quads=len(quads), missing_faces=missing, rigid_groups=groups,
            stats=stats, by_bone=bybone, visible_stats=pair_stats(vis, vpairs)[0],
            visible_half_simulation=dict(pairs=len(packed_pairs), newly_coplanar=len(packed_new),
                                         note='conditional half4 simulation, not runtime format proof'),
            java_pairs=len(jpairs), java_pair_symmetric_difference=len(
                {(i,j) for i,j,_,_ in pairs}^{(i,j) for i,j,_,_ in jpairs}),
            java_max_vertex_delta=max(length(sub(a,b)) for q,jq in zip(quads,java)
                                      for a,b in zip(q['points'],jq['points'])),
            by_bone_bounds={b['name']:bounds([p for q in quads if q['bone']==b['name'] for p in q['points']])
                            for b in bones if b.get('cubes')})
        summary['source_rotation_bones'] = sum(any(b.get('rotation',ZERO)) for b in bones)
        summary['duplicate_bone_names'] = len(bones)-len({b['name'] for b in bones})
        summary['zero_size_cubes'] = [dict(bone=b['name'],cube=i,origin=c['origin'],size=c['size'],
            inflate=c.get('inflate',0),drawn_faces=[f for f,_ in FACES if isinstance(c['uv'],list) or c['uv'].get(f)])
            for b in bones for i,c in enumerate(b.get('cubes',[])) if 0 in c['size']]
        focus_names = {'ak12': {'group23', 'upper2', 'deco2', 'bolt3'},
                       'pkm': {'box', 'box2', 'box3', 'box4'}}.get(gun, set())
        focus = [q for q in quads if q['bone'] in focus_names and q['visible']]
        fpairs = find_pairs(focus, tolerance=.02)
        rows_focus = [['bone_a','cube_a','face_a','bone_b','cube_b','face_b',
                       'gap','area','half_max_plane_distance','origin_a','origin_b',
                       'bounds_a','bounds_b','inflate_a','inflate_b','candidate_gap']]
        collapse = []
        for i,j,gap,area in fpairs:
            a,b = focus[i],focus[j]
            pa,pb = a['packed'],b['packed']
            hg = plane_gap(pa,pb)
            def candidate(q):
                origin=list(q['origin'])
                if gun=='ak12' and q['bone']=='group23': origin[0]=.5
                if gun=='pkm' and q['bone']=='box':
                    if q['face']=='south': origin[2]=.28125
                    if q['face']=='north': origin[2]=-.046875
                return repack(q,origin)
            cg=plane_gap(candidate(a),candidate(b))
            row = [a['bone'],a['cube'],a['face'],b['bone'],b['cube'],b['face'],
                   f'{gap:.12g}',f'{area:.12g}',f'{hg:.12g}',a['origin'],b['origin'],
                   bounds(a['points']),bounds(b['points']),a['source'].get('inflate',0),b['source'].get('inflate',0),f'{cg:.12g}']
            rows_focus.append(row)
            if gap>1e-7 and 0<=hg<=1e-7: collapse.append(row)
        if focus:
            write_csv(args.output / f'{gun}-focus-near.csv', rows_focus)
            summary['focus_half_collapsed'] = collapse
            summary['focus_stats'] = pair_stats(focus,find_pairs(focus))[0]
            summary['focus_groups'] = {q['bone']:dict(origin_blocks=q['origin'],
                center_blocks=q['group_center'],span_blocks=q['group_span'],
                precision_axes=q['precision_axes']) for q in focus}
            summary['focus_uv_outside'] = sum(q['uv_outside'] for q in focus)
            summary['candidate_restored_gaps'] = sum(float(row[-1])>1e-7 for row in collapse)
            summary['focus_cubes'] = [dict(bone=b['name'],index=i, **{k:c[k] for k in
                ('origin','size','inflate','rotation','pivot') if k in c}) for b in bones
                for i,c in enumerate(b.get('cubes',[])) if b['name'] in focus_names
                and (c.get('inflate',0)!=0 or 0 in c['size'])]
        summaries[f'{version}/{gun}'] = summary
        rows = [['bone_a','cube_a','face_a','bone_b','cube_b','face_b','gap_model_units',
                 'overlap_area_model_units2','both_visible','inflate_a','inflate_b',
                 'rotated_a','rotated_b','bounds_a','bounds_b']]
        for i,j,gap,area in pairs:
            a,b = quads[i],quads[j]
            rows.append([a['bone'],a['cube'],a['face'],b['bone'],b['cube'],b['face'],
                f'{gap:.12g}',f'{area:.12g}',int(a['visible'] and b['visible']),
                a['source'].get('inflate',0),b['source'].get('inflate',0),
                int('rotation' in a['source']),int('rotation' in b['source']),
                json.dumps(bounds(a['points'])),json.dumps(bounds(b['points']))])
        write_csv(args.output / f'{gun}-pairs.csv', rows)
        rows = [['bone_a','cube_a','face_a','bone_b','cube_b','face_b','half_gap','area','origin_a','origin_b','bounds_a','bounds_b']]
        for i,j,gap,area in packed_new:
            a,b=vis[i],vis[j]
            rows.append([a['bone'],a['cube'],a['face'],b['bone'],b['cube'],b['face'],
                         f'{gap:.12g}',f'{area:.12g}',a['origin'],b['origin'],
                         bounds(a['points']),bounds(b['points'])])
        write_csv(args.output / f'{gun}-half-new.csv', rows)
        print(f'{version}/{gun}: cubes={len(cubes)} pairs={len(pairs)} visible={len(vpairs)} half_new={len(packed_new)} java_delta={summary["java_max_vertex_delta"]:.4g}')
    (args.output / 'summary.json').write_text(json.dumps(summaries, ensure_ascii=False, indent=2, sort_keys=True)+'\n',encoding='utf-8',newline='\r\n')
    examples = []
    for name, world, pivot, shift in [('ak12_side_a',.751,-8,.5),('ak12_side_b',.749,-8,.5),
                                    ('pkm_front_a',4.5,-.0625,.28125),('pkm_front_b',4.5005,-.0625,.28125),
                                    ('pkm_back_a',-.75,-.0625,-.046875),('pkm_back_b',-.7498,-.0625,-.046875)]:
        local = f32(f32(world-pivot)/16)
        examples.append(dict(name=name,world_model_units=world,pivot_model_units=pivot,
            local_blocks=local,half_restored_model_units=half(local)*16+pivot,
            candidate_shift_blocks=shift,candidate_restored_model_units=(half(f32(local-shift))+shift)*16+pivot))
    (args.output / 'synthetic.json').write_text(json.dumps(examples,indent=2)+'\n',encoding='utf-8',newline='\r\n')


if __name__ == '__main__': main()
