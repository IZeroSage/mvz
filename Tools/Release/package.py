"""Package a Mac Shipping app, a Windows build kit or a Windows Shipping game."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile
import zipfile


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OUT = ROOT / "Saved" / "Release"
NAME = "Magic VZ Zombies"


def check_file(file):
    if not file.is_file() or file.stat().st_size == 0:
        raise FileNotFoundError(file)


def publish(temporary, name):
    with zipfile.ZipFile(temporary) as archive:
        bad = archive.testzip()
        if bad:
            raise RuntimeError(f"Bad ZIP member: {bad}")
    output = OUT / f"Magic-VZ-Zombies-{name}.zip"
    temporary.replace(output)
    print(output, output.stat().st_size, "bytes")


def player_notes(folder, start):
    notes = (HERE / "Play.txt").read_text(encoding="utf-8").format(start=start)
    (folder / "README.txt").write_text(notes, encoding="utf-8-sig")


def make_kit(work):
    # Allowlist the inputs. No saved games, editor history, binaries or previews.
    command = ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard",
               "--", "Source", "Content", "Config", "MVZ.uproject", "Build-Windows.cmd",
               "Tools/Release/package.py", "Tools/Release/Play.txt"]
    paths = subprocess.check_output(command, cwd=ROOT).decode().split("\0")
    temporary = work / "kit.zip"
    with zipfile.ZipFile(temporary, "w", zipfile.ZIP_DEFLATED, compresslevel=5) as archive:
        for path in sorted(filter(None, paths)):
            file = ROOT / path
            if file.is_symlink() or not file.is_file():
                raise ValueError(path)
            if path == "Config/DefaultEngine.ini":
                text = re.sub(r"(?ms)^\[/Script/AndroidFileServerEditor\.[^\]]+\].*?(?=^\[|\Z)",
                              "", file.read_text(encoding="utf-8"))
                if "SecurityToken=" in text:
                    raise ValueError("Unexpected token in DefaultEngine.ini")
                archive.writestr("MVZ/" + path, text)
            elif path == "Build-Windows.cmd":
                archive.writestr("MVZ/" + path, file.read_text(encoding="ascii").replace("\n", "\r\n"))
            else:
                archive.write(file, "MVZ/" + path)
        notes = (HERE / "Build.txt").read_text(encoding="utf-8").replace("\n", "\r\n")
        archive.writestr("MVZ/START.txt", notes.encode("utf-8-sig"))
        for required in ("MVZ.uproject", "Build-Windows.cmd", "Tools/Release/package.py",
                         "Tools/Release/Play.txt", "Source/MVZ.Target.cs", "Source/MVZEditor.Target.cs",
                         "Content/MVZ/Maps/L_Sanctuary.umap", "Content/MVZ/Audio/SW_HorizonSequence_01.uasset"):
            archive.getinfo("MVZ/" + required)
    publish(temporary, "Windows-BUILD-KIT")


def zip_windows(stage, work):
    for path in ("MVZ.exe", "MVZ/Binaries/Win64/MVZ-Win64-Shipping.exe",
                 "Engine/Extras/Redist/en-us/vc_redist.x64.exe"):
        check_file(stage / path)
    for ext in (".pak", ".utoc", ".ucas"):
        check_file(stage / "MVZ/Content/Paks" / ("MVZ-Windows" + ext))
    player_notes(stage, "Открой MVZ.exe в основной папке игры.\n"
                 r"Если системе нужен Visual C++, установщик лежит в Engine\Extras\Redist\en-us\vc_redist.x64.exe.")
    temporary = work / "win.zip"
    with zipfile.ZipFile(temporary, "w", zipfile.ZIP_DEFLATED, compresslevel=5) as archive:
        for file in sorted(stage.rglob("*")):
            if file.is_file() and file.suffix.lower() not in (".pdb", ".map", ".log"):
                archive.write(file, NAME + "/" + file.relative_to(stage).as_posix())
    publish(temporary, "Windows-x64")


def build_windows(engine, work):
    if os.name != "nt" or not engine:
        raise SystemExit("Run Build-Windows.cmd on Windows x64 with Unreal Engine 5.8.")
    batch = engine / "Build" / "BatchFiles"
    check_file(batch / "RunUAT.bat")
    check_file(engine / "Binaries/Win64/UnrealEditor-Cmd.exe")
    # BuildCookRun compiles the Development editor target for cooking as well.
    subprocess.run(["cmd.exe", "/d", "/c", "RunUAT.bat", "BuildCookRun",
                    f"-project={ROOT / 'MVZ.uproject'}", "-noP4", "-platform=Win64",
                    "-clientconfig=Shipping", "-build", "-cook", "-map=/Game/MVZ/Maps/L_Sanctuary",
                    "-stage", "-pak", "-iostore", "-compressed", "-prereqs", "-nodebuginfo",
                    "-package", "-archive", f"-archivedirectory={work}", "-unattended",
                    "-utf8output", "-nocompileuat", "-AdditionalCookerOptions=-SkipZenStore",
                    "-WaitForUATMutex"], cwd=batch, check=True)
    zip_windows(work / "Windows", work)


def zip_mac(work):
    source = ROOT / "Saved/Shipping/Mac"
    app, = source.glob("*.app")
    folder = work / NAME
    folder.mkdir()
    copy = folder / (NAME + ".app")
    subprocess.run(["ditto", "--norsrc", "--noextattr", app, copy], check=True)
    subprocess.run(["codesign", "--verify", "--deep", "--strict", copy], check=True)
    player_notes(folder, "Открой Magic VZ Zombies.app на Mac с чипом Apple M и macOS 14 или новее.\n"
                 "У сборки локальная подпись. macOS может попросить подтвердить запуск.\n"
                 "Рекомендации Apple по безопасному открытию приложений — https://support.apple.com/ru-ru/102445")
    temporary = work / "mac.zip"
    subprocess.run(["ditto", "-c", "-k", "--norsrc", "--noextattr", "--keepParent", folder, temporary],
                   check=True)
    publish(temporary, "Mac-Apple-Silicon")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("task", choices=["kit", "windows", "mac"])
    parser.add_argument("--engine", type=Path)
    args = parser.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUT, prefix="pack-") as directory:
        work = Path(directory)
        if args.task == "kit":
            make_kit(work)
        elif args.task == "windows":
            build_windows(args.engine, work)
        else:
            zip_mac(work)
