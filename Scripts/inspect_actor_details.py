import bpy,json
from pathlib import Path
out=Path(__file__).resolve().parents[1]/'SourceArt/Actors/details.json'
rows=[]
for pack in ('Characters','Weapons','Attachments'):
    bpy.ops.wm.open_mainfile(filepath=f'C:/Users/z1880/Desktop/HowToFish_{pack}(1).blend',load_ui=False,use_scripts=False)
    d={'pack':pack,'notes':{t.name:t.as_string() for t in bpy.data.texts},'rigs':[]}
    for rig in bpy.data.objects:
        if rig.type!='ARMATURE':continue
        if pack=='Characters' and rig.name!='RIG_Default NPC':continue
        d['rigs'].append({'name':rig.name,'matrix':[list(r) for r in rig.matrix_world],
            'bones':[{'name':b.name,'head':list(b.head_local),'tail':list(b.tail_local),'parent':b.parent.name if b.parent else None} for b in rig.data.bones]})
    rows.append(d)
out.write_text(json.dumps(rows,indent=2),encoding='utf8')
print('DETAILS_OK')
