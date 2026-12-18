# SPDX-License-Identifier: GPL-3.0-or-later
"""Verify the tested artifacts before staging a release. Never rebuild a binary here."""
import hashlib
from pathlib import Path
import shutil
import zipfile

root = Path(__file__).resolve().parents[1]
out = root / "downloads"
prefix = "Overglint-1.2.1-"
for system in ("Linux-x86_64", "Windows-x64", "macOS"):
    folder = root / "build/release" / system
    for line in (folder / f"{system}.sha256").read_text().splitlines():
        digest, name = line.split()
        if Path(name).name != name or not name.startswith(prefix):
            raise ValueError(name)
        if hashlib.sha256((folder/name).read_bytes()).hexdigest() != digest:
            raise ValueError(f"{name} checksum mismatch")
    for fmt in (["VST3", "AU"] if system == "macOS" else ["VST3"]):
        z = folder / f"{prefix}{system}-{fmt}.zip"
        with zipfile.ZipFile(z) as package:
            if package.testzip() or package.read("corresponding-source.zip") != (folder/f"{prefix}source.zip").read_bytes():
                raise ValueError(f"Invalid source or ZIP in {z}")
        shutil.copyfile(z, out/z.name)
source = root / "build/release/Linux-x86_64" / f"{prefix}source.zip"
shutil.copyfile(source, out/source.name)
files = sorted(p for p in out.glob("Overglint-*") if p.name.endswith((".zip", ".tar.gz")))
(out/"SHA256SUMS").write_text("".join(
    f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in files))
