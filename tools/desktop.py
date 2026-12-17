# SPDX-License-Identifier: GPL-3.0-or-later
"""Package the native build, including the actual DPF and Pugl sources."""
import hashlib
from pathlib import Path
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build/native"
OUT = ROOT / "build/packages"
VERSION = "1.2.0"
PREFIX = f"Overglint-{VERSION}"


def inventory(base, entries):
    for entry in entries:
        path = base / entry
        if not path.exists():
            raise FileNotFoundError(path)
        for f in sorted(path.rglob("*")) if path.is_dir() else [path]:
            rel = f.relative_to(base)
            if f.is_file() and not {".git", "__pycache__", ".DS_Store", "overglint-panel.html"}.intersection(rel.parts):
                yield rel.as_posix(), f


def archive(name, files):
    dest = OUT / f"{PREFIX}-{name}.zip"
    with zipfile.ZipFile(dest.with_suffix(".tmp"), "w", zipfile.ZIP_DEFLATED) as z:
        for path, f in sorted(files.items()):
            z.write(f, path)
    dest.with_suffix(".tmp").replace(dest)
    return dest


def package():
    OUT.mkdir(exist_ok=True, parents=True)
    dpf = Path((BUILD / "dpf-path.txt").read_text().strip()).resolve()
    project = ("COPYING", "THIRD-PARTY-NOTICES.txt", ".gitignore", ".github/workflows", "README.md",
               "Makefile", "overglint.c", "desktop", "docs", "mod-plugin-builder", "include", "jsfx", "metadata", "modgui", "tests", "tools", "ui")
    vendor = ("CMakeLists.txt", "LICENSE", "LICENSING.md", "dgl", "distrho", "cmake", "utils")
    files = {"Overglint/"+n: f for n, f in inventory(ROOT, project)}
    files.update({"Overglint/dpf/"+n: f for n, f in inventory(dpf, vendor)})
    source = archive("source", files)
    metadata = {name: ROOT/name for name in ("COPYING", "README.md", "THIRD-PARTY-NOTICES.txt")}
    metadata.update({"corresponding-source.zip": source,
                     "licenses/DPF.txt": dpf/"LICENSE",
                     "licenses/Pugl.txt": dpf/"dgl/src/pugl-upstream/COPYING",
                     "licenses/DejaVuSans.txt": dpf/"dgl/src/resources/LICENSE-DejaVuSans.ttf.txt",
                     "licenses/NanoVG.txt": dpf/"dgl/src/nanovg/LICENSE.txt"})
    system = {"linux": "Linux-x86_64", "win32": "Windows-x64", "darwin": "macOS"}[sys.platform]
    outputs = [source]
    formats = {"VST3": "vst3"}
    if sys.platform == "darwin":
        formats["AU"] = "component"
    for fmt, ext in formats.items():
        bundle = f"Overglint.{ext}"
        contents = dict(inventory(BUILD/"bin", [bundle]))
        if not any("/Contents/" in name and f.name.startswith("Overglint") for name, f in contents.items()):
            raise RuntimeError(f"No executable in {bundle}")
        outputs.append(archive(f"{system}-{fmt}", {**contents, **metadata}))
    sums = "".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in outputs)
    (OUT / f"{system}.sha256").write_text(sums, encoding="utf-8")
    print(sums)


if __name__ == "__main__":
    package()
