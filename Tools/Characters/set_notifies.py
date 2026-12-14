"""Gameplay and foot-contact events. Positions are normalized to survive rate changes."""
import unreal as ue

# Fractions measured from wrist and toe positions in sample_actions.py / sample_feet.py.
events = {
    "Hero": {
        "SpellCast": {"MVZCastRelease": [.425]},
        "SpellBurst": {"MVZCastRelease": [.555]},
        "Walking": {"MVZFootstep": [.350, .850]},
        "WalkBack": {"MVZFootstep": [.250, .750]},
        "WalkLeft": {"MVZFootstep": [.275, .775]},
        "WalkRight": {"MVZFootstep": [.300, .800]},
        "Running": {"MVZFootstep": [.375, .875]},
        "RunBack": {"MVZFootstep": [.400, .900]},
        "RunLeft": {"MVZFootstep": [.350, .925]},
        "RunRight": {"MVZFootstep": [.375, .875]},
    },
    "Zombie": {
        "HitRight": {"MVZHandOpen": [.370], "MVZHandClose": [.485]},
        "Walk": {"MVZFootstep": [.100, .5625]},
        "Running": {"MVZFootstep": [.400, .900]},
    },
}

assets = ue.EditorAssetLibrary
for actor, clips in events.items():
    directory = "/Game/MVZ/Characters/" + actor + "/"
    for clip, notifies in clips.items():
        sequence = assets.load_asset(directory + f"SK_{actor}_Anim_{actor}_{clip}")
        for event, positions in notifies.items():
            if not ue.MVZAnimInstance.set_timing_events(sequence, event, positions):
                raise RuntimeError(f"Unable to add {event} to {clip}")
        if not assets.save_loaded_asset(sequence, only_if_is_dirty=False):
            raise RuntimeError(f"Unable to save {clip}")
        ue.log(f"MVZ NOTIFY {actor} {clip} {notifies}")
    skeleton = assets.load_asset(directory + f"SK_{actor}_Skeleton")
    if not assets.save_loaded_asset(skeleton, only_if_is_dirty=False):
        raise RuntimeError(f"Unable to save {actor} skeleton")
