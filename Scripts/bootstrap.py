"""Run inside Unreal Editor, after compiling NightBlockEditor. Idempotent.
Creates one parameter material and a blank prototype map; C++ builds the scene.
"""
import unreal
from pathlib import Path

assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
tools = unreal.AssetToolsHelpers.get_asset_tools()
material_path = "/Game/Generated/M_NB"

if not assets.does_asset_exist(material_path):
    material = tools.create_asset("M_NB", "/Game/Generated", unreal.Material, unreal.MaterialFactoryNew())
    if not material:
        raise RuntimeError("Could not create M_NB")
    edit = unreal.MaterialEditingLibrary
    tint = edit.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -500, 0)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(0.2, 0.2, 0.2, 1.0))
    glow = edit.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -500, 180)
    glow.set_editor_property("parameter_name", "Glow")
    glow.set_editor_property("default_value", 0.0)
    rough = edit.create_material_expression(material, unreal.MaterialExpressionConstant, -300, 300)
    rough.set_editor_property("r", 0.42)
    multiply = edit.create_material_expression(material, unreal.MaterialExpressionMultiply, -200, 140)
    edit.connect_material_expressions(tint, "", multiply, "A")
    edit.connect_material_expressions(glow, "", multiply, "B")
    edit.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR)
    edit.connect_material_property(multiply, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    edit.recompile_material(material)
    if not assets.save_loaded_asset(material):
        raise RuntimeError("Could not save M_NB")

map_path = "/Game/Maps/Prototype"
if not assets.does_asset_exist(map_path):
    if not levels.new_level(map_path):
        raise RuntimeError("Could not create prototype level")
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    start = actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-750, 1270, 110))
    start.set_actor_label("Street Spawn")
    if not levels.save_current_level():
        raise RuntimeError("Could not save prototype level")

# Only switch to the generated map once it has actually been saved successfully.
project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
config = project / "Config" / "DefaultEngine.ini"
text = config.read_text(encoding="utf-8")
text = text.replace("EditorStartupMap=/Engine/Maps/Entry", "EditorStartupMap=/Game/Maps/Prototype")
text = text.replace("GameDefaultMap=/Engine/Maps/Entry", "GameDefaultMap=/Game/Maps/Prototype")
config.write_text(text, encoding="utf-8")
saved = project / "Saved"
saved.mkdir(exist_ok=True)
(saved / "bootstrap-success.txt").write_text("Material and map saved. Engine gameplay still requires Play validation.\n", encoding="utf-8")
unreal.log("NIGHTBLOCK_SETUP_OK")
