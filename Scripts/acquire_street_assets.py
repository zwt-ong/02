"""Acquire a small, pinned subset of Valdrada and CC0 Poly Haven materials.
Only generator source is used: no NYC/OSM city data or character assets.
Run with the ordinary system Python, not inside Unreal.
"""
from pathlib import Path
import concurrent.futures, hashlib, io, json, tarfile, urllib.request

ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / 'ThirdParty' / 'Valdrada'
UA = {'User-Agent': 'NightBlock-street-assets/1.0'}
PINNED_REVISION = '2724c7938f20e068748ad1fd66e907d2bc662e3e'

def get(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=90) as r:
        return r.read()

def save(url, path):
    path.parent.mkdir(parents=True, exist_ok=True)
    data = get(url)
    path.write_bytes(data)
    return {'url': url, 'file': str(path.relative_to(ROOT)), 'sha256': hashlib.sha256(data).hexdigest(), 'bytes': len(data)}

def main():
    commit = PINNED_REVISION
    files = ['LICENSE', 'LICENSING.md', 'src/geo.js', 'src/batcher.js', 'src/kit.js', 'src/rng.js', 'src/textures.js', 'src/buildings/lib.js']
    files += [f'src/buildings/{s}.js' for s in ['tenement', 'brownstone', 'loft', 'mixeduse', 'deco']]
    with concurrent.futures.ThreadPoolExecutor(max_workers=6) as ex:
        records = list(ex.map(lambda f: save(f'https://raw.githubusercontent.com/mkturkcan/valdrada/{commit}/{f}', DEST / f), files))
    # No upstream setup scripts or web application are run.
    (DEST / 'package.json').write_text('{"type":"module","private":true}', encoding='utf8')
    for src in (DEST / 'src').rglob('*.js'):
        text = src.read_text(encoding='utf-8-sig')
        if any(s in text for s in ['child_process', 'node:fs', 'node:http', 'eval(', 'process.env', 'fetch(']):
            raise RuntimeError(f'Unexpected non-geometry code in {src}')
    for package, version in [('three','0.185.1'),('@napi-rs/canvas','0.1.80'),('@napi-rs/canvas-win32-x64-msvc','0.1.80')]:
        npm = json.loads(get(f'https://registry.npmjs.org/{package}/{version}'))
        raw = get(npm['dist']['tarball'])
        assert 'sha512-' + __import__('base64').b64encode(hashlib.sha512(raw).digest()).decode() == npm['dist']['integrity']
        module = DEST / 'node_modules' / package
        module.mkdir(parents=True, exist_ok=True)
        with tarfile.open(fileobj=io.BytesIO(raw), mode='r:gz') as archive:
            for member in archive.getmembers():
                if not member.isfile(): continue
                rel = Path(*Path(member.name).parts[1:])
                if '..' in rel.parts: raise RuntimeError('Unsafe npm archive path')
                p = module / rel
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(archive.extractfile(member).read())
        records.append({'url': npm['dist']['tarball'], 'sha256': hashlib.sha256(raw).hexdigest(), 'integrity': npm['dist']['integrity']})
    materials = {}
    for sid in ['asphalt_02', 'concrete_pavement', 'red_brick', 'brown_brick_02', 'large_sandstone_blocks', 'white_stucco', 'metal_plate_02']:
        info = json.loads(get(f'https://api.polyhaven.com/info/{sid}'))
        available = json.loads(get(f'https://api.polyhaven.com/files/{sid}'))
        row = {'source': f'https://polyhaven.com/a/{sid}', 'license': 'CC0-1.0', 'size_m': [v / 1000 for v in (info.get('dimensions') or [2000, 2000])[:2]], 'maps': {}}
        jobs = []
        for key, short in [('Diffuse','color'), ('nor_gl','normal'), ('arm','arm')]:
            formats = available.get(key, {}).get('2k', {})
            fmt = 'jpg' if 'jpg' in formats else 'png'
            if fmt not in formats: raise RuntimeError(f'Missing map {sid}/{key}')
            p = ROOT / 'SourceArt' / 'Street' / sid / f'{sid}_{short}.{fmt}'
            row['maps'][short] = str(p.relative_to(ROOT)).replace('\\', '/')
            jobs.append((formats[fmt]['url'], p))
        with concurrent.futures.ThreadPoolExecutor(max_workers=3) as ex:
            records += list(ex.map(lambda a: save(*a), jobs))
        materials[sid] = row
        print('Acquired CC0 material', sid, flush=True)
    output = ROOT / 'SourceArt' / 'Street'
    output.mkdir(parents=True, exist_ok=True)
    (output / 'materials.json').write_text(json.dumps(materials, indent=2), encoding='utf8')
    (DEST / 'provenance.json').write_text(json.dumps({'repository': 'https://github.com/mkturkcan/valdrada', 'commit': commit, 'scope': 'MIT standalone building generators only; original NightBlock layout, no OSM data', 'files': records}, indent=2), encoding='utf8')
    print('ACQUIRE_OK', commit, len(records), flush=True)

if __name__ == '__main__': main()
