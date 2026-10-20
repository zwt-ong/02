import bpy
from pathlib import Path
p=Path(__file__).resolve().parents[1]/'SourceArt/Actors'
for name in ('Hold','Walk'):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(p/f'A_{name}.fbx'))
    rig=next(o for o in bpy.data.objects if o.type=='ARMATURE')
    for frame in (1,8):
        bpy.context.scene.frame_set(frame)
        for bone in ('ArmUpper_R','Hand_R','Foot_L','Head'):
            b=rig.pose.bones[bone];print('POSE',name,frame,bone,'head',list(b.matrix.translation),'rotation',list(b.rotation_quaternion),'ref',list(b.bone.matrix_local.translation))
