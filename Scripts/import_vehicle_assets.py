"""Import the prepared RS6 as five native Unreal meshes with shared materials."""
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
ART = ROOT / 'SourceArt/Vehicles/AUD_RS6_03'
BASE = '/Game/Vehicles/AUD_RS6_03'
manifest = json.loads((ART / 'manifest.json').read_text(encoding='utf8'))
assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
tools = unreal.AssetToolsHelpers.get_asset_tools()
edit = unreal.MaterialEditingLibrary


def master(glass=False):
    name = 'M_VehicleGlass' if glass else 'M_Vehicle'
    path = BASE + '/Materials/' + name
    mat = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        name, BASE + '/Materials', unreal.Material, unreal.MaterialFactoryNew())
    edit.delete_all_material_expressions(mat)
    mat.set_editor_property('two_sided', True)
    if glass:
        mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
        mat.set_editor_property('translucency_lighting_mode', unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)

    def parameter(cls, name, value, y):
        e = edit.create_material_expression(mat, cls, -500, y)
        e.set_editor_property('parameter_name', name)
        e.set_editor_property('default_value', value)
        return e

    color = parameter(unreal.MaterialExpressionVectorParameter, 'Tint', unreal.LinearColor(.3,.35,.4,1), 0)
    edit.connect_material_property(color, '', unreal.MaterialProperty.MP_BASE_COLOR)
    for name, default, prop, y in [
        ('Roughness', .3, unreal.MaterialProperty.MP_ROUGHNESS, 200),
        ('Metallic', .15, unreal.MaterialProperty.MP_METALLIC, 350),
        ('Opacity', .22, unreal.MaterialProperty.MP_OPACITY, 500)]:
        e = parameter(unreal.MaterialExpressionScalarParameter, name, default, y)
        if name != 'Opacity' or glass:
            edit.connect_material_property(e, '', prop)
    emissive = parameter(unreal.MaterialExpressionVectorParameter, 'Emission', unreal.LinearColor(0,0,0,1), 650)
    glow = parameter(unreal.MaterialExpressionScalarParameter, 'Glow', 1, 800)
    product = edit.create_material_expression(mat, unreal.MaterialExpressionMultiply, -150, 650)
    edit.connect_material_expressions(emissive, '', product, 'A')
    edit.connect_material_expressions(glow, '', product, 'B')
    edit.connect_material_property(product, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.recompile_material(mat)
    assets.save_loaded_asset(mat)
    return mat


opaque, glass = master(), master(True)
materials = {}
for m in manifest['materials']:
    pbr = m.get('pbrMetallicRoughness', {})
    name = m['name']
    path = BASE + '/Materials/MI_' + name
    mi = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        'MI_' + name, BASE + '/Materials', unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    transparent = m.get('alphaMode') == 'BLEND'
    edit.set_material_instance_parent(mi, glass if transparent else opaque)
    edit.set_material_instance_vector_parameter_value(mi, 'Tint', unreal.LinearColor(*pbr.get('baseColorFactor', [1,1,1,1])))
    edit.set_material_instance_vector_parameter_value(mi, 'Emission', unreal.LinearColor(*m.get('emissiveFactor', [0,0,0]), 1))
    for key, value in [('Metallic', pbr.get('metallicFactor', 1)),
                       ('Roughness', pbr.get('roughnessFactor', 1)),
                       ('Opacity', .18 if transparent else 1), ('Glow', 1)]:
        edit.set_material_instance_scalar_parameter_value(mi, key, value)
    assets.save_loaded_asset(mi)
    materials[name] = mi

report = []
for part in manifest['parts']:
    name = 'SM_' + part['name']
    target = BASE + '/' + name
    if assets.does_asset_exist(target):
        mesh = assets.load_asset(target)
    else:
        task = unreal.AssetImportTask()
        for key, value in [('filename', str(ART / part['file'])),
                           ('destination_path', BASE + '/Imports/' + name),
                           ('automated', True), ('save', True), ('async_', False)]:
            task.set_editor_property(key, value)
        tools.import_asset_tasks([task])
        meshes = [obj for obj in task.get_objects() if isinstance(obj, unreal.StaticMesh)]
        if len(meshes) != 1:
            raise RuntimeError('Expected one mesh for ' + name + ': ' + str(meshes))
        mesh = meshes[0]
        if not assets.rename_loaded_asset(mesh, target):
            raise RuntimeError('Failed to rename ' + name)
    slots = []
    for i, slot in enumerate(mesh.get_editor_property('static_materials')):
        label = str(slot.get_editor_property('imported_material_slot_name'))
        if label not in materials:
            raise RuntimeError('Unknown slot ' + label)
        mesh.set_material(i, materials[label])
        slots.append(label)
    assets.save_loaded_asset(mesh)
    bounds = mesh.get_bounding_box()
    lo, hi = bounds.min, bounds.max
    dimensions = [hi.x-lo.x, hi.y-lo.y, hi.z-lo.z]
    if part['name'] == 'Body':
        # Body excludes the tires; the complete vehicle is about 144 cm tall.
        assert 475 < dimensions[0] < 500 and 120 < dimensions[2] < 135, dimensions
    else:
        assert 65 < dimensions[0] < 69 and 26 < dimensions[1] < 31 and 65 < dimensions[2] < 69, dimensions
        assert abs((hi.x+lo.x)/2) < .05 and abs((hi.z+lo.z)/2) < .05
    report.append(dict(part, asset=target, dimensions_cm=dimensions, materials=slots))

assets.save_directory(BASE, only_if_is_dirty=True, recursive=True)
(ROOT / 'Saved/QA').mkdir(parents=True, exist_ok=True)
(ROOT / 'Saved/QA/vehicle-import.json').write_text(json.dumps(report, indent=2), encoding='utf8')
unreal.log('NB_VEHICLE_IMPORT_OK meshes=5 textures=0 triangles=' + str(manifest['total_triangles']))
