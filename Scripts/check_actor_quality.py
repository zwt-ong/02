import unreal
for name in ('Idle','Hold','Walk','WalkHold'):
    clip=unreal.load_asset('/Game/Actors/Animations/A_'+name)
    for bone in ('Hand_R','ArmUpper_R','LegUpper_L','Foot_L'):
        for frame in (0,8):
            try:
                t=unreal.AnimationBlueprintLibrary.get_bone_pose_for_frame(clip,bone,frame,False)
                unreal.log('NB_POSE '+str((name,bone,frame,t)))
            except Exception as e:unreal.log('NB_POSE_ERROR '+str(e))
