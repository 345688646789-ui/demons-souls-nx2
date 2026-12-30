#!/usr/bin/env python3
"""Generate the private SPU blocks and install v29b hooks into locally lifted code."""
from pathlib import Path
import hashlib, subprocess, sys, tempfile

root = Path(__file__).resolve().parents[1]
lifted = root / "lifted"
source = lifted / "spu/spu_0004_at_0178ED00/spu_recomp.c"
out = lifted / "spu_fx_gen.inc"

def run(*args):
    subprocess.run([sys.executable, *map(str, args)], cwd=root, check=True)

with tempfile.TemporaryDirectory() as tmp:
    region = Path(tmp) / "fx_region.c"
    subprocess.run([sys.executable, str(root / "tools/mkregion.py"), str(source), str(region)],
                   check=True, stdout=subprocess.DEVNULL)
    run(root / "tools/spu_block_gen.py", region, out,
        "spu_fx_8bc0=8BC0:913C,8DBC=5D40:5D9C,X9780,X9734",
        "spu_fx_89f8=89F8:8B2C,X8B48", "spu_fx_e230=E230:F064", "spu_fx_e1d0=E1D0:E22C")
run(root / "tools/apply_nx2_hooks.py", lifted)
print("Generated SPU block SHA-256:", hashlib.sha256(out.read_bytes()).hexdigest())
