"""Run with UnrealEditor-Cmd -run=pythonscript -script=<this file>.
Imports the pinned Valdrada building exports and CC0 PBR materials.
"""
import json, re, struct, zlib
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
ART = ROOT / 'SourceArt' / 'Street'
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
SM = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
EDIT = unreal.MaterialEditingLibrary
BASE = '/Game/Street'

def simple_png(path, rgb):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 2, 2, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress((b'\0' + bytes(rgb)*2)*2)) + chunk(b'IEND', b''))

def import_file(file, folder):
    task = unreal.AssetImportTask()
    task.set_editor_property('filename', str(file))
    task.set_editor_property('destination_path', folder)
    task.set_editor_property('automated', True)
    task.set_editor_property('replace_existing', True)
    task.set_editor_property('save', True)
    task.set_editor_property('async_', False)
    TOOLS.import_asset_tasks([task])
    return list(task.get_objects())

textures = {}
for name, rgb in [('white', (255,255,255)), ('normal_flat', (128,128,255)), ('arm_flat', (255,255,0))]:
    f = ART / (name+'.png')
    simple_png(f, rgb)
    tex = next(x for x in import_file(f, BASE+'/Textures') if isinstance(x, unreal.Texture2D))
    textures[name] = tex

for sid, row in json.loads((ART/'materials.json').read_text()).items():
    for key, file in row['maps'].items():
        tex = next(x for x in import_file(ROOT/file, BASE+'/Textures') if isinstance(x, unreal.Texture2D))
        textures[sid+'_'+key] = tex
for name, tex in textures.items():
    if 'normal' in name:
        tex.set_editor_property('srgb', False)
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property('flip_green_channel', name != 'normal_flat')
    elif 'arm' in name:
        tex.set_editor_property('srgb', False)
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS)
    ASSETS.save_loaded_asset(tex)

def expr(mat, cls, x=0, y=0, **props):
    obj = EDIT.create_material_expression(mat, cls, x, y)
    if cls == unreal.MaterialExpressionComponentMask:
        for channel in ['r','g','b','a']: obj.set_editor_property(channel,False)
    for k,v in props.items(): obj.set_editor_property(k, v)
    return obj

def connect(a, output, b, pin):
    # Empty selects the RGB output on both VertexColor and texture expressions.
    if not EDIT.connect_material_expressions(a, '' if output=='RGB' else output, b, pin):
        raise RuntimeError('Material connection failed '+str(a.get_class())+'/'+output+' -> '+str(b.get_class())+'/'+pin)

def master(masked=False):
    name='M_StreetMasked' if masked else 'M_Street'
    mat=ASSETS.load_asset(BASE+'/Materials/'+name) if ASSETS.does_asset_exist(BASE+'/Materials/'+name) else None
    if mat and ASSETS.get_metadata_tag(mat,'NightBlockStreetVersion')=='3':
        EDIT.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
        ASSETS.save_loaded_asset(mat)
        return mat
    if mat: EDIT.delete_all_material_expressions(mat)
    else: mat=TOOLS.create_asset(name, BASE+'/Materials', unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('two_sided', masked)
    EDIT.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    if masked: mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    def scalar(n,v,x,y):
        return expr(mat,unreal.MaterialExpressionScalarParameter,x,y,parameter_name=n,default_value=v)
    uv=expr(mat,unreal.MaterialExpressionTextureCoordinate,-1400,400)
    scale=expr(mat,unreal.MaterialExpressionVectorParameter,-1600,650,parameter_name='UVScale',default_value=unreal.LinearColor(1,1,0,0))
    scale_rg=expr(mat,unreal.MaterialExpressionComponentMask,-1400,650,r=True,g=True)
    connect(scale,'',scale_rg,'')
    scaled=expr(mat,unreal.MaterialExpressionMultiply,-1200,450)
    connect(uv,'',scaled,'A');connect(scale_rg,'',scaled,'B')
    u=expr(mat,unreal.MaterialExpressionComponentMask,-1200,1250,r=True)
    v=expr(mat,unreal.MaterialExpressionComponentMask,-1200,1450,g=True)
    connect(scaled,'',u,'');connect(scaled,'',v,'')
    invert=expr(mat,unreal.MaterialExpressionOneMinus,-1000,1450)
    connect(v,'',invert,'')
    append=expr(mat,unreal.MaterialExpressionAppendVector,-800,1250)
    connect(u,'',append,'A');connect(invert,'',append,'B')
    flip=scalar('FlipV',0,-800,1450)
    local_uv=expr(mat,unreal.MaterialExpressionLinearInterpolate,-600,1250)
    connect(scaled,'',local_uv,'A');connect(append,'',local_uv,'B');connect(flip,'',local_uv,'Alpha')
    world=expr(mat,unreal.MaterialExpressionWorldPosition,-1600,900)
    xy=expr(mat,unreal.MaterialExpressionComponentMask,-1400,900,r=True,g=True)
    connect(world,'',xy,'')
    tile=scalar('TileCm',200,-1400,1100)
    div=expr(mat,unreal.MaterialExpressionDivide,-1200,900)
    connect(xy,'',div,'A');connect(tile,'',div,'B')
    useworld=scalar('WorldUV',0,-1200,1100)
    lerp=expr(mat,unreal.MaterialExpressionLinearInterpolate,-1000,500)
    connect(local_uv,'',lerp,'A');connect(div,'',lerp,'B');connect(useworld,'',lerp,'Alpha')
    def sample(n, texture, sampler, y):
        e=expr(mat,unreal.MaterialExpressionTextureSampleParameter2D,-800,y,parameter_name=n,texture=texture,sampler_type=sampler)
        connect(lerp,'',e,'');return e
    alb=sample('Albedo',textures['white'],unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,-100)
    normal=sample('NormalMap',textures['normal_flat'],unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,200)
    arm=sample('ARM',textures['arm_flat'],unreal.MaterialSamplerType.SAMPLERTYPE_MASKS,550)
    color=expr(mat,unreal.MaterialExpressionVectorParameter,-600,-400,parameter_name='Color',default_value=unreal.LinearColor(1,1,1,1))
    tint=expr(mat,unreal.MaterialExpressionMultiply,-350,-100)
    connect(alb,'RGB',tint,'A');connect(color,'',tint,'B')
    vc=expr(mat,unreal.MaterialExpressionVertexColor,-600,-250)
    product=expr(mat,unreal.MaterialExpressionMultiply,-150,-100)
    connect(tint,'',product,'A');connect(vc,'RGB',product,'B')
    EDIT.connect_material_property(product,'',unreal.MaterialProperty.MP_BASE_COLOR)
    EDIT.connect_material_property(normal,'RGB',unreal.MaterialProperty.MP_NORMAL)
    EDIT.connect_material_property(arm,'R',unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    for label,channel,default,prop,y in [('Roughness','G',.85,unreal.MaterialProperty.MP_ROUGHNESS,450),('Metallic','B',0,unreal.MaterialProperty.MP_METALLIC,700)]:
        parameter=scalar(label,default,-400,y+80)
        mul=expr(mat,unreal.MaterialExpressionMultiply,-150,y)
        connect(arm,channel,mul,'A');connect(parameter,'',mul,'B')
        # Flat ARM has B=0; metallic is the explicit material parameter.
        EDIT.connect_material_property(parameter if label=='Metallic' else mul,'',prop)
    glow=scalar('Glow',0,-150,-400)
    emission=expr(mat,unreal.MaterialExpressionMultiply,50,-300)
    connect(product,'',emission,'A');connect(glow,'',emission,'B')
    EDIT.connect_material_property(emission,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if masked: EDIT.connect_material_property(alb,'A',unreal.MaterialProperty.MP_OPACITY_MASK)
    EDIT.recompile_material(mat)
    ASSETS.set_metadata_tag(mat,'NightBlockStreetVersion','3')
    ASSETS.save_loaded_asset(mat)
    return mat

opaque=master(); masked=master(True)
defs=json.loads((ART/'Buildings/material_defs.json').read_text())
defs['roadPaint']={'color':[.82,.79,.68],'rough':.85,'metal':0,'glow':0}
defs.setdefault('glass',{'color':[.02,.045,.055],'rough':.19,'metal':.35,'glow':0})
defs.setdefault('litWindow',{'color':[.62,.39,.16],'rough':.5,'metal':0,'glow':2})
for sid in json.loads((ART/'materials.json').read_text()):
    defs['Ground_'+sid]={'set':sid,'color':[1,1,1],'rough':.88,'metal':0,'glow':0,'world':True}
defs['Ground_concrete_pavement']['color']=[.65,.66,.67]
materials={}
for name,d in defs.items():
    mat=ASSETS.load_asset(BASE+'/Materials/MI_'+name) if ASSETS.does_asset_exist(BASE+'/Materials/MI_'+name) else None
    if not mat: mat=TOOLS.create_asset('MI_'+name,BASE+'/Materials',unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
    EDIT.set_material_instance_parent(mat,masked if d.get('masked') else opaque)
    maps={key:textures[d['set']+'_'+key] for key in ['color','normal','arm']} if d.get('set') else {'color':textures['white'],'normal':textures['normal_flat'],'arm':textures['arm_flat']}
    if d.get('atlas'):
        maps['color']=next(x for x in import_file(ART/'Buildings'/d['atlas'],BASE+'/Textures') if isinstance(x,unreal.Texture2D))
    for parameter,key in [('Albedo','color'),('NormalMap','normal'),('ARM','arm')]: EDIT.set_material_instance_texture_parameter_value(mat,parameter,maps[key])
    EDIT.set_material_instance_vector_parameter_value(mat,'Color',unreal.LinearColor(*d['color'],1))
    EDIT.set_material_instance_scalar_parameter_value(mat,'FlipV',1 if d.get('atlas') else 0)
    for parameter,key in [('Roughness','rough'),('Metallic','metal'),('Glow','glow')]: EDIT.set_material_instance_scalar_parameter_value(mat,parameter,d[key])
    if d.get('world'):
        EDIT.set_material_instance_scalar_parameter_value(mat,'WorldUV',1)
        tile=json.loads((ART/'materials.json').read_text())[d['set']]['size_m'][0]*100
        EDIT.set_material_instance_scalar_parameter_value(mat,'TileCm',tile)
    ASSETS.save_loaded_asset(mat);materials[name]=mat

results=[]
for row in json.loads((ART/'Buildings/manifest.json').read_text()):
    name=row['name']
    target=BASE+'/Meshes/SM_'+name
    if ASSETS.does_asset_exist(target):
        mesh=ASSETS.load_asset(target)
    else:
        objects=import_file(ART/'Buildings'/(name+'.glb'),BASE+'/Imports/'+name)
        meshes=[x for x in objects if isinstance(x,unreal.StaticMesh)]
        if len(meshes)!=1: raise RuntimeError(f'Expected ONE mesh for {name}, got {len(meshes)}: {objects}')
        mesh=meshes[0]
    if mesh.get_path_name().split('.')[0] != target:
        if ASSETS.does_asset_exist(target):
            # Re-running uses the new import to update the final mesh only.
            raise RuntimeError('Final mesh exists; use explicit reimport: '+target)
        if not ASSETS.rename_loaded_asset(mesh,target): raise RuntimeError('Mesh rename failed')
    slots=[]
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        slot_name=str(slot.get_editor_property('imported_material_slot_name'))
        slot_name=re.sub(r'[^A-Za-z0-9_]','_',slot_name)
        if slot_name not in materials:
            actual=slot.get_editor_property('material_interface')
            slot_name=actual.get_name() if actual else slot_name
        if slot_name not in materials: raise RuntimeError('Unmapped material '+slot_name+' in '+name)
        mesh.set_material(i,materials[slot_name]);slots.append(slot_name)
    body=mesh.get_editor_property('body_setup')
    body.set_editor_property('collision_trace_flag',unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    # The authored meshes are modest (~4K-29K triangles), so no Nanite dependency.
    ASSETS.save_loaded_asset(mesh)
    bounds=mesh.get_bounding_box()
    results.append({'mesh':target,'slots':slots,'min':str(bounds.min),'max':str(bounds.max)})
    unreal.log('NB_STREET_IMPORT '+name+' '+str(bounds))

sky_path=BASE+'/Materials/M_NightSky'
sky=ASSETS.load_asset(sky_path) if ASSETS.does_asset_exist(sky_path) else None
if not sky or ASSETS.get_metadata_tag(sky,'NightBlockStreetVersion')!='3':
    if sky: EDIT.delete_all_material_expressions(sky)
    else: sky=TOOLS.create_asset('M_NightSky',BASE+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    sky.set_editor_property('two_sided',True)
    sky.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    sky.set_editor_property('is_sky',True)
    cv=expr(sky,unreal.MaterialExpressionCameraVectorWS,-600,0)
    z=expr(sky,unreal.MaterialExpressionComponentMask,-400,0,b=True)
    connect(cv,'',z,'')
    ab=expr(sky,unreal.MaterialExpressionAbs,-200,0)
    connect(z,'',ab,'')
    horizon=expr(sky,unreal.MaterialExpressionConstant3Vector,-200,-200,constant=unreal.LinearColor(.025,.045,.085,1))
    zenith=expr(sky,unreal.MaterialExpressionConstant3Vector,-200,200,constant=unreal.LinearColor(.0015,.0035,.012,1))
    blend=expr(sky,unreal.MaterialExpressionLinearInterpolate,0,0)
    connect(horizon,'',blend,'A');connect(zenith,'',blend,'B');connect(ab,'',blend,'Alpha')
    EDIT.connect_material_property(blend,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    EDIT.recompile_material(sky)
    ASSETS.set_metadata_tag(sky,'NightBlockStreetVersion','3')
    ASSETS.save_loaded_asset(sky)

ASSETS.save_directory(BASE,only_if_is_dirty=True,recursive=True)
(ROOT/'Saved/QA').mkdir(parents=True,exist_ok=True)
(ROOT/'Saved/QA/street-import.json').write_text(json.dumps(results,indent=2),encoding='utf8')
unreal.log('NB_STREET_IMPORT_OK '+str(len(results)))
