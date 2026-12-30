# Building Demon's Souls NX2

Port made by CATLANTERN with Grok Bot

This describes the Switch 2 build of `0.1.0-nx2-v29b`. Use Linux or WSL2 with Git, CMake 3.20+,
Ninja, Python 3.10+, and the Switch 2 homebrew toolchain: devkitPro / devkitA64, libounce and
Switch 2 Vulkan portlibs (OunceVK), installed under `/opt/devkitpro`.

Keep `input/`, `lifted/`, `build/` and `out/` private. They contain your game files, generated game code or builds.

## 1. Fetch dependencies

```bash
scripts/fetch_deps.sh
```

This fetches pinned versions of demons-souls-recomp, ps3recomp and glslang and applies the patches.
The upstream runtime patch is applied first, followed by `patches/ps3recomp-nx2.patch`.

## 2. Generate game code from your own dump

```bash
mkdir -p input
cp /path/to/your/PS3_GAME/USRDIR/EBOOT.elf input/EBOOT.elf
python3 scripts/lift.py input/EBOOT.elf
```

Only the decrypted European **BLES00932 01.00** executable is supported.
The script checks its hash, generates PPU and SPU code, applies the upstream European patch,
generates the private SPU optimization blocks and installs the Switch 2 hooks.

If you already generated the game code with the pinned upstream version, copy its `port/recompiled`
and `port/spu` directories into `lifted/` and run:

```bash
python3 tools/prepare_hooks.py
```

## 3. Build and package

```bash
scripts/build_switch2.sh
# Optional icon: a 256x256 JPEG of your own
NRO_ICON=/path/to/icon.jpg scripts/build_switch2.sh
```

The output is `out/demons_souls_nx2_v29b_alpha.nro`, without RomFS.
Install it and copy your game files as described in [README.md](README.md).
CMake paths (`PS3RECOMP_DIR`, `RECOMP_DIR`, `SPU_DIR`, `PROJECT_DIR`, `GLSLANG_DIR`, `GLSLANG_INC`)
can be overridden with `-D` options when configuring `platform/` manually.

The release binary was built from the existing development tree. The portable build scripts included
here were prepared for publication; a full clean rebuild with these scripts has not been verified.

## По-русски

1. Выполните `scripts/fetch_deps.sh`, чтобы скачать закреплённые версии зависимостей и применить патчи.
2. Запустите `python3 scripts/lift.py /path/to/your/EBOOT.elf`, указав расшифрованный файл из своей копии игры.
3. Выполните `scripts/build_switch2.sh`. Готовый файл появится в `out/demons_souls_nx2_v29b_alpha.nro`.
4. Скопируйте свой расшифрованный файл в `sdmc:/switch/demons-souls/game/PS3_GAME/USRDIR/EBOOT.elf` вместе с остальными файлами игры.

Новые переносимые скрипты сборки не проверялись полной сборкой с нуля.
