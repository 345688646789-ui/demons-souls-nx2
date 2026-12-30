#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
root="$PWD"

fetch() {
  local url="$1" dir="$2" commit="$3"
  if [[ -e "$dir" ]]; then
    echo "$dir already exists; refusing to overwrite it." >&2
    exit 1
  fi
  git init -q "$dir"
  git -C "$dir" remote add origin "$url"
  git -C "$dir" fetch --depth 1 origin "$commit"
  git -C "$dir" checkout -q --detach FETCH_HEAD
}

for d in deps/demons-souls-recomp deps/ps3recomp deps/glslang; do
  if [[ -e "$d" ]]; then echo "$d already exists; use a clean deps directory." >&2; exit 1; fi
done
mkdir -p deps
fetch https://github.com/timboat/demons-souls-recomp.git deps/demons-souls-recomp ba4d4fc249f3c7cb33ada00ddeb17333b3530ca4
fetch https://github.com/sp00nznet/ps3recomp.git deps/ps3recomp 4e8f3ca87a3e1d87bb83b8b7e9348fe2685cd514
fetch https://github.com/KhronosGroup/glslang.git deps/glslang f4f1d8a352ca1908943aea2ad8c54b39b4879080

git -C deps/demons-souls-recomp apply --whitespace=nowarn "$root/patches/demons-souls-recomp-trophies.patch"
git -C deps/ps3recomp apply --whitespace=nowarn "$root/deps/demons-souls-recomp/patches/ps3recomp-local.patch"
git -C deps/ps3recomp apply --whitespace=nowarn "$root/patches/ps3recomp-nx2.patch"
echo "Dependencies ready."
