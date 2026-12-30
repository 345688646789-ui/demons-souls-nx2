#!/usr/bin/env python3
"""Check that tracked files contain no game dumps, generated game code or binaries."""
from pathlib import Path
import re, subprocess, sys

root = Path(__file__).resolve().parents[1]
files = [x for x in subprocess.check_output(["git", "ls-files", "-z"], cwd=root).decode().split(chr(0)) if x]
bad = []
secret = re.compile(r"gh[pousr]_[A-Za-z0-9]{20,}|github_pat_[A-Za-z0-9_]{20,}|-----BEGIN [A-Z ]*PRIVATE KEY-----")
for name in files:
    p = root / name
    parts = Path(name).parts
    lower = p.name.lower()
    data = p.read_bytes()
    reason = None
    if parts[0] in {"input", "lifted", "build", "romfs", "deps", "keys", "game", "out", "assets"}:
        reason = "private or build directory"
    elif lower.startswith("eboot") or lower in {"param.sfo", "spu_fx_gen.inc", "self_keys.txt"}:
        reason = "game or private file"
    elif p.suffix.lower() in {".elf", ".nro", ".bin", ".sfo", ".iso", ".o", ".a", ".nacp", ".jpg", ".png"}:
        reason = "binary or game file"
    elif re.match(r"(ppu_recomp_.*|spu_recomp)\.", lower):
        reason = "generated game code"
    elif chr(0).encode() in data:
        reason = "binary content"
    else:
        try:
            text = data.decode("utf-8")
            if secret.search(text):
                reason = "possible secret"
            if ("/work" + "space/") in text or ("/home/" + "box/") in text:
                reason = "local absolute path"
        except UnicodeDecodeError:
            reason = "non-text content"
    if reason:
        bad.append((name, reason))
for name, reason in bad:
    print(f"FAIL {name}: {reason}")
if bad:
    sys.exit(1)
print(f"Audit passed: {len(files)} tracked files.")
