"""Run inside Unreal 5.8 after render_audio.py. Only MVZ's generated audio is replaced."""
from pathlib import Path
import unreal as ue


folder = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "AudioSource"
destination = "/Game/MVZ/Audio"
loops = {"SW_Vigil_01", "SW_Procession_01", "SW_NightWind_01"}
tools = ue.AssetToolsHelpers.get_asset_tools()
library = ue.EditorAssetLibrary
files = sorted(p for p in folder.glob("SW_*.wav") if not p.stem.startswith(("SW_Horizon","SW_Dissolve")))
assert len(files) == 77, f"Run render_audio.py first. Found {len(files)} source files."

tasks = []
for source in files:
    task = ue.AssetImportTask()
    task.set_editor_property("filename", str(source))
    task.set_editor_property("destination_path", destination)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("replace_existing_settings", True)
    task.set_editor_property("save", False)
    tasks.append(task)
tools.import_asset_tasks(tasks)

for source in files:
    wave = library.load_asset(destination + "/" + source.stem)
    assert isinstance(wave, ue.SoundWave), f"Missing audio {source.stem}"
    wave.set_editor_property("looping", source.stem in loops)
    if source.stem in loops:
        wave.set_editor_property("virtualization_mode", ue.VirtualizationMode.PLAY_WHEN_SILENT)
        wave.set_editor_property("priority", 8.0)
    wave.set_editor_property("compression_quality", 84)
    assert library.save_loaded_asset(wave, False), source.stem
    assert wave.get_editor_property("looping") == (source.stem in loops)
ue.log(f"MVZ audio complete: {len(files)} SoundWave assets, {len(loops)} loops.")
