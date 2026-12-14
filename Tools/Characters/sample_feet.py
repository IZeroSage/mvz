"""Measure foot contacts and the travel speed needed for an in-place gait."""
from statistics import median
import unreal as ue

for actor, scale, clips in (
        ("Hero", 0.105, ("Walking", "WalkBack", "WalkLeft", "WalkRight", "Running", "RunBack", "RunLeft", "RunRight")),
        ("Zombie", 0.95, ("Walk", "Running"))):
    root = "/Game/MVZ/Characters/" + actor + "/"
    for clip in clips:
        seq = ue.load_asset(root + f"SK_{actor}_Anim_{actor}_{clip}")
        samples = 80 if clip == "Walk" else 40
        feet = {bone: [] for bone in ("RightFoot", "LeftFoot", "RightToeBase", "LeftToeBase")}
        dt = seq.get_play_length() / samples
        for i in range(samples):
            pose = ue.AnimPoseExtensions.get_anim_pose_at_time(seq, dt * i, ue.AnimPoseEvaluationOptions())
            for bone in feet:
                p = ue.AnimPoseExtensions.get_bone_pose(pose, bone, ue.AnimPoseSpaces.WORLD).translation
                feet[bone].append((p.y * scale, -p.x * scale, p.z * scale))
        planted = []
        for bone, points in feet.items():
            ue.log(f"MVZ FEET {actor} {clip} {bone} {[round(p[2]) for p in points]}")
            if bone.endswith("ToeBase"):
                for p, q in zip(points, points[1:]):
                    if max(p[2], q[2]) < 4:
                        planted.append([(p[k] - q[k]) / dt for k in (0,1)])
        ue.log(f"MVZ STRIDE {actor} {clip} speed forward / right = {[round(median(v)) for v in zip(*planted)]}")
