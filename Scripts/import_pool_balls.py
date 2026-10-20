"""Import the user's existing Astra-authored numbered sphere meshes, balls only."""
from pathlib import Path
import json, unreal
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
source=root.parent/'NightBlock_3D_Assets'
assets=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
tools=unreal.AssetToolsHelpers.get_asset_tools()
report=[]
for i in range(16):
    name=f'Ball_{i:02d}'; target=f'/Game/PoolBalls/{name}'
    if assets.does_asset_exist(target): mesh=assets.load_asset(target)
    else:
        task=unreal.AssetImportTask()
        task.set_editor_property('filename',str(source/(name+'.glb')))
        task.set_editor_property('destination_path','/Game/PoolBalls/Imports/'+name)
        task.set_editor_property('automated',True)
        task.set_editor_property('save',True)
        tools.import_asset_tasks([task])
        meshes=[obj for obj in task.get_objects() if isinstance(obj,unreal.StaticMesh)]
        if len(meshes)!=1: raise RuntimeError(name+' expected one sphere')
        mesh=meshes[0]
        if not assets.rename_loaded_asset(mesh,target): raise RuntimeError('Ball rename failed')
    bounds=mesh.get_bounding_box()
    extent=bounds.max-bounds.min
    if not (5.70<extent.x<5.73 and 5.70<extent.y<5.73 and 5.70<extent.z<5.73): raise RuntimeError('Ball size mismatch '+name+' '+str(extent))
    assets.save_loaded_asset(mesh)
    report.append({'asset':target,'source':str(source/(name+'.glb')),'diameter_cm':[extent.x,extent.y,extent.z]})
assets.save_directory('/Game/PoolBalls',only_if_is_dirty=True,recursive=True)
path='/Game/PoolBalls/M_CueTracking'
if not assets.does_asset_exist(path):
    edit=unreal.MaterialEditingLibrary
    material=tools.create_asset('M_CueTracking','/Game/PoolBalls',unreal.Material,unreal.MaterialFactoryNew())
    world=edit.create_material_expression(material,unreal.MaterialExpressionWorldPosition,-700,0)
    local=edit.create_material_expression(material,unreal.MaterialExpressionTransformPosition,-500,0)
    local.set_editor_property('transform_source_type',unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    local.set_editor_property('transform_type',unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    if not edit.connect_material_expressions(world,'',local,''): raise RuntimeError('Tracking local coordinates failed')
    dots=edit.create_material_expression(material,unreal.MaterialExpressionCustom,-250,0)
    input_pin=unreal.CustomInput()
    input_pin.set_editor_property('input_name','P')
    dots.set_editor_property('inputs',[input_pin])
    dots.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    dots.set_editor_property('code','float3 n=normalize(P); float k=max(max(abs(n.x),abs(n.y)),abs(n.z)); return lerp(float3(0.93,0.91,0.84),float3(0.55,0.012,0.008),smoothstep(0.990,0.996,k));')
    if not edit.connect_material_expressions(local,'',dots,'P'): raise RuntimeError('Tracking dots input failed')
    edit.connect_material_property(dots,'',unreal.MaterialProperty.MP_BASE_COLOR)
    rough=edit.create_material_expression(material,unreal.MaterialExpressionConstant,0,200)
    rough.set_editor_property('r',.19)
    edit.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
    edit.recompile_material(material);assets.save_loaded_asset(material)
cue=assets.load_asset('/Game/PoolBalls/Ball_00')
cue.set_material(0,assets.load_asset(path));assets.save_loaded_asset(cue)
(root/'Saved/QA/pool-ball-import.json').write_text(json.dumps(report,indent=2),encoding='utf8')
unreal.log('NB_NUMBERED_BALL_IMPORT_OK 16')
