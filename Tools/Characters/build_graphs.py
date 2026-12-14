"""Generate editable locomotion graphs after the editor C++ target has been built."""
import unreal as ue

tools = ue.AssetToolsHelpers.get_asset_tools()
assets = ue.EditorAssetLibrary
for name in ("Hero", "Zombie"):
    directory = "/Game/MVZ/Characters/" + name
    graph_name = "ABP_" + name
    if assets.does_asset_exist(directory + "/" + graph_name):
        ue.log(f"MVZ preserving existing {graph_name}")
        continue
    mesh = assets.load_asset(directory + "/SK_" + name)
    skeleton = mesh.get_editor_property("skeleton")
    factory = ue.AnimBlueprintFactory()
    factory.set_editor_property("parent_class", ue.MVZAnimInstance.static_class())
    factory.set_editor_property("target_skeleton", skeleton)
    factory.set_editor_property("preview_skeletal_mesh", mesh)
    bp = tools.create_asset(graph_name, directory, ue.AnimBlueprint, factory)
    if not bp or not ue.MVZAnimInstance.build_locomotion_graph(bp, name == "Zombie"):
        raise RuntimeError(f"Unable to build animation graph for {name}")
    for obj in (skeleton, bp):
        if not assets.save_loaded_asset(obj, only_if_is_dirty=False):
            raise RuntimeError(f"Unable to save {obj.get_path_name()}")
    ue.log(f"MVZ GRAPH {graph_name} {bp.generated_class().get_path_name()}")
