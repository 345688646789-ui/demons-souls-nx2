#!/usr/bin/env python3
"""Generate private game code from your own decrypted European Demon's Souls ELF."""
from pathlib import Path
import hashlib, json, os, shutil, subprocess, sys

root = Path(__file__).resolve().parents[1]
if len(sys.argv) != 2:
    sys.exit("usage: python3 scripts/lift.py /path/to/your/EBOOT.elf")
elf = Path(sys.argv[1]).resolve()
raw = elf.read_bytes()
expected = json.loads((root / "disc-manifest.json").read_text())["files"]["EBOOT.elf"]["sha256"]
if hashlib.sha256(raw).hexdigest() != expected:
    sys.exit("Unsupported EBOOT.elf: expected decrypted European BLES00932 version 01.00.")
out = root / "lifted"
if out.exists():
    sys.exit("lifted/ already exists; move it away or choose not to regenerate it.")
up = root / "deps/demons-souls-recomp"
tools = root / "deps/ps3recomp/tools"
sys.path.insert(0, str(up / "setup"))
import region
r = region.REGIONS["EU"]
(out / "game").mkdir(parents=True)
(out / "spu_miss").mkdir()
shutil.copyfile(elf, out / "game/EBOOT.ELF")

def run(script, *args):
    subprocess.run([sys.executable, str(script), *map(str, args)], cwd=out, check=True)

run(tools / "ppu_loader.py", "game/EBOOT.ELF", "-o", "out/")
run(tools / "ppu_lifter.py", "game/EBOOT.ELF", "--functions", "out/EBOOT.functions.json",
    "--hle-stubs", "out/EBOOT.imports.json", *r["lift_args"], "--output", "recompiled/",
    "--jobs", str(os.cpu_count() or 1))
run(tools / "extract_spu_images.py", "game/EBOOT.ELF", "--output", "spu/images")
run(tools / "build_spu_workloads.py", "--images", "spu/images", "--lifted", "spu",
    "--out", "spu/spu_workloads.c", "--constructor")
for off, size, fp in r["spurs_jobs"]:
    (out / "spu_miss" / f"spujob_{fp}_{size}.bin").write_bytes(raw[off:off+size])
run(up / "tools/lift_spurs_jobs.py", root / "deps/ps3recomp", "spu_miss", "spu")
for sub in ("recompiled", "spu"):
    for p in (out / sub).rglob("*"):
        if p.is_file() and p.suffix in (".c", ".cpp", ".h"):
            b = p.read_bytes()
            if bytes([13, 10]) in b:
                p.write_bytes(b.replace(bytes([13, 10]), bytes([10])))
env = dict(os.environ, GIT_CEILING_DIRECTORIES=str(root))
subprocess.run(["git", "apply", "--whitespace=nowarn", "-p1", str(up / "patches/lifted-code-eu.patch")],
               cwd=out, check=True, env=env)
subprocess.run([sys.executable, str(root / "tools/prepare_hooks.py")], check=True)
