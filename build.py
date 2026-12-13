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
    if digest.hexdigest() != HASHES[kind]:
        version = "vgmstream r2168 for Windows x64" if kind == "zip" else "PvZ2 1.6.2 North America, expansion 7"
        raise ValueError(f"{path.name} does not match {version}.\nExpected SHA-256 {HASHES[kind]}\nReceived SHA-256 {digest.hexdigest()}\nUse --{kind if kind != 'zip' else 'decoder'} to select another file.")
    print(f"Verified {path.name}", flush=True)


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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("apk", "obb", "decoder"):
        parser.add_argument("--" + key, type=Path)
    parser.add_argument("--reselect", action="store_true", help="Ignore saved input paths")
    parser.add_argument("--non-interactive", action="store_true", help="Fail instead of opening pickers")
    parser.add_argument("--check", action="store_true", help="Verify just the game files, without writing anything")
    parser.add_argument("--system-python", action="store_true", help="Use installed Pillow and NumPy without pip")
    parser.add_argument("--auto-decoder", action="store_true", help="Fetch a checksum-verified vgmstream release if missing")
    parser.add_argument("--test", action="store_true", help="Build the test runner and check all Pirate Seas levels")
    args = parser.parse_args()
    if os.name != "nt" or sys.version_info < (3, 12) or sys.maxsize <= 2**32:
        raise ValueError("Use Windows x64 with 64-bit Python 3.12 or newer. Tested with Python 3.12.")
    saved = json.loads(CACHE.read_text(encoding="utf-8")) if CACHE.exists() and not args.reselect else {}
    apk = select(args, saved, "apk", "Original PvZ2 1.6.2 NA APK", ["*.apk"])
    validate(apk, "apk")
    obb = select(args, saved, "obb", "Original main.7.com.ea.game.pvz2_na.obb", ["*.obb"])
    validate(obb, "obb")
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
    CACHE.write_text(json.dumps(dict(apk=str(apk), obb=str(obb), decoder=str(decoder)), indent=2), encoding="utf-8")
    print("Preparing Python dependencies", flush=True)
    python = interpreter(args.system_python)
    banner = LOCAL / "title.png"
    if not banner.exists():
        run(python, "-B", ROOT / "source" / "launcher_banner.py", obb, banner)
    print("Building locally. The first import can take several minutes.", flush=True)
    run(cmake, "-S", ROOT / "source", "-B", BUILD, "-G", "Visual Studio 17 2022", "-A", "x64",
        "-DPVZ_APK=" + apk.as_posix(), "-DPVZ_OBB=" + obb.as_posix(),
        "-DVGMSTREAM_CLI=" + exe.as_posix(), "-DPython3_EXECUTABLE=" + python.as_posix(),
        "-DBUILD_TESTING=" + ("ON" if args.test else "OFF"))
    run(cmake, "--build", BUILD, "--config", "Release", "--parallel", "1")
    app = BUILD / "Release" / "pvz2-windows.exe"
    if not app.is_file():
        raise ValueError(f"Expected build missing at {app}")
    album = app.parent / "Soundtrack"
    if (not (album / "Track index.csv").is_file() or not (album / "Soundtrack.m3u8").is_file()
            or len(list(album.rglob("*.wav"))) != 79):
        print("Exporting the local soundtrack", flush=True)
        run(python, "-B", ROOT / "source" / "export_score.py", obb, exe, album)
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
