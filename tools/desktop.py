# SPDX-License-Identifier: GPL-3.0-or-later
"""Package the native build, including the actual DPF and Pugl sources."""
import hashlib
from pathlib import Path
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build/native"
OUT = ROOT / "build/packages"
VERSION = "1.2.1"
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


def package(system, formats):
    dpf = Path((BUILD / "dpf-path.txt").read_text().strip()).resolve()
    project = ("COPYING", "DISCLAIMER.txt", "THIRD-PARTY-NOTICES.txt", ".gitignore", ".github/workflows", "README.md",
               "Makefile", "overglint.c", "desktop", "docs", "mod-plugin-builder", "include", "jsfx", "metadata", "modgui", "tests", "tools", "ui")
    vendor = ("CMakeLists.txt", "LICENSE", "LICENSING.md", "dgl", "distrho", "cmake", "utils")
    files = {"Overglint/"+n: f for n, f in inventory(ROOT, project)}
    files.update({"Overglint/dpf/"+n: f for n, f in inventory(dpf, vendor)})
    source = archive("source", files)
    metadata = {name: ROOT/name for name in ("COPYING", "DISCLAIMER.txt", "README.md", "THIRD-PARTY-NOTICES.txt")}
    metadata.update({"corresponding-source.zip": source,
                     "licenses/DPF.txt": dpf/"LICENSE",
                     "licenses/Pugl.txt": dpf/"dgl/src/pugl-upstream/COPYING",
                     "licenses/DejaVuSans.txt": dpf/"dgl/src/resources/LICENSE-DejaVuSans.ttf.txt",
                     "licenses/NanoVG.txt": dpf/"dgl/src/nanovg/LICENSE.txt"})
    outputs = [source]
    for fmt, ext in formats.items():
        bundle = f"Overglint.{ext}"
        contents = dict(inventory(BUILD/"bin", [bundle]))
        if not any("/Contents/" in name and f.name.startswith("Overglint") for name, f in contents.items()):
            raise RuntimeError(f"No executable in {bundle}")
        outputs.append(archive(f"{system}-{fmt}", {**contents, **metadata}))
    return outputs


def from_downloads(system, formats):
    """Reuse the release binaries and the source built on this platform."""
    downloads = ROOT / "downloads"
    sums = {name: digest for digest, name in
            (line.split() for line in (downloads / "SHA256SUMS").read_text().splitlines())}
    outputs = []
    source = OUT / f"{PREFIX}-source.zip"
    for fmt in formats:
        bundle = OUT / f"{PREFIX}-{system}-{fmt}.zip"
        data = (downloads / bundle.name).read_bytes()
        if hashlib.sha256(data).hexdigest() != sums[bundle.name]:
            raise ValueError(f"{bundle.name} does not match the release checksums")
        bundle.write_bytes(data)
        with zipfile.ZipFile(bundle) as z:
            embedded = z.read("corresponding-source.zip")
        if outputs and embedded != source.read_bytes():
            raise ValueError("The VST3 and AU sources differ")
        source.write_bytes(embedded)
        outputs.append(bundle)
    return [source, *outputs]


if __name__ == "__main__":
    OUT.mkdir(exist_ok=True, parents=True)
    system = {"linux": "Linux-x86_64", "win32": "Windows-x64", "darwin": "macOS"}[sys.platform]
    formats = {"VST3": "vst3"}
    if sys.platform == "darwin":
        formats["AU"] = "component"
    if sys.argv[1:] == ["--from-downloads"]:
        outputs = from_downloads(system, formats)
    elif len(sys.argv) == 1:
        outputs = package(system, formats)
    else:
        raise SystemExit("Usage: python tools/desktop.py [--from-downloads]")
    sums = "".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in outputs)
    (OUT / f"{system}.sha256").write_text(sums, encoding="utf-8")
    print(sums)
