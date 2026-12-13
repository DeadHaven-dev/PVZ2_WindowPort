"""Build a portable launcher bundle without reading any local game inputs."""
import hashlib
import os
from pathlib import Path
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parent
OUT = ROOT / "dist"
ROOT_FILES = (".gitattributes", ".gitignore", "README.md", "Start.cmd", "Setup.cmd",
              "requirements.txt", "build.py", "package.py", "updater.py")
LAUNCHER = ("launcher/Launcher.cs", "launcher/Banner.cs", "launcher/Toolchain.cs")


def package():
    OUT.mkdir(exist_ok=True)
    csc = Path(os.environ["SystemRoot"]) / "Microsoft.NET/Framework64/v4.0.30319/csc.exe"
    staging = ROOT / ".local" / "packaging"
    staging.mkdir(parents=True, exist_ok=True)
    exe = staging / "pvz2-launcher.exe"
    subprocess.run([str(csc), "/nologo", "/optimize+", "/target:winexe", "/platform:x64",
                    "/codepage:65001", "/out:" + str(exe), "/reference:System.Windows.Forms.dll",
                    "/reference:System.Drawing.dll", "/reference:System.Web.Extensions.dll",
                    *(str(ROOT / k) for k in LAUNCHER)], cwd=ROOT, check=True)
    # Only authored source locations are eligible. Never walk the build or local cache.
    files = [ROOT / name for name in ROOT_FILES + LAUNCHER]
    files.extend(sorted(p for p in (ROOT / "source").iterdir()
                        if p.name == "CMakeLists.txt" or p.suffix in {".cpp", ".h", ".py"}))
    from updater import revision
    base = revision(ROOT)
    for variant in ("source", "launcher"):
        output = OUT / f"pvz2-windows-{variant}.zip"
        with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
            archive.writestr("pvz2-windows/REVISION", base + "\n")
            for file in files:
                if file.resolve() != file or file.name.endswith("_data.h") or file.stat().st_size > 1_000_000:
                    raise ValueError(f"Review unexpected file {file.name} before packaging")
                source = file.read_bytes()
                if b"\0" in source:
                    raise ValueError(f"Unexpected binary content in {file.name}")
                if file.suffix == ".cmd":
                    source = source.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
                archive.writestr("pvz2-windows/" + file.relative_to(ROOT).as_posix(), source)
            if variant == "launcher":
                archive.write(exe, "pvz2-windows/" + exe.name)
        with zipfile.ZipFile(output) as archive:
            if archive.testzip() is not None:
                raise ValueError(f"Corrupted archive {output.name}")
        print(output, hashlib.sha256(output.read_bytes()).hexdigest())


if __name__ == "__main__":
    package()
