"""Build the editable AI asset pair and the standalone arena map inside UE."""
import unreal as u

assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
path = "/Game/MVZ/AI"
if not assets.does_asset_exist(path + "/BT_GraveWalker"):
    keys = tools.create_asset("BB_GraveWalker",path,u.BlackboardData,u.BlackboardDataFactory())
    tree = tools.create_asset("BT_GraveWalker",path,u.BehaviorTree,u.BehaviorTreeFactory())
    assert u.GraveTreeTools.build_tree(tree,keys)
    assert assets.save_loaded_asset(keys, False)
    assert assets.save_loaded_asset(tree, False)

level = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
name = "/Game/MVZ/Maps/L_Sanctuary"
assert level.new_level(name)
def put(cls, title, x=0, y=0, z=0):
    actor = actors.spawn_actor_from_class(cls, u.Vector(x,y,z), u.Rotator())
    assert actor, title
    actor.set_actor_label(title)
    return actor
put(u.MVZSanctuary, "01  |  Sanctuary")
put(u.RitualRules, "02  |  Ritual Rules",0,0,180)
put(u.PlayerStart, "03  |  Arrival",-820,0,100)
nav = put(u.NavMeshBoundsVolume, "04  |  Walkable bounds",0,0,250)
extent = nav.get_actor_bounds(False)[1]
u.log(f"MVZ original bounds {extent}")
assert extent.x > 0
nav.set_actor_scale3d(u.Vector(3500 / extent.x, 3000 / extent.y, 650 / extent.z))
actors.set_selected_level_actors([])
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
u.SystemLibrary.execute_console_command(world, "RebuildNavigation")
u.get_editor_subsystem(u.UnrealEditorSubsystem).set_level_viewport_camera_info(u.Vector(-1360,-210,235),u.Rotator(roll=0,pitch=-6,yaw=7))
assert level.save_current_level()
u.log("MVZ arena complete")
