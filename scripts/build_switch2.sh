#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
root="$PWD"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITA64="${DEVKITA64:-$DEVKITPRO/devkitA64}"
export PATH="$DEVKITA64/bin:$DEVKITPRO/tools/bin:$PATH"
jobs="${JOBS:-$(getconf _NPROCESSORS_ONLN)}"
toolchain="$DEVKITPRO/libounce/cmake/Switch2.cmake"
flags="-mcpu=cortex-a78c+crypto -mtp=soft -ftls-model=local-exec -ffunction-sections -fdata-sections -D__SWITCH__ -D__SWITCH2__"

cmake -S deps/glslang -B build/glslang -G Ninja   -DCMAKE_TOOLCHAIN_FILE="$toolchain" -DCMAKE_BUILD_TYPE=Release   -DCMAKE_C_FLAGS="$flags" -DCMAKE_CXX_FLAGS="$flags"   -DENABLE_HLSL=ON -DENABLE_OPT=OFF -DBUILD_SHARED_LIBS=OFF   -DENABLE_GLSLANG_BINARIES=OFF -DENABLE_SPVREMAP=OFF
cmake --build build/glslang --parallel "$jobs"
mkdir -p glslang-hlsl-libs
for name in glslang SPIRV MachineIndependent GenericCodeGen OGLCompiler; do
  lib="$(find build/glslang -type f -name "lib$name.a" | head -n 1)"
  if [[ -z "$lib" ]]; then echo "Missing lib$name.a" >&2; exit 1; fi
  cp "$lib" glslang-hlsl-libs/
done

cmake -S platform -B build/nx2 -G Ninja   -DCMAKE_TOOLCHAIN_FILE="$toolchain" -DCMAKE_BUILD_TYPE=Release   -DCMAKE_C_FLAGS="$flags" -DCMAKE_CXX_FLAGS="$flags"
cmake --build build/nx2 --parallel "$jobs"

mkdir -p out
nacptool --create "Demon's Souls NX2 (Alpha)" "Port made by CATLANTERN with Grok Bot" "0.1.0-nx2-v29b" out/demons_souls_nx2.nacp
args=(--nacp=out/demons_souls_nx2.nacp)
if [[ -n "${NRO_ICON:-}" ]]; then
  args+=(--icon="$NRO_ICON")
fi
# No RomFS is packaged. The player supplies their own decrypted EBOOT.elf on the SD card.
elf2nro build/nx2/demons_souls_nx2.elf out/demons_souls_nx2_v29b_alpha.nro "${args[@]}"
echo "Built $root/out/demons_souls_nx2_v29b_alpha.nro"
