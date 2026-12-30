# Demon's Souls NX2 (Alpha — Unstable FPS)

![Status](https://img.shields.io/badge/status-ALPHA%20%2F%20WIP-orange)
![FPS](https://img.shields.io/badge/FPS-unstable-red)

**Port made by CATLANTERN with Grok Bot**

> **ALPHA / WIP — FPS is unstable / FPS нестабилен.**
>
> On Nintendo Switch 2 in handheld mode, on battery and without overclocking, the port runs at roughly
> **25–36 FPS** depending on the area, dropping to about **24–27 FPS** in heavy Boletaria scenes.
> Trophy popups are disabled on Switch 2 to avoid an OunceVK device-lost crash.
> Requires your **own legal European PS3 dump: BLES00932, version 01.00**.
>
> На Nintendo Switch 2 в портативном режиме, от батареи и без разгона игра выдаёт примерно
> **25–36 FPS** в зависимости от локации; в тяжёлых сценах Болетарии — около **24–27 FPS**.
> Всплывающие уведомления о трофеях на Switch 2 отключены, чтобы избежать сбоя OunceVK (device lost).
> Нужен **собственный легальный европейский дамп PS3: BLES00932, версия 01.00**.

[Русская версия](#русский)

## English

Unofficial Nintendo Switch 2 homebrew port of *Demon's Souls* (PlayStation 3, 2009), based on
[timboat/demons-souls-recomp](https://github.com/timboat/demons-souls-recomp),
[ps3recomp](https://github.com/sp00nznet/ps3recomp) and optimizations from
[liartes/demons-souls-nx](https://github.com/liartes/demons-souls-nx).
Graphics use Vulkan through OunceVK.

Current version: **0.1.0-nx2-v29b**. Tested on one Switch 2 running **kaiHEN on firmware 23.0.1**, offline.
Compatibility with newer firmware versions has not been verified.
The public package without the embedded game executable has not yet been tested separately on hardware.
Expect bugs and save often.

The American, Japanese and Asian PS3 discs, updated game versions and the PS5 remake are not supported by this build.

### Install

1. Download `demons_souls_nx2_v29b_alpha.nro` from [Releases](https://github.com/345688646789-ui/demons-souls-nx2/releases)
   and compare its SHA-256 with the one in the release notes.
2. Copy the whole `PS3_GAME` folder from **your own** disc dump to `sdmc:/switch/demons-souls/game/PS3_GAME/`.
3. Obtain the decrypted executable from your own `PS3_GAME/USRDIR/EBOOT.BIN`.
   For example, in [RPCS3](https://rpcs3.net), use **Utilities > Decrypt PS3 Binaries**.
   This creates `EBOOT.elf`. Expected hashes are in [disc-manifest.json](disc-manifest.json).
4. Place that decrypted file at exactly:

   ```text
   sdmc:/switch/demons-souls/game/PS3_GAME/USRDIR/EBOOT.elf
   ```

5. Transfer files over USB-C, for example with [OunceVault](https://github.com/345688646789-ui/ounce-vault) and OpenMTP.
   Launch the NRO from hbmenu in kaiHEN, in full application mode.

```text
sdmc:/switch/demons-souls/
├── demons_souls_nx2_v29b_alpha.nro
├── game/
│   └── PS3_GAME/
│       ├── PARAM.SFO
│       └── USRDIR/
│           ├── EBOOT.elf       <- your decrypted executable (required)
│           └── ...             <- the rest of your own game data
└── saves/
```

An encrypted `EBOOT.BIN` alone does not work, and `EBOOT.elf` placed directly in
`sdmc:/switch/demons-souls/game/` is not loaded. If the file is missing, the port writes
`game data not found` to `sdmc:/switch/demons-souls/demons_souls_log.txt` and stops.

The game runs offline. Keep the console offline if you want to avoid system updates.

### Controls and settings

| Control | Action |
| --- | --- |
| **L + R + Down** | Open / close the overlay menu |
| **D-pad** up / down | Move between menu items |
| **D-pad** left / right or **A** | Change the selected item |
| **B** | Close the menu |
| **L + R + Plus** | Toggle the FPS counter |

Overlay menu:

- **FPS HUD** — show or hide the frame rate.
- **RES SCALE** — 360p, 480p (default) or 720p; applied on the next launch.
- **CPU BOOST** — default `FASTLOAD`; optional clock profiles are selected manually.
- **PPU HOOKS** — switch between **`+66 LIARTES`** (default) and `BASE (7)`.

Vulkan defaults to **`VK_INFLIGHT=3`**. No configuration is needed.

Trophies still unlock and are saved, including the Platinum check; unlocks are recorded in the log,
but trophy popups are not drawn. Saves are stored in `sdmc:/switch/demons-souls/saves/`.
If there is a crash, check `sdmc:/switch/demons-souls/demons_souls_log.txt` and
`sdmc:/switch/demons-souls/crash.txt`. The log is overwritten at each launch.

### Build from source

See **[BUILDING.md](BUILDING.md)**. You need your own game executable to generate the private recompiled code.

## Русский

Неофициальный homebrew-порт *Demon's Souls* (PlayStation 3, 2009) для Nintendo Switch 2.
Текущая версия — **0.1.0-nx2-v29b**. Проверялась на одной консоли с **kaiHEN и прошивкой 23.0.1**, без интернета.
Более новые прошивки не проверялись. Публичная сборка без встроенного исполняемого файла игры отдельно на консоли пока не запускалась.
Сохраняйтесь почаще. Американские, японские и азиатские диски PS3, обновлённые версии игры и ремейк для PS5 этой сборкой не поддерживаются.

### Установка

1. Скачайте `demons_souls_nx2_v29b_alpha.nro` со страницы [Releases](https://github.com/345688646789-ui/demons-souls-nx2/releases)
   и сравните SHA-256 с хешем в описании релиза.
2. Скопируйте всю папку `PS3_GAME` из **своего** дампа диска в `sdmc:/switch/demons-souls/game/PS3_GAME/`.
3. Получите расшифрованный исполняемый файл из своего `PS3_GAME/USRDIR/EBOOT.BIN`,
   например в [RPCS3](https://rpcs3.net): **Utilities > Decrypt PS3 Binaries**.
   Хеши поддерживаемой версии указаны в [disc-manifest.json](disc-manifest.json).
4. Положите расшифрованный файл строго по пути
   **`sdmc:/switch/demons-souls/game/PS3_GAME/USRDIR/EBOOT.elf`**.
   Файлы можно передать по USB-C через OunceVault и OpenMTP.
5. Запустите NRO из hbmenu в kaiHEN в режиме полноценного приложения.

Один только зашифрованный `EBOOT.BIN` не подойдёт. Файл `sdmc:/switch/demons-souls/game/EBOOT.elf` тоже не загружается.
Если нужного файла нет, в `sdmc:/switch/demons-souls/demons_souls_log.txt` появится строка `game data not found`, и запуск остановится.
Порт работает офлайн.

### Управление и настройки

- **L + R + Down** — открыть или закрыть меню оверлея. Крест вверх/вниз — выбор пункта,
  крест влево/вправо или **A** — изменение, **B** — закрыть меню.
- **L + R + Plus** — включить или выключить счётчик FPS.
- **PPU HOOKS** — переключение между **`+66 LIARTES`** (по умолчанию) и `BASE (7)`.
- **RES SCALE** — 360p, 480p (по умолчанию) или 720p; применяется после перезапуска.
- **CPU BOOST** — по умолчанию `FASTLOAD`; другие профили частот выбираются вручную.
- Vulkan по умолчанию использует **`VK_INFLIGHT=3`**, настраивать ничего не нужно.
- Трофеи по-прежнему открываются и сохраняются, Платина проверяется, а получение трофеев записывается в лог.
  Сейвы: `sdmc:/switch/demons-souls/saves/`.
- Лог: `sdmc:/switch/demons-souls/demons_souls_log.txt` (перезаписывается при каждом запуске);
  отчёт о сбое: `sdmc:/switch/demons-souls/crash.txt`.

Сборка из исходников описана в **[BUILDING.md](BUILDING.md)**.

## Legal / Юридическая информация

- This source repository contains the Switch 2 port layer, native optimization hooks, runtime patches
  and build scripts. It contains no disc dump, game assets, original game executable or decryption keys.
- The downloadable NRO is a statically recompiled port and, like other static recompilation builds,
  its executable includes translated game code. It does **not** include RomFS, the raw decrypted
  `EBOOT.elf`, or the game's assets. It cannot run without your own complete game dump.
- Use only a copy of the game that you legally own. Do not upload game dumps or built copies of
  the game in issues or pull requests.
- *Demon's Souls* and all related names belong to FromSoftware, Sony Interactive Entertainment,
  Bandai Namco and other respective rights holders. This project is not affiliated with or endorsed by
  them or Nintendo.
- В этом репозитории исходного кода нет дампа диска, ресурсов игры, оригинального исполняемого файла
  и ключей расшифровки. Скачиваемый NRO содержит статически перекомпилированный код игры, но не содержит
  исходный расшифрованный `EBOOT.elf` и ресурсы игры; для запуска нужен ваш собственный легальный дамп.

## Credits and licenses

**Port made by CATLANTERN with Grok Bot**

- [timboat/demons-souls-recomp](https://github.com/timboat/demons-souls-recomp) — [MIT](third-party/demons-souls-recomp-LICENSE)
- [sp00nznet/ps3recomp](https://github.com/sp00nznet/ps3recomp) — [MIT](third-party/ps3recomp-LICENSE)
- [liartes/demons-souls-nx](https://github.com/liartes/demons-souls-nx), based on hazevauks/DemonSoulsNX — [MIT](third-party/demons-souls-nx-LICENSE)
- [KhronosGroup/glslang](https://github.com/KhronosGroup/glslang) — [license](third-party/glslang-LICENSE.txt)
- SMAA — [license](third-party/SMAA-LICENSE.txt)
- devkitPro / devkitA64, libounce, Mesa NVK, OunceVK and kaiHEN

See also [upstream credits](third-party/demons-souls-recomp-CREDITS.md) and [LICENSE](LICENSE).
