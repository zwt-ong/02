"""Prepare a user-supplied GLB without executing anything from its ZIP archive.

Leaves the original archive intact. Groups the selected car into a body and four
wheel meshes, retaining source normals/UVs and deduplicating identical materials.
"""
import argparse
import collections
import copy
import hashlib
import json
import math
import re
from pathlib import Path
import struct
import zipfile


def read_glb(data):
    magic, version, length = struct.unpack_from('<III', data)
    assert magic == 0x46546C67 and version == 2 and length == len(data)
    chunks = {}
    offset = 12
    while offset < len(data):
        size, kind = struct.unpack_from('<II', data, offset)
        chunks[kind] = data[offset + 8:offset + 8 + size]
        offset += 8 + size
    return json.loads(chunks[0x4E4F534A]), chunks[0x004E4942]


def decode(g, binary, index):
    a = g['accessors'][index]
    assert not a.get('sparse'), 'Sparse source requires explicit conversion'
    v = g['bufferViews'][a['bufferView']]
    fmt = {5121: 'B', 5123: 'H', 5125: 'I', 5126: 'f'}[a['componentType']]
    count = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}[a['type']]
    pack = struct.Struct('<' + fmt * count)
    stride = v.get('byteStride', pack.size)
    start = v.get('byteOffset', 0) + a.get('byteOffset', 0)
    return [pack.unpack_from(binary, start + i * stride) for i in range(a['count'])]


def rotate(p):
    # Epic's glTF converter maps (x,y,z) to UE (x,z,y), meters -> cm.
    # Rotate the supplied car so its nose is UE +X, its left side UE -Y.
    return p[2], p[1], -p[0]


def export_mesh(path, groups, materials):
    binary = bytearray()
    g = {'asset': {'version': '2.0', 'generator': 'NightBlock vehicle adapter'},
         'scene': 0, 'scenes': [{'nodes': [0]}],
         'nodes': [{'name': path.stem, 'mesh': 0}], 'meshes': [],
         'materials': materials, 'buffers': [], 'bufferViews': [], 'accessors': [],
         'extensionsUsed': ['KHR_materials_clearcoat', 'KHR_materials_transmission',
                            'KHR_materials_specular', 'KHR_materials_ior']}

    def add(values, component, kind, target, bounds=False):
        while len(binary) % 4:
            binary.append(0)
        start = len(binary)
        fmt = struct.Struct('<' + ('f' if component == 5126 else 'I') * len(values[0]))
        for row in values:
            assert all(math.isfinite(v) for v in row)
            binary.extend(fmt.pack(*row))
        g['bufferViews'].append({'buffer': 0, 'byteOffset': start,
                                 'byteLength': len(binary) - start, 'target': target})
        a = {'bufferView': len(g['bufferViews']) - 1, 'componentType': component,
             'count': len(values), 'type': kind}
        if bounds:
            a['min'] = [min(v[i] for v in values) for i in range(3)]
            a['max'] = [max(v[i] for v in values) for i in range(3)]
        g['accessors'].append(a)
        return len(g['accessors']) - 1

    primitives = []
    for material, arrays in sorted(groups.items()):
        p, n, uv, ix = (arrays[k] for k in ('p', 'n', 'uv', 'ix'))
        assert len(p) == len(n) == len(uv) and len(ix) % 3 == 0
        assert all(0 <= row[0] < len(p) for row in ix)
        primitives.append({'attributes': {'POSITION': add(p, 5126, 'VEC3', 34962, True),
                                          'NORMAL': add(n, 5126, 'VEC3', 34962),
                                          'TEXCOORD_0': add(uv, 5126, 'VEC2', 34962)},
                           'indices': add(ix, 5125, 'SCALAR', 34963), 'material': material})
    g['meshes'] = [{'name': path.stem, 'primitives': primitives}]
    g['buffers'] = [{'byteLength': len(binary)}]
    js = json.dumps(g, separators=(',', ':')).encode()
    js += b' ' * (-len(js) % 4)
    binary += b'\0' * (-len(binary) % 4)
    path.write_bytes(struct.pack('<III', 0x46546C67, 2, 28 + len(js) + len(binary))
                     + struct.pack('<II', len(js), 0x4E4F534A) + js
                     + struct.pack('<II', len(binary), 0x004E4942) + binary)
    return sum(len(a['ix']) // 3 for a in groups.values())


def prepare(archive, name, root, quiet=False):
    out = root / 'SourceArt' / 'Vehicles' / name
    out.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(archive) as z:
        catalog = [{'name': Path(i.filename).stem, 'size_bytes': i.file_size,
                    'archive_entry': i.filename} for i in z.infolist()
                   if i.filename.startswith('FH6_Rip/glb/') and i.filename.endswith('.glb')]
        (out.parent / 'catalog.json').write_text(json.dumps(catalog, indent=2), encoding='utf8')
        entry = 'FH6_Rip/glb/' + name + '.glb'
        source = z.read(entry)
        (out / 'original.glb').write_bytes(source)
        # Readme is retained as provenance data; no bundled scripts are executed.
        (out.parent / 'SOURCE_README.md').write_bytes(z.read('FH6_Rip/README.md'))
    g, binary = read_glb(source)
    assert len(g['scenes']) == 1 and len(g['scenes'][0]['nodes']) == 1
    parent = g['nodes'][g['scenes'][0]['nodes'][0]]
    assert not any(k in parent for k in ('matrix', 'rotation', 'scale'))
    translation = parent.get('translation', [0, 0, 0])
    nodes = [g['nodes'][i] for i in parent['children']]
    assert all(not any(k in n for k in ('matrix', 'rotation', 'scale', 'translation', 'children')) for n in nodes)
    assert not g.get('images'), 'Texture-bearing inputs require separate texture handling'
    materials, lookup, material_map = [], {}, {}
    for i, material in enumerate(g['materials']):
        props = {k: v for k, v in material.items() if k != 'name'}
        key = json.dumps(props, sort_keys=True)
        if key not in lookup:
            lookup[key] = len(materials)
            materials.append(dict(copy.deepcopy(props), name='VMat_%02d' % len(materials)))
        material_map[i] = lookup[key]
    all_positions = [g['accessors'][p['attributes']['POSITION']]
                     for m in g['meshes'] for p in m['primitives']]
    source_lo = [min(a['min'][i] for a in all_positions) + translation[i] for i in range(3)]
    source_hi = [max(a['max'][i] for a in all_positions) + translation[i] for i in range(3)]
    parts = {'Body': {'nodes': [], 'pivot': [0, 0, 0]}}
    # The pack contains a six-wheel G63 and a BMW with missing rear wheels.
    wheel_codes = sorted({re.match(r'^wheel([a-z]{2})_', n['name'].lower()).group(1)
                          for n in nodes if re.match(r'^wheel([a-z]{2})_', n['name'].lower())})
    for code in wheel_codes:
        label, prefix = 'Wheel' + code.upper(), 'wheel' + code + '_'
        selected = [n for n in nodes if n['name'].lower().startswith(prefix)]
        tread = next(n for n in selected if 'tread' in n['name'].lower())
        a = g['accessors'][g['meshes'][tread['mesh']]['primitives'][0]['attributes']['POSITION']]
        pivot = [(a['min'][i] + a['max'][i]) / 2 + translation[i] for i in range(3)]
        parts[label] = {'nodes': selected, 'pivot': pivot,
                        'radius_cm': (a['max'][1] - a['min'][1]) * 50}
    repairs = []
    for rear, front in [('WheelLR', 'WheelLF'), ('WheelRR', 'WheelRF')]:
        if rear not in parts:
            clone = dict(parts[front])
            clone['source_pivot'] = list(clone['pivot'])
            clone['pivot'] = list(clone['pivot'])
            clone['pivot'][2] -= .60 * (source_hi[2] - source_lo[2])
            clone['synthetic'] = True
            parts[rear] = clone
            repairs.append(rear + ': source rear wheel missing; front wheel duplicated at an approximate axle position')
    wheel_nodes = {id(n) for k, p in parts.items() if k != 'Body' for n in p['nodes']}
    removed = [n for n in nodes if 'controlarm' in n['name'].lower()]
    parts['Body']['nodes'] = [n for n in nodes if id(n) not in wheel_nodes and n not in removed]
    report = {'vehicle': name, 'archive': str(archive), 'entry': entry,
              'source_sha256': hashlib.sha256(source).hexdigest(),
              'source_meshes': len(g['meshes']), 'source_materials': len(g['materials']),
              'textures': 0, 'adapter_version': 3, 'materials': materials, 'parts': [],
              'removed_parts': [n['name'] for n in removed], 'repairs': repairs}
    for label, part in parts.items():
        groups = collections.defaultdict(lambda: {'p': [], 'n': [], 'uv': [], 'ix': []})
        for node in part['nodes']:
            for prim in g['meshes'][node['mesh']]['primitives']:
                assert prim.get('mode', 4) == 4
                a = groups[material_map[prim['material']]]
                base = len(a['p'])
                p = decode(g, binary, prim['attributes']['POSITION'])
                source_pivot = part.get('source_pivot', part['pivot'])
                a['p'].extend(rotate([v[i] + translation[i] - source_pivot[i] for i in range(3)]) for v in p)
                a['n'].extend(rotate(v) for v in decode(g, binary, prim['attributes']['NORMAL']))
                a['uv'].extend(decode(g, binary, prim['attributes']['TEXCOORD_0']))
                a['ix'].extend((v[0] + base,) for v in decode(g, binary, prim['indices']))
        file = out / ('SM_' + label + '.glb')
        triangles = export_mesh(file, groups, materials)
        r = rotate(part['pivot'])
        report['parts'].append({'name': label, 'file': file.name, 'triangles': triangles,
                                'sections': len(groups), 'source_parts': len(part['nodes']),
                                'pivot_cm': [100*r[0], 100*r[2], 100*r[1]],
                                'radius_cm': part.get('radius_cm', 0), 'synthetic': part.get('synthetic', False)})
        if label == 'Body':
            values = [v for arrays in groups.values() for v in arrays['p']]
            report['body_bounds_cm'] = {'min': [100*min(v[i] for v in values) for i in (0, 2, 1)],
                                        'max': [100*max(v[i] for v in values) for i in (0, 2, 1)]}
    report['total_triangles'] = sum(p['triangles'] for p in report['parts'])
    source_triangles = sum(g['accessors'][p['indices']]['count']//3
                           for m in g['meshes'] for p in m['primitives'])
    removed_triangles = sum(g['accessors'][p['indices']]['count']//3 for n in removed for p in g['meshes'][n['mesh']]['primitives'])
    added_triangles = sum(p['triangles'] for p in report['parts'] if p['synthetic'])
    assert report['total_triangles'] == source_triangles - removed_triangles + added_triangles, 'Unexpected lost/duplicated geometry'
    report['removed_triangles'] = removed_triangles
    report['driver_view_cm'] = [-20, -36, min(112, source_hi[1]*78)]
    steering = [a for n in nodes if 'steeringwheel' in n['name'].lower()
                for p in g['meshes'][n['mesh']]['primitives']
                for a in [g['accessors'][p['attributes']['POSITION']]]]
    if steering:
        lo = [min(a['min'][i] for a in steering) + translation[i] for i in range(3)]
        hi = [max(a['max'][i] for a in steering) + translation[i] for i in range(3)]
        report['driver_view_cm'] = [(lo[2]+hi[2])*50-55, -(lo[0]+hi[0])*50,
                                    min(hi[1]*100+8, source_hi[1]*78)]
    (out / 'manifest.json').write_text(json.dumps(report, indent=2), encoding='utf8')
    if not quiet:
        print(json.dumps({k:v for k,v in report.items() if k!='materials'}, indent=2))
    return report


def prepare_fleet(archive, root):
    with zipfile.ZipFile(archive) as z:
        names = sorted(Path(f).stem for f in z.namelist() if f.startswith('FH6_Rip/glb/') and f.endswith('.glb'))
    fleet = []
    for i, name in enumerate(names):
        report = prepare(archive, name, root, quiet=True)
        words = name.split('_')
        brand = {'AUD': 'Audi', 'BMW': 'BMW', 'MER': 'Mercedes'}[words.pop(0).upper()]
        year = words.pop() if words[-1].isdigit() and len(words[-1])==2 else ''
        if words and words[0].isdigit(): words.pop(0)
        display = brand + ' ' + ' '.join(words) + (' (20' + year + ')' if year and int(year)<30 else ' (19'+year+')' if year else '')
        row = {k:report[k] for k in ['vehicle', 'body_bounds_cm', 'driver_view_cm', 'parts', 'repairs', 'removed_parts', 'total_triangles']}
        row['label'] = display
        fleet.append(row)
        print(f'PREPARED {i+1}/{len(names)} {name} removed={len(report["removed_parts"])} wheels={len(report["parts"])-1}', flush=True)
    (root/'SourceArt/Vehicles/fleet.json').write_text(json.dumps(fleet, indent=2), encoding='utf8')
    # Authored catalog compiled into the game; no runtime SourceArt dependency.
    def vector(v): return 'FVector('+','.join(f'{x:.5f}' for x in v)+')'
    lines = ['// Generated by prepare_vehicle_assets.py --all. Do not hand-edit.',
             '#pragma once', '#include "VehicleCatalog.h"',
             'inline const TArray<FNBVehicleSpec>& NBVehicleCatalogData() {',
             '    static const TArray<FNBVehicleSpec> Catalog={']
    for row in fleet:
        wheel_data = ','.join('{TEXT("'+p['name']+'"),'+vector(p['pivot_cm'])+f',{p["radius_cm"]:.5f}f,'+('true' if p['name'] in ['WheelLF','WheelRF'] else 'false')+'}' for p in row['parts'] if p['name']!='Body')
        lines.append('        {TEXT("'+row['vehicle']+'"),TEXT("'+row['label']+'"),'+vector(row['body_bounds_cm']['min'])+','+vector(row['body_bounds_cm']['max'])+','+vector(row['driver_view_cm'])+',{'+wheel_data+'}},')
    lines += ['    };', '    return Catalog;', '}']
    (root/'Source/NightBlock/VehicleCatalogData.h').write_text('\n'.join(lines)+'\n',encoding='utf8')
    print('NB_FLEET_PREPARED', len(fleet), 'repairs',sum(bool(r['repairs']) for r in fleet),flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--archive', type=Path, required=True)
    parser.add_argument('--vehicle', default='AUD_RS6_03')
    parser.add_argument('--all', action='store_true')
    args = parser.parse_args()
    assert args.vehicle.replace('_', '').isalnum(), 'Vehicle must be a catalog identifier'
    root = Path(__file__).resolve().parent.parent
    if args.all: prepare_fleet(args.archive, root)
    else: prepare(args.archive, args.vehicle, root)
