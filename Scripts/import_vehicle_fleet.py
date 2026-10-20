"""Import the complete fleet with full SM5 geometry and a shared palette."""
import hashlib
import json
import os
from pathlib import Path
import unreal

ROOT=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
ART=ROOT/'SourceArt/Vehicles'
BASE='/Game/Vehicles/Fleet'
COMMON='/Game/Vehicles/Common'
assets=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
# This module's stateless utility subsystem is not registered in commandlets.
sm=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
tools=unreal.AssetToolsHelpers.get_asset_tools()
edit=unreal.MaterialEditingLibrary

def master(glass=False):
    name='M_FleetGlass' if glass else 'M_Fleet'
    path=COMMON+'/'+name
    if assets.does_asset_exist(path): return assets.load_asset(path)
    mat=tools.create_asset(name,COMMON,unreal.Material,unreal.MaterialFactoryNew())
    mat.set_editor_property('two_sided',True)
    if glass:
        mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
        mat.set_editor_property('translucency_lighting_mode',unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    for name,default,prop,y in [
        ('Tint',unreal.LinearColor(.3,.35,.4,1),unreal.MaterialProperty.MP_BASE_COLOR,0),
        ('Roughness',.3,unreal.MaterialProperty.MP_ROUGHNESS,180),
        ('Metallic',.15,unreal.MaterialProperty.MP_METALLIC,320),
        ('Opacity',.18,unreal.MaterialProperty.MP_OPACITY,480)]:
        cls=unreal.MaterialExpressionVectorParameter if name=='Tint' else unreal.MaterialExpressionScalarParameter
        expression=edit.create_material_expression(mat,cls,-400,y)
        expression.set_editor_property('parameter_name',name)
        expression.set_editor_property('default_value',default)
        if name!='Opacity' or glass: edit.connect_material_property(expression,'',prop)
    emission=edit.create_material_expression(mat,unreal.MaterialExpressionVectorParameter,-400,650)
    emission.set_editor_property('parameter_name','Emission');emission.set_editor_property('default_value',unreal.LinearColor(0,0,0,1))
    glow=edit.create_material_expression(mat,unreal.MaterialExpressionScalarParameter,-400,800)
    glow.set_editor_property('parameter_name','Glow');glow.set_editor_property('default_value',1)
    mul=edit.create_material_expression(mat,unreal.MaterialExpressionMultiply,-100,650)
    edit.connect_material_expressions(emission,'',mul,'A');edit.connect_material_expressions(glow,'',mul,'B')
    edit.connect_material_property(mul,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.recompile_material(mat);assets.save_loaded_asset(mat)
    return mat

opaque,glass=master(),master(True)
palette={}
# The prototype runs SM5. Import conventional meshes, not Nanite fallbacks.
pipeline=unreal.InterchangeGenericAssetsPipeline()
pipeline.get_editor_property('mesh_pipeline').set_editor_property('build_nanite',False)
pipeline.get_editor_property('mesh_pipeline').set_editor_property('collision',False)
pipeline.get_editor_property('material_pipeline').set_editor_property('import_materials',False)
stack=unreal.InterchangePipelineStackOverride()
stack.set_editor_property('override_pipelines',[unreal.SoftObjectPath(pipeline.get_path_name())])
def material(definition):
    props={k:v for k,v in definition.items() if k!='name'}
    key=hashlib.sha256(json.dumps(props,sort_keys=True).encode()).hexdigest()[:16]
    if key in palette: return palette[key]
    name='MI_'+key;path=COMMON+'/'+name
    if assets.does_asset_exist(path): mi=assets.load_asset(path)
    else:
        mi=tools.create_asset(name,COMMON,unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
        transparent=definition.get('alphaMode')=='BLEND'
        edit.set_material_instance_parent(mi,glass if transparent else opaque)
        pbr=definition.get('pbrMetallicRoughness',{})
        edit.set_material_instance_vector_parameter_value(mi,'Tint',unreal.LinearColor(*pbr.get('baseColorFactor',[1,1,1,1])))
        edit.set_material_instance_vector_parameter_value(mi,'Emission',unreal.LinearColor(*definition.get('emissiveFactor',[0,0,0]),1))
        for k,v in [('Roughness',pbr.get('roughnessFactor',1)),('Metallic',pbr.get('metallicFactor',1)),('Opacity',.18 if transparent else 1),('Glow',1)]:
            edit.set_material_instance_scalar_parameter_value(mi,k,v)
        assets.save_loaded_asset(mi)
    palette[key]=mi
    return mi

fleet=json.loads((ART/'fleet.json').read_text(encoding='utf8'))
if os.environ.get('NB_FLEET_PALETTE_ONLY')=='1':
    for row in fleet:
        data=json.loads((ART/row['vehicle']/'manifest.json').read_text(encoding='utf8'))
        for m in data['materials']: material(m)
    unreal.log('NB_FLEET_PALETTE_OK '+str(len(palette)))
    raise SystemExit(0)
shard=int(os.environ.get('NB_FLEET_SHARD','0'))
shards=int(os.environ.get('NB_FLEET_SHARDS','1'))
results=[]
progress=ROOT/f'Saved/QA/fleet-import-progress-{shard}.txt'
progress.parent.mkdir(parents=True,exist_ok=True)
progress.write_text('',encoding='utf8')
for index,row in enumerate(fleet):
    if index%shards!=shard: continue
    name=row['vehicle'];source=ART/name
    manifest=json.loads((source/'manifest.json').read_text(encoding='utf8'))
    materials={m['name']:material(m) for m in manifest['materials']}
    parts=[]
    for part in manifest['parts']:
        stem='SM_'+part['name'];target=BASE+'/'+name+'/'+stem
        fingerprint=hashlib.sha256((source/part['file']).read_bytes()).hexdigest()
        mesh=assets.load_asset(target) if assets.does_asset_exist(target) else None
        if mesh and assets.get_metadata_tag(mesh,'NBVehicleGLB') not in ('',fingerprint):
            raise RuntimeError('Generated source changed; choose an explicit reimport for '+target)
        if not mesh:
            task=unreal.AssetImportTask()
            for k,v in [('filename',str(source/part['file'])),('destination_path',BASE+'/'+name),('automated',True),('save',True),('async_',False)]:
                task.set_editor_property(k,v)
            task.set_editor_property('options',stack)
            tools.import_asset_tasks([task])
            meshes=[x for x in task.get_objects() if isinstance(x,unreal.StaticMesh)]
            if len(meshes)!=1: raise RuntimeError('Expected one mesh '+target)
            mesh=meshes[0]
            if mesh.get_path_name().split('.')[0]!=target:
                if not assets.rename_loaded_asset(mesh,target): raise RuntimeError('Rename failed '+target)
        assets.set_metadata_tag(mesh,'NBVehicleGLB',fingerprint)
        assets.save_loaded_asset(mesh)
        for slot_index,slot in enumerate(mesh.get_editor_property('static_materials')):
            label=str(slot.get_editor_property('imported_material_slot_name'))
            if label not in materials: raise RuntimeError('Unknown slot '+label)
            mesh.set_material(slot_index,materials[label])
        if assets.get_metadata_tag(mesh,'NBFleetLODs')!='SM5_full_v3':
            nanite=sm.get_nanite_settings(mesh)
            if nanite.get_editor_property('enabled'):
                nanite.set_editor_property('enabled',False)
                sm.set_nanite_settings(mesh,nanite,False)
                options=unreal.StaticMeshReductionOptions()
                options.set_editor_property('auto_compute_lod_screen_size',False)
                setting=unreal.StaticMeshReductionSettings()
                setting.set_editor_property('percent_triangles',1.)
                setting.set_editor_property('screen_size',1.)
                options.set_editor_property('reduction_settings',[setting])
                if sm.set_lods(mesh,options)<0: raise RuntimeError('Full geometry build failed '+target)
            assets.set_metadata_tag(mesh,'NBFleetLODs','SM5_full_v3')
        assets.save_loaded_asset(mesh)
        box=mesh.get_bounding_box();extent=box.max-box.min
        if part['name']!='Body':
            diameter=part['radius_cm']*2
            if abs(extent.x-diameter)>1 or abs(extent.z-diameter)>1: raise RuntimeError('Wheel size '+target)
            if abs(box.max.x+box.min.x)>.1 or abs(box.max.z+box.min.z)>.1: raise RuntimeError('Wheel pivot '+target)
        parts.append({'asset':target,'dimensions_cm':[extent.x,extent.y,extent.z],'lods':sm.get_lod_count(mesh)})
    results.append({'vehicle':name,'removed_parts':manifest['removed_parts'],'repairs':manifest['repairs'],'parts':parts})
    with progress.open('a',encoding='utf8') as f: f.write(f'{index+1}/80 {name} OK\n')
    (ROOT/f'Saved/QA/fleet-import-{shard}.json').write_text(json.dumps(results,indent=2),encoding='utf8')
    unreal.log(f'NB_FLEET_IMPORT {index+1}/{len(fleet)} {name} parts={len(parts)}')
    mesh=None;meshes=[];task=None
    if index%5==4: unreal.SystemLibrary.collect_garbage()
    if (ROOT/'Saved/QA/pause-fleet-import.txt').exists():
        unreal.log('NB_FLEET_PAUSED at a completed vehicle checkpoint')
        raise SystemExit(0)
assert len(results)==len([i for i in range(len(fleet)) if i%shards==shard])
unreal.log(f'NB_FLEET_IMPORT_OK shard={shard} vehicles={len(results)} full_sm5_geometry=1')
