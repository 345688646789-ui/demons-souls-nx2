#!/usr/bin/env python3
"""Apply the v29b Switch 2 optimization hooks to locally generated game code."""
from pathlib import Path
import hashlib, json, sys

def digest(data):
    return hashlib.sha256(data).hexdigest()

def main():
    root = Path(__file__).resolve().parents[1]
    lifted = Path(sys.argv[1]) if len(sys.argv) > 1 else root / "lifted"
    spec = json.loads((root / "tools/nx2_hook_edits.json").read_text())
    pending = {}
    for name, item in spec.items():
        p = lifted / name
        data = p.read_bytes()
        h = digest(data)
        if h == item["after"]:
            continue
        if h != item["before"]:
            sys.exit(f"{p}: unexpected contents; expected output from the pinned upstream setup. Nothing changed.")
        lines = data.decode().splitlines(keepends=True)
        for e in reversed(item["edits"]):
            i, n = e["index"], e["count"]
            if digest("".join(lines[i:i+n]).encode()) != e["removed_sha256"]:
                sys.exit(f"{p}: edit verification failed. Nothing changed.")
            lines[i:i+n] = e["insert"]
        result = "".join(lines).encode()
        if digest(result) != item["after"]:
            sys.exit(f"{p}: result verification failed. Nothing changed.")
        pending[p] = result
    for p, data in pending.items():
        p.write_bytes(data)
    print(f"Switch 2 hooks applied to {len(pending)} files.")

if __name__ == "__main__":
    main()
