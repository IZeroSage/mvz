"""Reconstruct the persistent arena instances after changing native layout code."""
import unreal as u
level = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
name = "/Game/MVZ/Maps/L_Sanctuary"
if u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world().get_path_name().split(".")[0] != name:
    assert level.load_level(name)
sanctuaries = [a for a in actors.get_all_level_actors() if isinstance(a,u.MVZSanctuary)]
assert len(sanctuaries) == 1
stage = sanctuaries[0]
# Touch the editable seed to rerun OnConstruction, preserving the placed actor and its overrides.
seed = stage.get_editor_property("ruin_seed")
stage.set_editor_property("ruin_seed",seed+1)
stage.set_editor_property("ruin_seed",seed)
groups = stage.get_components_by_class(u.InstancedStaticMeshComponent)
counts = {group.get_name():group.get_instance_count() for group in groups}
u.log("MVZ instances " + str(counts))
assert counts["EastWindow"] > 0 and counts["WalkableFloorAndObstacles"] > 5
actors.set_selected_level_actors([])
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
u.SystemLibrary.execute_console_command(world, "RebuildNavigation")
u.get_editor_subsystem(u.UnrealEditorSubsystem).set_level_viewport_camera_info(u.Vector(-1460,-260,250),u.Rotator(roll=0,pitch=-4,yaw=7))
assert level.save_current_level()
u.log("MVZ refresh complete")
