# SPDX-License-Identifier: GPL-3.0-or-later
"""Package the built targets with their corresponding source and notices."""
import argparse
from hashlib import sha256
from pathlib import Path
import tarfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "downloads"
PREFIX = "Overglint-1.0.0"
COMMON = {"COPYING": ROOT / "COPYING", "THIRD-PARTY-NOTICES.txt": ROOT / "THIRD-PARTY-NOTICES.txt"}


def archive(name, files):
    target = OUT / f"{PREFIX}-{name}"
    temporary = target.with_suffix(".tmp")
    if target.suffix == ".zip":
        with zipfile.ZipFile(temporary, "w", zipfile.ZIP_DEFLATED) as dest:
            for path, source in sorted(files.items()):
                dest.write(source, path)
    else:
        with tarfile.open(temporary, "w:gz") as dest:
            for path, source in sorted(files.items()):
                dest.add(source, arcname=path)
    temporary.replace(target)
    return target


def bundle(folder):
    if not folder.is_dir():
        raise FileNotFoundError(folder)
    return {f.relative_to(folder.parent).as_posix(): f for f in folder.rglob("*") if f.is_file()}


def source_package():
    inventory = ("COPYING", "THIRD-PARTY-NOTICES.txt", ".gitignore", ".github/workflows", "README.md", "Makefile",
                 "overglint.c", "desktop", "dpf", "include", "jsfx", "metadata", "modgui", "tests", "tools", "ui")
    files = {}
    for entry in inventory:
        path = ROOT / entry
        for f in (path.rglob("*") if path.is_dir() else [path]):
            if f.is_file() and "__pycache__" not in f.parts:
                files["Overglint/" + f.relative_to(ROOT).as_posix()] = f
    OUT.mkdir(exist_ok=True)
    return archive("source.zip", files)


def package(zig):
    metadata = {**COMMON, "README.md": ROOT / "README.md", "corresponding-source.zip": source_package()}
    if zig is None:
        for fmt, suffix in (("AU", "component"), ("VST3", "vst3")):
            folder = ROOT / "build/macos" / f"Overglint.{suffix}"
            if not (folder / "Contents/MacOS/Overglint").is_file():
                raise FileNotFoundError(folder)
            archive(f"macOS-{fmt}.zip", {**bundle(folder), **metadata})
        return

    native = {"Linux-x86_64-LV2.tar.gz": "build/linux/Overglint.lv2",
              "Linux-x86_64-VST3.tar.gz": "build/desktop/bin/Overglint.vst3",
              "Dwarf-LV2.tar.gz": "build/dwarf/Overglint.lv2"}
    for name, folder in native.items():
        archive(name, {**bundle(ROOT / folder), **metadata})

    runtimes = {"Zig.txt": "LICENSE", "mingw-w64.txt": "lib/libc/mingw/COPYING",
                "libc++.txt": "lib/libcxx/LICENSE.TXT", "libc++abi.txt": "lib/libcxxabi/LICENSE.TXT",
                "libunwind.txt": "lib/libunwind/LICENSE.TXT"}
    notices = {"licenses/" + n: zig / p for n,p in runtimes.items()}
    archive("Windows-x64-VST3.zip", {**metadata, **notices, **bundle(ROOT / "build/windows/Overglint.vst3")})
    archive("JSFX.zip", {**COMMON, "README.md": ROOT / "README.md",
                         "Overglint/Overglint.jsfx": ROOT / "jsfx/Overglint.jsfx",
                         "Overglint/panel.png": ROOT / "jsfx/panel.png",
                         "source/ui/art.py": ROOT / "ui/art.py"})


def package_lv2():
    """Only distribute the two native LV2 bundles and their build inputs."""
    files = {}
    for entry in ("COPYING", "THIRD-PARTY-NOTICES.txt", "README.md", "Makefile", "overglint.c",
                  "include", "metadata", "modgui", "ui", "docs", "tests/dsp.py",
                  "tests/lv2_compare.c", "tools/package.py"):
        path = ROOT / entry
        for f in (path.rglob("*") if path.is_dir() else [path]):
            if f.is_file() and "__pycache__" not in f.parts:
                files["Overglint/" + f.relative_to(ROOT).as_posix()] = f
    OUT.mkdir(exist_ok=True)
    source = archive("LV2-source.zip", files)
    metadata = {**COMMON, "README.md": ROOT / "README.md", "corresponding-source.zip": source}
    for target, folder in (("Linux-x86_64", "linux"), ("Dwarf", "dwarf")):
        path = ROOT / "build" / folder / "Overglint.lv2"
        if not (path / "overglint.so").is_file() or (path / "editor.so").exists() != (folder == "linux"):
            raise ValueError(f"Unexpected LV2 bundle in {path}")
        archive(f"{target}-LV2.tar.gz", {**bundle(path), **metadata})


def checksums():
    packages = [p for p in OUT.glob("Overglint-*") if p.name.endswith((".zip", ".tar.gz"))]
    checks = "".join(f"{sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in sorted(packages))
    (OUT / "SHA256SUMS").write_text(checks, encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    target = parser.add_mutually_exclusive_group(required=True)
    target.add_argument("--zig-root", type=Path, help="Zig distribution used for Windows")
    target.add_argument("--lv2", action="store_true", help="Package Linux and MOD LV2 only")
    target.add_argument("--macos", action="store_true", help="Package only the macOS bundles and source")
    args = parser.parse_args()
    if args.lv2:
        PREFIX = "Overglint-1.1.1"
        package_lv2()
    else:
        package(None if args.macos else args.zig_root.resolve())
    checksums()
