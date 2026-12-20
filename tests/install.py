# SPDX-License-Identifier: GPL-3.0-or-later
"""Install only the ZIP contents into a clean test host, then exercise the plug-ins."""
import hashlib
import os
import re
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/packages"
SYSTEM = {"linux": "Linux-x86_64", "win32": "Windows-x64", "darwin": "macOS"}[sys.platform]
HOSTED = os.environ.get("RUNNER_ENVIRONMENT") == "github-hosted"


def run(*args, **kwargs):
    print(*args, flush=True)
    subprocess.run(args, cwd=ROOT, timeout=100, check=True, **kwargs)


def check_editor(path):
    result = subprocess.run([sys.executable, "tests/editor.py", path], timeout=35, cwd=ROOT,
                            env={**os.environ, "OVERGLINT_TRACE_EDITOR": "1"},
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
    print(result.stdout, flush=True)
    result.check_returncode()
    match = re.search(r"Overglint frame (\d+)x(\d+) (\w+) (\w+) (\w+) (\w+)", result.stdout)
    if not match or int(match[1]) < 600 or int(match[2]) < 450:
        raise RuntimeError(f"No usable custom editor frame from {path}")
    for color, expected in zip(match.groups()[2:], ("131b20", "ffb36c", "68e0cd", "e8e8db")):
        if max(abs(x-y) for x,y in zip(bytes.fromhex(color), bytes.fromhex(expected))) > 18:
            raise RuntimeError(f"Incorrect panel color {color}, expected {expected}")
    print("PASS custom editor matrix, band switches and routing", path.name)


def install(base, package, fmt, directory):
    suffix = "component" if fmt == "AU" else "vst3"
    name = f"Overglint.{suffix}"
    target = directory / name
    if target.exists() or target.is_symlink():
        raise FileExistsError(target)
    unpack = base / fmt
    if sys.platform == "darwin":
        run("ditto", "-x", "-k", package, unpack)
    else:
        shutil.unpack_archive(package, unpack)
    for f in ("COPYING", "DISCLAIMER.txt", "THIRD-PARTY-NOTICES.txt"):
        if (unpack/f).read_bytes() != (ROOT/f).read_bytes():
            raise ValueError(f"{package}: {f} mismatch")
    if (unpack/"corresponding-source.zip").read_bytes() != (OUT/"Overglint-1.2.1-source.zip").read_bytes():
        raise ValueError("Wrong source archive")
    if sys.platform == "darwin":
        # ditto preserves executable permissions and the bundle signature.
        run("codesign", "--verify", "--strict", "--all-architectures", unpack/name)
        run("lipo", unpack/name/"Contents/MacOS/Overglint", "-verify_arch", "arm64", "x86_64")
        if fmt == "AU":
            if not HOSTED:
                raise RuntimeError("The AU registration test requires an isolated hosted runner")
            run("sudo", "-n", "/usr/bin/ditto", unpack/name, target)
            run("bash", "tests/macos.sh", target)
            return target
    directory.mkdir(exist_ok=True, parents=True)
    shutil.copytree(unpack/name, target)
    return target


def check():
    manifest = {}
    for line in (OUT/f"{SYSTEM}.sha256").read_text().splitlines():
        digest, filename = line.split()
        path = OUT / filename
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"Bad checksum for {path}")
        with zipfile.ZipFile(path) as z:
            if z.testzip():
                raise ValueError(f"Corrupt archive {path}")
        manifest[path.name] = path

    with tempfile.TemporaryDirectory() as work:
        base = Path(work)
        directory = base / "VST3-plugins"
        if HOSTED:
            if sys.platform == "darwin":
                directory = Path.home()/"Library/Audio/Plug-Ins/VST3"
            elif sys.platform == "win32":
                directory = Path(os.environ["LOCALAPPDATA"])/"Programs/Common/VST3"
            else:
                directory = Path.home()/".vst3"
        for fmt in (["VST3", "AU"] if sys.platform == "darwin" else ["VST3"]):
            if fmt == "AU":
                directory = Path("/Library/Audio/Plug-Ins/Components")
            package = manifest[f"Overglint-1.2.1-{SYSTEM}-{fmt}.zip"]
            bundle = install(base, package, fmt, directory)
            if sys.platform == "win32":
                # Pedalboard on Windows scans the module inside the VST3 bundle.
                # Independently validate discovery via the outer folder in pluginval.
                if HOSTED:
                    run(ROOT/"build/validator/pluginval.exe", "--strictness-level", "5", "--validate", bundle)
                bundle = bundle / "Contents/x86_64-win/Overglint.vst3"
            run(sys.executable, "tests/host.py", bundle)
            if HOSTED:
                check_editor(bundle)


if __name__ == "__main__":
    check()
