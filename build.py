"""Build a private native copy using local game files. No game assets are fetched."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parent
INPUTS = ROOT / "inputs"
LOCAL = ROOT / ".local"
BUILD = ROOT / "build"
CACHE = LOCAL / "paths.json"
SOURCE = LOCAL / "source.json"
MODERN = {
    "apk": "e5934db136afb9470b659d531d031fd5714afe6b1eece2c78fb2cafd48d85587",
    "obb": "3441d149aeae8c92c06b8d6d048586f709387f6c65e52b70366f96562f73ad89",
}
HASHES = {
    "apk": "238ad8d39fd3beb6fa72a547667b0aa8af01d9d12fed938fb2c724d5045fc0b4",
    "obb": "c849c0673264362f362cf0205931a5c8954c65519040a8e3631a86823dc185b0",
    "zip": "692d45070852a35c1fa42726aa3c9de528e44eec925d37d99b1074256b99a229",
}
DECODER = "vgmstream-cli.exe"
RELEASE = "https://github.com/vgmstream/vgmstream/releases/tag/r2168"


def validate(path, kind):
    if not path.is_file():
        raise ValueError(f"Missing {kind.upper()} file at {path}")
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        while chunk := stream.read(1024 * 1024):
            digest.update(chunk)
    if kind in MODERN:
        if digest.hexdigest() == MODERN[kind]:
            release = "13.6.3"
        elif digest.hexdigest() == HASHES[kind]:
            release = "1.6.2"
        else:
            raise ValueError(f"{path.name} does not match the supported North America 13.6.3 or 1.6.2 {kind.upper()}. Received SHA-256 {digest.hexdigest()}.")
        print(f"Verified {path.name} ({release})", flush=True)
        return release
    if digest.hexdigest() != HASHES[kind]:
        version = "vgmstream r2168 for Windows x64"
        raise ValueError(f"{path.name} does not match {version}.\nExpected SHA-256 {HASHES[kind]}\nReceived SHA-256 {digest.hexdigest()}\nUse --{kind if kind != 'zip' else 'decoder'} to select another file.")
    print(f"Verified {path.name}", flush=True)


def write_local(path, value):
    LOCAL.mkdir(exist_ok=True)
    pending = path.with_suffix(f".{os.getpid()}.tmp")
    pending.write_text(json.dumps(value, indent=2), encoding="utf-8")
    pending.replace(path)


def choose(label, patterns, batch):
    if batch:
        raise ValueError(f"Missing {label}. Supply a path or put a matching file in inputs.")
    print("Choose " + label, flush=True)
    try:
        import tkinter as tk
        from tkinter import filedialog
    except ImportError:
        return Path(input("Full path > ").strip().strip('"'))
    root = tk.Tk()
    root.withdraw()
    try:
        name = filedialog.askopenfilename(parent=root, title=label, filetypes=[(label, patterns)])
    finally:
        root.destroy()
    if not name:
        raise ValueError("Selection cancelled.")
    return Path(name)


def select(args, saved, key, label, patterns):
    given = getattr(args, key)
    if given:
        return given.expanduser().resolve()
    if not args.reselect and key in saved and Path(saved[key]).is_file():
        return Path(saved[key])
    matches = [p for glob in patterns for p in INPUTS.glob(glob) if p.is_file()]
    if len(matches) == 1:
        return matches[0].resolve()
    if key == "decoder" and not args.reselect and not matches:
        exe = shutil.which(DECODER)
        if exe:
            return Path(exe).resolve()
    return choose(label, patterns, args.non_interactive).resolve()


def fetch_decoder():
    target = LOCAL / "vgmstream-win64.zip"
    if not target.is_file():
        print("Downloading the vgmstream r2168 decoder from GitHub", flush=True)
        LOCAL.mkdir(exist_ok=True)
        temporary = target.with_suffix(".part")
        url = RELEASE.replace("/tag/", "/download/") + "/vgmstream-win64.zip"
        with urllib.request.urlopen(url, timeout=60) as response, temporary.open("wb") as output:
            shutil.copyfileobj(response, output)
        validate(temporary, "zip")
        temporary.replace(target)
    return target


def decoder_path(path):
    if path.suffix.lower() == ".zip":
        validate(path, "zip")
        folder = LOCAL / "vgmstream-r2168"
        with zipfile.ZipFile(path) as archive:
            archive.extractall(folder)
        path = folder / DECODER
    if path.name.lower() != DECODER or not path.is_file():
        raise ValueError("Select the Windows x64 ZIP from " + RELEASE + " or its extracted " + DECODER)
    return path


def run(*cmd):
    subprocess.run(list(map(str, cmd)), check=True, cwd=ROOT)


def interpreter(system):
    if system:
        run(sys.executable, "-c", "import PIL.Image, numpy")
        return Path(sys.executable)
    env = LOCAL / "venv"
    python = env / "Scripts" / "python.exe"
    if not python.exists():
        run(sys.executable, "-m", "venv", env)
    run(python, "-m", "pip", "install", "--disable-pip-version-check", "--only-binary=:all:",
        "-r", ROOT / "requirements.txt")
    return python


def soundtrack(python, obb, decoder, folder):
    if (not (folder / "Track index.csv").is_file() or not (folder / "Soundtrack.m3u8").is_file()
            or len(list(folder.rglob("*.wav"))) != 79):
        print("Exporting the local soundtrack", flush=True)
        run(python, "-B", ROOT / "source" / "export_score.py", obb, decoder, folder)


def prepare_campaign(cmake, python, decoder):
    if not CACHE.is_file():
        return ""
    paths = json.loads(CACHE.read_text(encoding="utf-8"))
    apk, obb = (Path(paths.get(k, "")) for k in ("apk", "obb"))
    if not (apk.is_file() and obb.is_file()):
        if (ROOT / "build-13.6.3" / "Release" / "campaign.local").exists():
            raise ValueError("The remembered campaign files moved. Reselect the 1.6.2 pair before rebuilding to keep the campaign and soundtrack.")
        print("The earlier campaign files were not found. Building the standalone 13.6.3 battles.", flush=True)
        return ""
    if validate(apk,"apk") != "1.6.2" or validate(obb,"obb") != "1.6.2":
        raise ValueError("Expected the original campaign pair in the 1.6.2 slot")
    print("Restoring the Windows campaign, profiles and soundtrack", flush=True)
    run(cmake, "-S", ROOT / "source", "-B", BUILD, "-DPVZ_MODERN=OFF", "-G", "Visual Studio 17 2022", "-A", "x64",
        "-DPVZ_APK=" + apk.as_posix(), "-DPVZ_OBB=" + obb.as_posix(),
        "-DVGMSTREAM_CLI=" + decoder.as_posix(), "-DPython3_EXECUTABLE=" + python.as_posix())
    run(cmake, "--build", BUILD, "--config", "Release", "--target", "port_images", "--parallel", "1")
    soundtrack(python, obb, decoder, BUILD / "Release" / "Soundtrack")
    return BUILD.as_posix()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("apk", "obb", "decoder"):
        parser.add_argument("--" + key, type=Path)
    parser.add_argument("--reselect", action="store_true", help="Ignore saved input paths")
    parser.add_argument("--non-interactive", action="store_true", help="Fail instead of opening pickers")
    parser.add_argument("--check", action="store_true", help="Verify just the game files, without writing anything")
    parser.add_argument("--index", action="store_true", help="Check 13.6.3, remember this source and index its Adventure files locally")
    parser.add_argument("--system-python", action="store_true", help="Use installed Pillow and NumPy without pip")
    parser.add_argument("--auto-decoder", action="store_true", help="Fetch a checksum-verified vgmstream release if missing")
    parser.add_argument("--test", action="store_true", help="Run the native checks for this release")
    args = parser.parse_args()
    if os.name != "nt" or sys.version_info < (3, 12) or sys.maxsize <= 2**32:
        raise ValueError("Use Windows x64 with 64-bit Python 3.12 or newer. Tested with Python 3.12.")
    saved = json.loads(CACHE.read_text(encoding="utf-8")) if CACHE.exists() and not args.reselect else {}
    if SOURCE.exists() and not args.reselect:
        saved.update(json.loads(SOURCE.read_text(encoding="utf-8")))
    apk = select(args, saved, "apk", "PvZ2 North America APK", ["*.apk"])
    version = validate(apk, "apk")
    obb = select(args, saved, "obb", "Matching North America expansion", ["*.obb"])
    if validate(obb, "obb") != version:
        raise ValueError("These files come from different releases. Match 13.6.3 with main.1072 or 1.6.2 with main.7.")
    modern = version == "13.6.3"
    if modern and args.index:
        from source.adventure_index import catalog
        index = catalog(apk, obb)
        if args.index and not args.check:
            write_local(LOCAL / "adventure-13.6.3.json", index)
            write_local(SOURCE, dict(apk=str(apk), obb=str(obb)))
            print("Selected 13.6.3. Adventure index saved in .local/adventure-13.6.3.json.")
        return
    if args.index:
        raise ValueError("Choose the 13.6.3 APK and main.1072 OBB to create the Adventure index.")
    if args.check:
        return
    cmake = shutil.which("cmake")
    if not cmake:
        raise ValueError("Install CMake 3.21 or newer and add it to PATH. Reopen this window.")
    print("Audio decoder (Windows x64) from " + RELEASE, flush=True)
    if args.auto_decoder and not args.decoder and not any(INPUTS.glob("*.zip")):
        decoder = fetch_decoder()
    else:
        decoder = select(args, saved, "decoder", "vgmstream r2168 ZIP or vgmstream-cli.exe", ["*.zip", DECODER])
    exe = decoder_path(decoder)
    LOCAL.mkdir(exist_ok=True)
    write_local(SOURCE if modern else CACHE, dict(apk=str(apk), obb=str(obb), decoder=str(decoder)))
    target = ROOT / "build-13.6.3" if modern else BUILD
    print("Preparing Python dependencies", flush=True)
    python = interpreter(args.system_python)
    banner = LOCAL / "title.png"
    if not modern and not banner.exists():
        run(python, "-B", ROOT / "source" / "launcher_banner.py", obb, banner)
    campaign = prepare_campaign(cmake, python, exe) if modern else ""
    print("Building locally. The first import can take several minutes.", flush=True)
    run(cmake, "-S", ROOT / "source", "-B", target, "-DPVZ_MODERN=" + ("ON" if modern else "OFF"), "-G", "Visual Studio 17 2022", "-A", "x64",
        "-DPVZ_APK=" + apk.as_posix(), "-DPVZ_OBB=" + obb.as_posix(),
        "-DVGMSTREAM_CLI=" + exe.as_posix(), "-DPython3_EXECUTABLE=" + python.as_posix(),
        "-DPVZ_PORT_CACHE=" + campaign, "-DBUILD_TESTING=" + ("ON" if args.test else "OFF"))
    run(cmake, "--build", target, "--config", "Release", "--parallel", "1")
    app = target / "Release" / "pvz2-windows.exe"
    if not app.is_file():
        raise ValueError(f"Expected build missing at {app}")
    if modern:
        marker = app.parent / "campaign.local"
        if campaign:
            marker.write_text("Windows campaign + 13.6.3\n", encoding="utf-8")
        else:
            marker.unlink(missing_ok=True)
        shutil.copyfile(app.parent / "content" / "title.png", banner)
        if args.test:
            run(app, "--test")
        print(f"Run {app} and keep the content folder beside it. Both are for private use.")
        return
    soundtrack(python, obb, exe, app.parent / "Soundtrack")
    if args.test:
        (BUILD / "work").mkdir(exist_ok=True)
        run(python, "-B", ROOT / "source" / "check_pirate.py", obb, BUILD / "assets",
            "--report", BUILD / "Pirate-verification.md")
        subprocess.run([str(BUILD / "Release" / "port-test.exe"), "--pirate"], cwd=BUILD, check=True)
    print(f"\nRun {app}\nKeep this private. The executable embeds data from your game files.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError, zipfile.BadZipFile) as exc:
        print(f"\nSetup stopped. {exc}", file=sys.stderr)
        sys.exit(1)
