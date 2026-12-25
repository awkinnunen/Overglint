# SPDX-License-Identifier: GPL-3.0-or-later
"""Package the built targets with their corresponding source and notices."""
import argparse
from hashlib import sha256
from pathlib import Path
import tarfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "downloads"
PREFIX = "Overglint-1.2.1"
COMMON = {"DISCLAIMER.txt": ROOT / "DISCLAIMER.txt", "COPYING": ROOT / "COPYING", "THIRD-PARTY-NOTICES.txt": ROOT / "THIRD-PARTY-NOTICES.txt"}


def archive(name, files):
    target = OUT / f"{PREFIX}-{name}"
    temporary = target.with_suffix(".tmp")
    if target.suffix == ".zip":
        with zipfile.ZipFile(temporary, "w", zipfile.ZIP_DEFLATED) as dest:
            for path, source in sorted(files.items()):
                dest.write(source, path)
    else:
        # Packaging from a checkout with linked documentation must not leak
        # absolute paths or require the original checkout at install time.
        with tarfile.open(temporary, "w:gz", dereference=True) as dest:
            def portable(info):
                info.uid = info.gid = 0
                info.mode = 0o755 if info.name.endswith(".so") else 0o644
                info.uname = info.gname = ""
                info.mtime = 0
                return info
            for path, source in sorted(files.items()):
                dest.add(source, arcname=path, recursive=False, filter=portable)
    temporary.replace(target)
    return target


def bundle(folder):
    if not folder.is_dir():
        raise FileNotFoundError(folder)
    return {f.relative_to(folder.parent).as_posix(): f for f in folder.rglob("*") if f.is_file()}


def package_jsfx():
    OUT.mkdir(exist_ok=True)
    archive("JSFX.zip", {**COMMON, "README.md": ROOT / "README.md",
                         "Overglint/Overglint.jsfx": ROOT / "jsfx/Overglint.jsfx",
                         "Overglint/panel.png": ROOT / "jsfx/panel.png",
                         "source/ui/mark.png": ROOT / "ui/mark.png",
                         "source/ui/art.py": ROOT / "ui/art.py"})


def package_lv2():
    """Only distribute the two native LV2 bundles and their build inputs."""
    files = {}
    for entry in ("COPYING", "DISCLAIMER.txt", "THIRD-PARTY-NOTICES.txt", "README.md", "Makefile", "overglint.c",
                  "include", "metadata", "modgui", "ui", "docs", "mod-plugin-builder", "tests/dsp.py",
                  "tests/mod_panel.py", "jsfx",
                  "tests/lv2_compare.c", "tests/lv2_redraw.c", "tools/package.py"):
        path = ROOT / entry
        for f in (path.rglob("*") if path.is_dir() else [path]):
            if f.is_file() and "__pycache__" not in f.parts and f.name != "overglint-panel.html":
                files["Overglint/" + f.relative_to(ROOT).as_posix()] = f
    OUT.mkdir(exist_ok=True)
    source = archive("LV2-source.zip", files)
    metadata = {**COMMON, "README.md": ROOT / "README.md", "corresponding-source.zip": source}
    for target, folder in (("Linux-x86_64", "linux"), ("Dwarf", "dwarf")):
        path = ROOT / "build" / folder / "Overglint.lv2"
        if not (path / "overglint.so").is_file() or (path / "editor.so").exists() != (folder == "linux"):
            raise ValueError(f"Unexpected LV2 bundle in {path}")
        contents = bundle(path)
        if folder == "dwarf":
            # The MOD SDK expects a single top-level LV2 bundle.
            if "Overglint.lv2/modgui/panel.png" in contents:
                raise ValueError("Build the Dwarf bundle in a clean directory without desktop artwork")
            contents.update({"Overglint.lv2/" + name: f for name, f in COMMON.items()})
        else:
            contents.update(metadata)
        archive(f"{target}-LV2.tar.gz", contents)


def checksums():
    packages = [p for p in OUT.glob("Overglint-*") if p.name.endswith((".zip", ".tar.gz"))]
    checks = "".join(f"{sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in sorted(packages))
    (OUT / "SHA256SUMS").write_text(checks, encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lv2", action="store_true", help="Package Linux and MOD LV2")
    parser.add_argument("--jsfx", action="store_true", help="Package REAPER JSFX")
    args = parser.parse_args()
    if not (args.lv2 or args.jsfx):
        parser.error("Choose --lv2, --jsfx or both. Use tools/desktop.py for VST3 and AU.")
    if args.lv2:
        package_lv2()
    if args.jsfx:
        package_jsfx()
    checksums()
