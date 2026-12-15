"""Build a pinned GitHub release next to the current game. Never alter a checkout."""
from pathlib import Path
import hashlib
import os
import json
import re
import subprocess
import sys
import tempfile
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parent
REPO = "DeadHaven-dev/PVZ2_WindowPort"
SHA = re.compile("[0-9a-f]{40}")


def revision(root):
    if (root / ".git").exists():
        rev = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=root, text=True).strip()
    else:
        rev = (root / "REVISION").read_text().strip()
    if not SHA.fullmatch(rev):
        raise ValueError("Missing source revision")
    return rev


def unpack(stream, folder, sha, packaged=False):
    prefix = "PVZ2_WindowPort-" + sha + "/"
    with zipfile.ZipFile(stream) as archive:
        if packaged:
            # Legacy PVZ2Launcher.zip is flat. package.py adds a single wrapper.
            roots = [p for p in ("", "pvz2-windows/") if p+"build.py" in archive.namelist()]
            if len(roots) != 1:
                raise ValueError("Unrecognized release ZIP layout")
            prefix = roots[0]
        total = 0
        for entry in archive.infolist():
            if packaged and not entry.filename.startswith(prefix):
                continue
            if not entry.filename.startswith(prefix):
                raise ValueError("Unexpected repository archive")
            name = entry.filename[len(prefix):]
            if name not in ("build.py", "requirements.txt") and not re.fullmatch(
                    r"source/(?:CMakeLists\.txt|[A-Za-z0-9_-]+\.(?:py|cpp|h))", name):
                continue
            total += entry.file_size
            if total > 32 * 1024 * 1024 or entry.file_size > 4 * 1024 * 1024:
                raise ValueError("Unexpected source size")
            path = folder / name
            path.parent.mkdir(exist_ok=True)
            with path.open("xb") as f:
                f.write(archive.read(entry))


def download(sha, key, dest):
    release_id, asset, digest = key.split("-")
    packaged = asset != "0"
    url = (f"https://api.github.com/repos/{REPO}/releases/assets/{asset}" if packaged
           else f"https://codeload.github.com/{REPO}/zip/{sha}")
    request = urllib.request.Request(url, headers={"Accept": "application/octet-stream",
                                                  "User-Agent": "pvz2-windows-launcher"})
    print("Downloading source for release " + release_id, flush=True)
    checksum = hashlib.sha256()
    limit = (2048 if packaged else 64) * 1024 * 1024
    with urllib.request.urlopen(request, timeout=60) as response, tempfile.TemporaryFile() as f:
        while chunk := response.read(1024 * 256):
            checksum.update(chunk)
            f.write(chunk)
            if f.tell() > limit:
                raise ValueError("Unexpected download size")
        if packaged and checksum.hexdigest() != digest:
            raise ValueError("Release ZIP checksum mismatch")
        unpack(f, dest, sha, packaged)
    for name in ("build.py", "requirements.txt", "source/CMakeLists.txt"):
        if not (dest / name).is_file():
            raise ValueError("Release is missing " + name)


def install(root, sha, key, version, apk, obb):
    if not SHA.fullmatch(sha) or version not in ("13.6.3", "1.6.2"):
        raise ValueError("Invalid update target")
    if not re.fullmatch(r"[1-9][0-9]*-(?:0-none|[1-9][0-9]*-[a-f0-9]{64})", key):
        raise ValueError("Invalid release identifier")
    local = root / ".local"
    versions = local / "versions"
    versions.mkdir(parents=True, exist_ok=True)
    dest = Path(tempfile.mkdtemp(prefix=sha + "-", dir=versions))
    download(sha, key, dest)
    (dest / "RELEASE").write_text(key + "-" + sha, encoding="ascii")
    modern = version == "13.6.3"
    if modern and not (dest / "source" / "modern_levels.py").is_file():
        raise ValueError("This revision cannot build 13.6.3")
    args = [sys.executable, "-B", "build.py", "--non-interactive", "--auto-decoder", "--apk", apk, "--obb", obb]
    decoder = local / "vgmstream-win64.zip"
    if decoder.exists():
        args.extend(["--decoder", decoder])
    campaign = local / "paths.json"
    if modern and campaign.is_file():
        if not (dest / "source" / "window.cpp").is_file() or "PVZ_JOINED" not in (dest / "source" / "CMakeLists.txt").read_text(encoding="utf-8"):
            raise ValueError("This update lacks the restored Windows campaign. Keeping your current game.")
        remembered = json.loads(campaign.read_text(encoding="utf-8"))
        (dest / ".local").mkdir(exist_ok=True)
        (dest / ".local" / "paths.json").write_text(json.dumps({k: remembered[k] for k in ("apk","obb")}), encoding="utf-8")
    subprocess.run(args, cwd=dest, check=True)
    release = dest / ("build-13.6.3" if modern else "build") / "Release"
    if not (release / "pvz2-windows.exe").is_file():
        raise ValueError("Updated game missing")
    if modern and not all((release / "content" / file).is_file() for file in ("art.pak", "audio.tsv", "campaign.h")):
        raise ValueError("Updated content missing")
    if modern and campaign.is_file() and not (release / "campaign.local").is_file():
        raise ValueError("The update could not restore the Windows campaign. Keeping your current game.")
    saved = local / ("source.json" if modern else "paths.json")
    pending = saved.with_suffix(".tmp")
    pending.write_text(json.dumps({"apk": str(apk), "obb": str(obb)}), encoding="utf-8")
    os.replace(pending, saved)
    # No activation until the entire build has succeeded. The old build and saves stay in place.
    active = local / ("active-" + version + ".txt")
    tmp = active.with_suffix(".tmp")
    tmp.write_text(dest.name, encoding="ascii")
    os.replace(tmp, active)
    print("Installed " + sha[:8])


if __name__ == "__main__":
    try:
        install(ROOT, *sys.argv[1:])
    except (OSError, ValueError, zipfile.BadZipFile, subprocess.CalledProcessError) as exc:
        sys.exit("Update stopped. " + str(exc))
