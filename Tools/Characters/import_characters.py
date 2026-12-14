"""One-time FBX import for UE 5.8. Each source contains a rig, clips and PNGs."""
import os
from pathlib import Path
import shutil
import unreal as ue

source = Path(os.environ.get("MVZ_FBX", str(Path.home() / "Downloads")))
scratch = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "CharacterImport"
scratch.mkdir(parents=True, exist_ok=True)
tools = ue.AssetToolsHelpers.get_asset_tools()
assets = ue.EditorAssetLibrary
root = "/Game/MVZ/Characters"


def import_actor(actor, expected_clips):
    directory = root + "/" + actor
    # The Autodesk SDK extracts textures alongside the FBX. Keep downloads pristine.
    fbx = scratch / f"{actor}.fbx"
    creating = not assets.does_asset_exist(directory + "/SK_" + actor)
    if creating:
        shutil.copyfile(source / fbx.name, fbx)
        options = ue.FbxImportUI()
        for key, value in dict(
            automated_import_should_detect_type=False,
            import_mesh=True, import_as_skeletal=True, import_animations=True,
            mesh_type_to_import=ue.FBXImportType.FBXIT_SKELETAL_MESH,
            original_import_type=ue.FBXImportType.FBXIT_SKELETAL_MESH,
            import_textures=True, import_materials=True, create_physics_asset=False,
        ).items():
            options.set_editor_property(key, value)
        animation = options.get_editor_property("anim_sequence_import_data")
        animation.set_editor_property("snap_to_closest_frame_boundary", True)
        animation.set_editor_property("custom_sample_rate", 30)
        task = ue.AssetImportTask()
        task.filename = str(fbx)
        task.destination_path = directory
        task.destination_name = "SK_" + actor
        task.automated = True
        task.replace_existing = False
        task.save = False
        task.factory = ue.FbxFactory()
        task.options = options
        tools.import_asset_tasks([task])
        ue.log("MVZ IMPORT " + str(task.imported_object_paths))
    count = 0
    for path in assets.list_assets(directory, recursive=True):
        obj = assets.load_asset(path)
        message = f"MVZ ASSET {obj.get_class().get_name()} {path}"
        if isinstance(obj, ue.AnimSequence):
            count += 1
            message += f" duration={obj.get_play_length():.3f}"
        elif isinstance(obj, ue.SkeletalMesh):
            message += f" bounds={obj.get_bounds()} materials={obj.get_editor_property('materials')}"
        elif isinstance(obj, ue.Texture2D):
            message += f" srgb={obj.get_editor_property('srgb')}"
        ue.log(message)
        if creating and not assets.save_loaded_asset(obj, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {path}")
    if count != expected_clips:
        raise RuntimeError(f"Expected {expected_clips} clips for {actor}, got {count}")


import_actor("Hero", 18)
import_actor("Zombie", 12)

