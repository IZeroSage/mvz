"""Read back the baked assets in a fresh UE process. Raises on any missing dependency."""
import unreal as ue

assets = ue.EditorAssetLibrary
for actor, clips, notify_total, hand_clip in (
        ("Hero", 18, 18, "SpellCast"), ("Zombie", 12, 6, "HitRight")):
    directory = "/Game/MVZ/Characters/" + actor + "/"
    mesh = assets.load_asset(directory + "SK_" + actor)
    skeleton = assets.load_asset(directory + "SK_" + actor + "_Skeleton")
    assert mesh.get_editor_property("skeleton") == skeleton
    graph = assets.load_asset(directory + "ABP_" + actor)
    assert graph.generated_class() == ue.load_class(None, directory + f"ABP_{actor}.ABP_{actor}_C")
    assert isinstance(ue.get_default_object(graph.generated_class()), ue.MVZAnimInstance)

    material = mesh.get_editor_property("materials")[0].get_editor_property("material_interface")
    for prop in (ue.MaterialProperty.MP_BASE_COLOR, ue.MaterialProperty.MP_NORMAL):
        sampler = ue.MaterialEditingLibrary.get_material_property_input_node(material, prop)
        assert sampler and sampler.get_editor_property("texture"), (actor, prop)

    sequences = [assets.load_asset(path) for path in assets.list_assets(directory) if "_Anim_" in path]
    assert len(sequences) == clips
    count = 0
    for sequence in sequences:
        assert sequence.get_editor_property("skeleton") == skeleton
        assert sequence.get_play_length() > .5
        events = ue.AnimationLibrary.get_animation_notify_events(sequence)
        count += len(events)
        if sequence.get_name().endswith(hand_clip):
            time = sequence.get_play_length() * .425
            pose = ue.AnimPoseExtensions.get_anim_pose_at_time(sequence, time, ue.AnimPoseEvaluationOptions())
            hand = ue.AnimPoseExtensions.get_bone_pose(pose, "RightHand", ue.AnimPoseSpaces.WORLD).translation
            reach = hand.y * (.105 if actor == "Hero" else .95)
            assert 95 < reach < 108, (actor, reach)
    assert count == notify_total, (actor, count)
    ue.log(f"MVZ VERIFIED {actor}: {clips} clips, {count} notifies, material inputs, hand pose, animation class.")
