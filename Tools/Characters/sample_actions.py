"""Log component-space landmarks to check scale, orientation and notify windows."""
import unreal as ue

for actor, scale, clips in (
        ("Hero", 0.105, ("Idle", "Walking", "Running", "SpellCast", "SpellBurst", "Death")),
        ("Zombie", 0.95, ("Idle", "Walk", "Running", "Roar", "HitRight", "FallBack", "FallForward"))):
    root = "/Game/MVZ/Characters/" + actor + "/"
    for clip in clips:
        seq = ue.load_asset(root + f"SK_{actor}_Anim_{actor}_{clip}")
        ue.log(f"MVZ CLIP {actor} {clip} {seq.get_play_length()}")
        steps = 40 if clip in ("HitRight", "SpellCast", "SpellBurst") else 6
        for i in range(steps + 1):
            t = seq.get_play_length() * i / steps
            pose = ue.AnimPoseExtensions.get_anim_pose_at_time(seq, t, ue.AnimPoseEvaluationOptions())
            line = ""
            for bone in ("RightHand", "LeftHand", "Hips", "Head", "RightToeBase", "LeftToeBase"):
                p = ue.AnimPoseExtensions.get_bone_pose(pose, bone, ue.AnimPoseSpaces.WORLD).translation
                line += " " + ",".join(str(round(x*scale)) for x in (p.x,p.y,p.z))
            ue.log(f"MVZ POSE {i/steps:.3f} {line}")
