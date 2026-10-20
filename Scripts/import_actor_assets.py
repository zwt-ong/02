"""Sequential native import of the user-provided actor pack and authored gaits."""
import unreal,json
from pathlib import Path
ROOT=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
ART=ROOT/'SourceArt/Actors';data=json.loads((ART/'manifest.json').read_text())
assets=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem);tools=unreal.AssetToolsHelpers.get_asset_tools()
def load(path):return assets.load_asset(path) if assets.does_asset_exist(path) else None
sm=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
edit=unreal.MaterialEditingLibrary;BASE='/Game/Actors'
unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
def task(file,folder,name,options=None):
    t=unreal.AssetImportTask()
    for k,v in [('filename',str(file)),('destination_path',folder),('destination_name',name),('automated',True),('save',True),('replace_existing',True)]:t.set_editor_property(k,v)
    if options:t.set_editor_property('options',options)
    tools.import_asset_tasks([t]);objects=list(t.get_objects())
    for obj in objects:assets.save_loaded_asset(obj)
    return objects
texture=load(BASE+'/Common/Colors')
if not texture:texture=next(x for x in task(ART/'Colors.png',BASE+'/Common','Colors') if isinstance(x,unreal.Texture2D))
texture.set_editor_property('filter',unreal.TextureFilter.TF_NEAREST);assets.save_loaded_asset(texture)
mat=load(BASE+'/Common/M_Palette')
if not mat:mat=tools.create_asset('M_Palette',BASE+'/Common',unreal.Material,unreal.MaterialFactoryNew())
if assets.get_metadata_tag(mat,'NBPaletteVersion')!='tinted_v2':
    edit.delete_all_material_expressions(mat)
    mat.set_editor_property('two_sided',True)
    tex=edit.create_material_expression(mat,unreal.MaterialExpressionTextureSampleParameter2D,-300,0)
    tex.set_editor_property('parameter_name','Palette');tex.set_editor_property('texture',texture)
    tint=edit.create_material_expression(mat,unreal.MaterialExpressionVectorParameter,-300,-180);tint.set_editor_property('parameter_name','Tint');tint.set_editor_property('default_value',unreal.LinearColor(1,1,1,1))
    mul=edit.create_material_expression(mat,unreal.MaterialExpressionMultiply,0,0)
    edit.connect_material_expressions(tex,'RGB',mul,'A');edit.connect_material_expressions(tint,'RGB',mul,'B')
    edit.connect_material_property(mul,'',unreal.MaterialProperty.MP_BASE_COLOR)
    rough=edit.create_material_expression(mat,unreal.MaterialExpressionConstant,-300,200);rough.set_editor_property('r',.7)
    edit.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS);edit.recompile_material(mat);assets.set_metadata_tag(mat,'NBPaletteVersion','tinted_v2');assets.save_loaded_asset(mat)
edit.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH);assets.save_loaded_asset(mat)
palette=[(.35,.6,.95),(.9,.8,.65),(.3,.7,.5),(.65,.7,.8),(.4,.55,.35),(.6,.55,.35),(.4,.55,.8),(.9,.65,.25),(.65,.25,.3),(.3,.6,.65),(.7,.35,.6),(.3,.6,.4),(.7,.5,.7),(.4,.5,.3),(.6,.4,.25),(.3,.4,.6),(.6,.65,.7)]
def character_material(index,slot):
    color=(.98,.72,.5) if 'Skin' in slot else palette[index] if 'Cloth' in slot else (.45,.5,.6)
    name=f'MI_Character_{index}_{"Skin" if "Skin" in slot else "Cloth" if "Cloth" in slot else "Detail"}'
    mi=load(BASE+'/Common/'+name) or tools.create_asset(name,BASE+'/Common',unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
    edit.set_material_instance_parent(mi,mat);edit.set_material_instance_vector_parameter_value(mi,'Tint',unreal.LinearColor(*color,1));assets.save_loaded_asset(mi,False);return mi

skeleton=None;report={'characters':[],'animations':[],'static':[]}
for index,row in enumerate(data['characters']):
    name='SK_'+row['id'];path=BASE+'/Characters/'+name;mesh=load(path)
    if mesh and assets.get_metadata_tag(mesh,'NBActorSkinVersion')!='styled_v3':mesh=None
    if not mesh:
        o=unreal.FbxImportUI();o.set_editor_property('import_as_skeletal',True);o.set_editor_property('mesh_type_to_import',unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        o.set_editor_property('automated_import_should_detect_type',False);o.set_editor_property('import_animations',False)
        o.set_editor_property('import_materials',False);o.set_editor_property('import_textures',False);o.set_editor_property('create_physics_asset',False)
        o.set_editor_property('reset_to_fbx_on_material_conflict',True)
        if skeleton:o.set_editor_property('skeleton',skeleton)
        o.get_editor_property('skeletal_mesh_import_data').set_editor_property('import_morph_targets',False)
        mesh=next(x for x in task(ART/row['file'],BASE+'/Characters',name,o) if isinstance(x,unreal.SkeletalMesh))
    if not skeleton:
        skeleton=mesh.get_editor_property('skeleton')
        if not skeleton:raise RuntimeError('Imported character has no skeleton')
        assets.save_loaded_asset(skeleton)
    materials=mesh.get_editor_property('materials')
    for slot_index in range(len(materials)):
        m=materials[slot_index]
        label=str(m.get_editor_property('imported_material_slot_name'))
        unreal.log('NB_ACTOR_SLOT '+row['id']+' '+label)
        m.set_editor_property('material_interface',character_material(index,label))
        materials[slot_index]=m
    assets.set_metadata_tag(mesh,'NBActorSkinVersion','styled_v3')
    mesh.set_editor_property('materials',materials);assets.save_loaded_asset(mesh,False)
    report['characters'].append(mesh.get_path_name());unreal.log('NB_ACTOR_CHARACTER '+row['id'])
for name in data['animations']:
    path=BASE+'/Animations/A_'+name;clip=load(path)
    if clip and assets.get_metadata_tag(clip,'NBActorAnimationVersion')!='bind_frame_v2':clip=None
    if not clip:
        o=unreal.FbxImportUI();o.set_editor_property('import_mesh',False);o.set_editor_property('import_animations',True)
        o.set_editor_property('mesh_type_to_import',unreal.FBXImportType.FBXIT_ANIMATION);o.set_editor_property('automated_import_should_detect_type',False)
        o.set_editor_property('skeleton',skeleton);o.set_editor_property('import_materials',False);o.set_editor_property('import_textures',False)
        clip=next(x for x in task(ART/('A_'+name+'.fbx'),BASE+'/Animations','A_'+name,o) if isinstance(x,unreal.AnimSequence))
        if clip.get_path_name().split('.')[0]!=path:assets.rename_loaded_asset(clip,path)
    assets.set_metadata_tag(clip,'NBActorAnimationVersion','bind_frame_v2');assets.save_loaded_asset(clip);report['animations'].append(clip.get_path_name())

pipeline=unreal.InterchangeGenericAssetsPipeline()
pipeline.get_editor_property('mesh_pipeline').set_editor_property('build_nanite',False)
pipeline.get_editor_property('mesh_pipeline').set_editor_property('collision',False)
pipeline.get_editor_property('material_pipeline').set_editor_property('import_materials',False)
stack=unreal.InterchangePipelineStackOverride();stack.set_editor_property('override_pipelines',[unreal.SoftObjectPath(pipeline.get_path_name())])
for row in data['weapons']+data['attachments']:
    name='SM_'+row['id'];folder=BASE+('/Weapons' if row in data['weapons'] else '/Attachments');path=folder+'/'+name
    mesh=load(path)
    if mesh and assets.get_metadata_tag(mesh,'NBActorExportVersion')!='grip_forward_v2':mesh=None
    if not mesh:
        mesh=next(x for x in task(ART/row['file'],folder,name,stack) if isinstance(x,unreal.StaticMesh))
        if mesh.get_path_name().split('.')[0]!=path:assets.rename_loaded_asset(mesh,path)
    for i in range(len(mesh.get_editor_property('static_materials'))):mesh.set_material(i,mat)
    assets.set_metadata_tag(mesh,'NBActorExportVersion','grip_forward_v2')
    assets.save_loaded_asset(mesh);report['static'].append(mesh.get_path_name())
(ROOT/'Saved/QA/actor-import.json').write_text(json.dumps(report,indent=2))
unreal.log('NB_ACTOR_IMPORT_OK '+str({k:len(v) for k,v in report.items()}))
