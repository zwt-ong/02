"""Export user assets only; preserve originals and disable embedded scripts."""
import bpy,json,math,re
from pathlib import Path
from mathutils import Matrix,Vector,Quaternion

ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'SourceArt/Actors'
OUT.mkdir(parents=True,exist_ok=True)
def open_pack(name):
    source=OUT/'Originals'/f'HowToFish_{name}(1).blend'
    bpy.ops.wm.open_mainfile(filepath=str(source),load_ui=False,use_scripts=False)
    image=bpy.data.images.get('Colors.png');image.filepath_raw=str(OUT/'Colors.png');image.file_format='PNG';image.save()
    return bpy.context.scene
def select(objects):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:obj.hide_set(False);obj.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]
def fbx(path,objects,anim=False):
    select(objects)
    bpy.ops.export_scene.fbx(filepath=str(path),use_selection=True,object_types={'ARMATURE','MESH'},
        add_leaf_bones=False,use_armature_deform_only=True,bake_anim=anim,bake_anim_use_all_actions=False,
        bake_anim_use_nla_strips=False,bake_anim_simplify_factor=0,axis_forward='-Y',axis_up='Z',path_mode='STRIP')
def glb(path,objects):
    select(objects)
    bpy.ops.export_scene.gltf(filepath=str(path),export_format='GLB',use_selection=True,export_animations=False,
        export_skins=False,export_yup=True)
scene=open_pack('Characters');characters=[];first=None
for rig in sorted([o for o in bpy.data.objects if o.type=='ARMATURE'],key=lambda o:o.name):
    original=rig.name.removeprefix('RIG_');name=re.sub(r'[^A-Za-z0-9]+','_',original).strip('_')
    parts=[o for o in bpy.data.objects if o.type=='MESH' and o.parent==rig]
    for part in parts:
        category='Skin' if part.name.endswith('_CharacterHead') else 'Cloth' if part.name.endswith('_Outfit') else 'Hat' if part.name.endswith('_Hat') else 'Detail'
        for slot in part.material_slots:
            if slot.material:
                copy=slot.material.copy();copy.name='NPC_'+category;slot.material=copy
    # Source feet are at Z=0; common 1.3 scale keeps every shared bind pose equal.
    rig.location=(0,0,0);rig.scale=(1.3,)*3;rig.name='NBRoot'
    bpy.context.view_layer.update()
    fbx(OUT/f'SK_{name}.fbx',[rig]+parts)
    characters.append({'id':name,'label':original,'file':f'SK_{name}.fbx'})
    if original=='Default NPC':first=rig
    rig.name='EXPORTED_'+name

# Make original simple in-place gait clips on the shared rig; no source clips exist.
rig=first;rig.name='NBRoot';scene.render.fps=30
animations=[]
for name,frames,amplitude in [('Idle',60,0),('Walk',30,.40),('Run',20,.70),('Hold',60,0),('WalkHold',30,.40),('RunHold',20,.70)]:
    action=bpy.data.actions.new(name);rig.animation_data_create();rig.animation_data.action=action
    scene.frame_start=1;scene.frame_end=frames+1
    for f in range(1,frames+2):
        phase=(f-1)/frames*2*math.pi
        for bone in rig.pose.bones:
            bone.rotation_mode='QUATERNION';q=Quaternion();bone.location=(0,0,0)
            side=-1 if bone.name.endswith('_L') else 1
            if bone.name.startswith('ArmUpper'):
                if 'Hold' in name or name=='Hold':
                    q=Quaternion((0,0,1),-.8 if side==1 else 2.)
                else:q=Quaternion((1,0,0),-side*math.sin(phase)*amplitude*.65) @ Quaternion((0,1,0),side*1.35)
            elif bone.name=='ArmLower_R' and ('Hold' in name or name=='Hold'):q=Quaternion((0,0,1),-1.35)
            elif bone.name.startswith('LegUpper'):q=Quaternion((1,0,0),side*math.sin(phase)*amplitude)
            elif bone.name.startswith('LegLower'):q=Quaternion((1,0,0),max(0,-side*math.sin(phase))*amplitude*.9)
            elif bone.name=='Body':bone.location.z=(abs(math.sin(phase))*.012 if amplitude else math.sin(phase)*.003)
            ref=bone.bone.matrix_local.to_quaternion()
            bone.rotation_quaternion=ref.inverted() @ q @ ref
            bone.keyframe_insert('rotation_quaternion',frame=f);bone.keyframe_insert('location',frame=f)
    # Armature-only FBX uses the current pose for its node rest transforms.
    # Give it a true bind pose outside the exported 1..N clip range.
    for bone in rig.pose.bones:
        bone.rotation_quaternion=Quaternion();bone.location=(0,0,0)
        bone.keyframe_insert('rotation_quaternion',frame=0);bone.keyframe_insert('location',frame=0)
    scene.frame_set(0)
    fbx(OUT/f'A_{name}.fbx',[rig],True);animations.append(name)

weapons=[];scene=open_pack('Weapons')
for key in ('AR','Pistol','SMG','Shotgun','Sniper'):
    rig=bpy.data.objects['RIG_'+key]
    parts=[o for o in bpy.data.objects if o.type=='MESH' and o.parent==rig]
    # Grip-frame muzzle is +Z (AR/pistol/sniper) or +X (shotgun/SMG).
    rotate=Matrix(((0,0,1),(1,0,0),(0,1,0))) if key in ('AR','Pistol','Sniper') else Matrix.Identity(3)
    meshes=[];bounds=[]
    for part in parts:
        local=rig.matrix_world.inverted() @ part.matrix_world
        obj=bpy.data.objects.new(key+'Part',part.data.copy());scene.collection.objects.link(obj)
        for v in obj.data.vertices:v.co=rotate @ (local @ v.co);bounds.append(list(v.co))
        meshes.append(obj)
    select(meshes);bpy.ops.object.join();obj=bpy.context.object;obj.name='SM_'+key
    glb(OUT/f'SM_{key}.glb',[obj])
    limits=[[min(p[i] for p in bounds) for i in range(3)],[max(p[i] for p in bounds) for i in range(3)]]
    weapons.append({'id':key,'file':f'SM_{key}.glb','blender_bounds':limits})
    print('NB_GUN_BOUNDS',key,limits)

attachments=[];scene=open_pack('Attachments')
for obj in list(bpy.data.objects):
    if obj.type!='MESH' or not obj.name.startswith('ATT_'):continue
    props={k:list(obj[k]) if not isinstance(obj[k],(str,int,float,bool)) else obj[k] for k in obj.keys()}
    original=obj.name;obj.location=(0,0,0)
    weapon=props.get('source_weapon','')
    if weapon!='Bow':
        rotate=Matrix(((0,0,1),(1,0,0),(0,1,0))) if weapon in ('Assault Rifle','Pistol','Sniper Rifle','Sniperrifle','Sniper') else Matrix.Identity(3)
        offset=Vector(props.get('mount_offset_m',(0,0,0)))
        for v in obj.data.vertices:v.co=rotate @ (v.co+offset)
    glb(OUT/(original+'.glb'),[obj]);attachments.append({'id':original,'file':original+'.glb','properties':props})

data={'characters':characters,'animations':animations,'weapons':weapons,'attachments':attachments}
(OUT/'manifest.json').write_text(json.dumps(data,indent=2),encoding='utf8')
print('NB_ACTOR_EXPORT_OK',len(characters),len(weapons),len(attachments))
