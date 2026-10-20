"""Inventory user Blender assets with automatic scripts disabled by the launcher."""
import bpy, json, hashlib
from pathlib import Path

root=Path(__file__).resolve().parents[1]
out=root/'SourceArt/Actors';out.mkdir(parents=True,exist_ok=True)
results=[]
for label in ('Characters','Weapons','Attachments'):
    path=Path('C:/Users/z1880/Desktop')/f'HowToFish_{label}(1).blend'
    bpy.ops.wm.open_mainfile(filepath=str(path),load_ui=False,use_scripts=False)
    row={'pack':label,'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'objects':[],
         'actions':[{'name':a.name,'range':list(a.frame_range)} for a in bpy.data.actions],
         'images':[{'name':i.name,'path':i.filepath,'packed':bool(i.packed_file),'size':list(i.size)} for i in bpy.data.images],
         'texts':[t.name for t in bpy.data.texts]}
    for obj in bpy.data.objects:
        item={'name':obj.name,'type':obj.type,'parent':obj.parent.name if obj.parent else None,
              'location':list(obj.location),'dimensions':list(obj.dimensions),'hidden':obj.hide_render,
              'collections':[c.name for c in obj.users_collection]}
        if obj.type=='MESH': item.update(vertices=len(obj.data.vertices),materials=[s.material.name if s.material else '' for s in obj.material_slots],groups=[g.name for g in obj.vertex_groups])
        if obj.type=='ARMATURE': item['bones']=[b.name for b in obj.data.bones]
        row['objects'].append(item)
    results.append(row)
(out/'inventory.json').write_text(json.dumps(results,indent=2),encoding='utf8')
for row in results:
    print('NB_PACK',row['pack'],'objects',len(row['objects']),'actions',row['actions'],'images',row['images'])
    for o in row['objects']: print(o['name'],o['type'],o['parent'],o['dimensions'],o.get('vertices',0))
