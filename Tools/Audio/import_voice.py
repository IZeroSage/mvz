"""Reimport the continuous Japanese sequence. Preserve an existing dust effect."""
from pathlib import Path
import unreal as ue

source = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "AudioSource"
destination = "/Game/MVZ/Audio"
library = ue.EditorAssetLibrary
for name in ("SW_HorizonSequence_01", "SW_Dissolve_01"):
    path = destination + "/" + name
    wavefile = source / (name + ".wav")
    assert wavefile.is_file(), f"Missing {wavefile}"
    if "Sequence" in name or not library.does_asset_exist(path):
        task = ue.AssetImportTask()
        task.set_editor_property("filename", str(wavefile))
        task.set_editor_property("destination_path", destination)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("replace_existing_settings", True)
        task.set_editor_property("save", False)
        ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        sound = library.load_asset(path)
        assert isinstance(sound, ue.SoundWave), path
        sound.set_editor_property("looping", False)
        sound.set_editor_property("priority", 9.0 if "Sequence" in name else 1.0)
        sound.set_editor_property("compression_quality", 96)
        assert library.save_loaded_asset(sound, False), name
    sound = library.load_asset(path)
    assert isinstance(sound, ue.SoundWave) and not sound.get_editor_property("looping"), name
    if "Sequence" in name:
        assert abs(sound.get_editor_property("duration") - 13.) < .001
    ue.log(f"MVZ verified {name}")
