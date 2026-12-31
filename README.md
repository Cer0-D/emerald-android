<h1 align="center">Emerald for Android</h1>

<p align="center">
  <strong>Hoenn on two screens, natively on Android.</strong><br>
  An Android port of <a href="https://github.com/ZallaxDev/emerald-3ds">Emerald 3DS</a> for dual-screen handhelds, starting with the Ayn Thor.
</p>

> **Work in progress.** This port is under active development. Some things may
> not work correctly yet, and some features of Emerald 3DS are not ported yet
> (see [Status](#status)). Back up your save before updating, and expect bugs.

---

Emerald for Android runs the Pokémon Emerald decompilation **natively** on
Android - no emulator - with the same two-screen design as Emerald 3DS: the
game on the top screen, and a touch interface on the bottom screen in place of
the START menu. The optional **voxel overworld** lets you explore Hoenn from a
new angle, rendered at the device's full resolution.

## What's new in 0.6.1.0

Emerald 3DS 0.6.1, ported to Android, plus menus that fit more devices.

- **Emerald 3DS 0.6.1.** Upstream's bug-fix release. See Emerald 3DS's
  [changelog](CHANGELOG.md) for everything.
- **The bottom screen adapts to any screen size.** It takes the shape of the
  device's second display, such as the Retroid Pocket Duo's 4:3, and the touch
  interface's menus fit their buttons, lists and text to it.
- **New menus for single-screen devices**, made for one screen and for playing
  with buttons, to improve the experience on phones and single-screen
  handhelds.
- **Fixes.** Two crashes (one with 3D SPRITES, one in contests), touches
  landing too high in the bag and POKéDEX lists on the Thor, and the view not
  following the cursor while decorating a Secret Base in 3D.

From 0.6.0.0, the app offers this update itself. From an older version,
download it and install it over the old one. Your save is kept.

## Goal of the project

The goal is to **port everything Emerald 3DS does to Android**. Every feature
of Emerald 3DS is meant to come over in time. Alongside that, this project may
add **features of its own** that exist only in the Android version (for
example **co-op multiplayer** and **3D SPRITES**, below). So: every Emerald
3DS feature, ported as faithfully as possible, plus a few extras.

## Getting started

Everything happens inside the app: **no website, no desktop tool, no separate
builder.**

1. Download the latest APK from this repository's
   [Releases](../../releases/latest) page and install it.
2. Put your **own clean, supported Pokémon Emerald ROM** somewhere on the
   device (see [supported cartridges](#supported-cartridges)).
3. Open the app. On first launch it asks for the ROM: tap **Choose ROM** and
   pick it. The app recognizes which cartridge it is (English, French,
   Italian, German or Spanish) and plays that language.
4. The app builds the game's data from your ROM on the device (a progress bar
   shows each step), then starts the game. From then on it opens straight into
   the game.

The ROM is only read, to build the game data: it is never copied, modified,
uploaded or sent anywhere. The APK itself contains no game content; it only
holds the port's code and a *recipe* describing how to rebuild the game
data from your own cartridge.

The app remembers the ROM you picked: after an update that changes the game
data, it rebuilds the data from it, and only asks for the ROM again if it was
moved or deleted. Your save is kept.

### Updates

At start the app asks this repository's [Releases](../../releases/latest)
page whether a newer version is out. If one is, it offers it: it downloads
the APK only once you say yes, checks it against the release's SHA-256, and
Android asks you to confirm the install. Installing closes the game, so save
first. Nothing is sent but the request itself. To check only when you ask,
turn off OPTION → GENERAL → SYSTEM → **CHECK UPDATES AT START** and use
**CHECK FOR UPDATES** there.

### Requirements

- Android 12 or newer, with OpenGL ES 3.0, on a 64-bit ARM device
  (`arm64-v8a`).
- Bluetooth LE for multiplayer (optional).
- An internet connection once, for the follower Pokémon's sprites and texts
  (optional: without it the game plays without a follower), and to find and
  download updates (optional).
- **Target device: the [Ayn Thor](https://www.ayntec.com/).** The port is
  developed, laid out and tested on it.
- **Dual-screen devices** play with the bottom screen's interface on the
  second display, which adapts to its size and shape. Other dual-screen
  devices than the Thor, such as the Retroid Pocket Duo, should work but are
  untested.
- **Single-screen devices** (phones, single-screen handhelds) are supported
  **experimentally**, with on-screen controls and menus of their own, made
  for the buttons:
  - START or X opens a start menu, with each of its sections in a window
    beside it.
  - Battles have new menus too: the actions, the moves, the targets and the
    quick ball are buttons beside the text box. The bag, the party and a caught Pokémon's
    page open in a window over the battle.
  - The shop, trades, the PC's items and Mailbox, the naming screen, Easy
    Chat, contests and the Battle Factory have the new look too. The PC's
    boxes, the PokéNav and the Berry Blender keep the original game's picture,
    inside the window.

  These menus take no touch; the on-screen controls over them turn more
  transparent. With GENERAL → MENUS → **NEW SINGLE-SCREEN MENUS** off, START
  opens the whole bottom screen in a window over the game, which can be
  touched.

### Supported cartridges

Only a clean, unmodified dump is accepted:

| Language | Cartridge | Game code |
| :--- | :--- | :--- |
| English | Pokémon Emerald Version (USA, Europe) | BPEE |
| French | Pokémon Version Émeraude (France) | BPEF |
| Italian | Pokémon Versione Smeraldo (Italia) | BPEI |
| German | Pokémon Smaragd-Edition (Deutschland) | BPED |
| Spanish | Pokémon Edición Esmeralda (España) | BPES |

The app recognizes which of them your ROM is and plays the game in its
language ([languages](docs/ANDROID-LANGUAGES.md)).
Emerald 3DS also supports Japanese and a Brazilian Portuguese translation,
which the Android port does not carry yet.
ROM hacks are not supported.

## Features

| | What to expect |
| :--- | :--- |
| **Native Android** | The game code runs natively on the device's ARM CPU, drawn with OpenGL ES 3 and played through AAudio. No emulator. |
| **Two screens, one adventure** | The game on the top screen, the touch interface on the bottom screen. The bottom interface adapts to the display's size and shape: a taller screen like the Thor's gets bigger buttons, a longer bag list and larger settings rows. |
| **Built on the device** | First launch turns your own ROM into the game's data inside the app. |
| **Optional voxel overworld** | Modelled buildings, interiors, trees and terrain relief from Emerald 3DS, with real-time shadows and moonlit nights, rendered at the screen's full resolution, with adjustable camera angle and zoom. |
| **Full-screen presentation** | The intro, title, clock and other full-screen scenes fill the whole top screen. The naming keyboard is on the bottom screen, while the top one keeps showing the scene. |
| **HD battle interface** | Battles laid out for the wide screen, with an HD text box and info boxes, and optional 3D battles over the voxel world. |
| **Follower Pokémon** | Your lead Pokémon walks behind you on its HeartGold/SoulSilver sprite, and speaks when you talk to it, as in Emerald 3DS. |
| **Five languages** | English, French, Italian, German and Spanish cartridges: the app recognizes your ROM and plays the game in its language. |
| **Day/night lighting** | Optional outdoor lighting, lit windows and street lamps, and a faster clock, as in Emerald 3DS. |
| **Event legendaries** | Jirachi, Deoxys, Celebi, Mew, Latias and Latios, Lugia and Ho-Oh can be met in the game itself, as in Emerald 3DS. |
| **Game modes** | Optional Nuzlocke tracker, and a randomizer for wild Pokémon, starters and trainers (OPTION → GAME). |
| **Co-op multiplayer** | Up to four players nearby see each other on the map over Bluetooth LE, trade, battle, and team up against trainers in co-op double battles. The Pokémon Center's link rooms work too. No router, no internet. |
| **Enhancements** | Physical/special split, IVs and EVs on the summary, infinite TMs, running indoors, Repel prompt, visible wild Pokémon, enhanced flying, fast-forward (ZR/ZL) and more, all optional. |
| **3D SPRITES** *(Android only)* | People and Pokémon in the voxel world drawn 1 to 3 voxels deep instead of flat (OPTION → 3D → PICTURE). |

### A new perspective on Hoenn

The voxel overworld is **off by default**. Open **OPTION** on the bottom
screen and enable **VOXEL 3D** (3D → CAMERA), then adjust **3D ANGLE** and
**3D ZOOM**. **3D SPRITES** (3D → PICTURE) gives the characters depth.

> **3D mode is a work in progress** in Emerald 3DS itself: many towns, routes,
> caves and interiors are modelled, but some are unfinished or have faults,
> and others are still flat. See the [voxel status](docs/VOXEL_STATUS.md) for
> each map's state.

### Follower Pokémon

Turn it on in OPTION → WORLD → FIELD → **FOLLOWER**. The party's first
Pokémon then follows you around the overworld, and talking to it shows how
it feels, in HeartGold/SoulSilver's words.

The sprites and texts come from HeartGold/SoulSilver, so they cannot ship
with the app: the app downloads them in the background from public
repositories (pinned versions of the pokeheartgold decompilation and a
Pokémon text corpus), checks each file, converts it and keeps it: about
4.5 MB to download, 3.5 MB kept. Nothing else is sent or received. Without a connection the game
simply plays without a follower until the files are there.

### Co-op multiplayer

Up to four devices with the app play together over Bluetooth, with no router
or internet. The first time, the app asks for the **Nearby devices**
permission, and to turn Bluetooth on if it is off. If you don't allow it,
multiplayer says so and asks again the next time you choose it.

- **Multiplayer mode.** Turn it on in OPTION → GAME → **MULTIPLAYER** and
  tap **JOIN** on each device. The other players then walk around the map
  with you, wherever each of you goes. Walk up to another player and press
  **A** to offer a trade or a battle.
- **Co-op battles.** When a trainer stops you, the game waits ("Waiting for
  other player... Press A to start alone."). Another player who walks up to
  you and presses **A** joins in, and you both fight that trainer as a
  double battle, each with the first three Pokémon of your party. Gym leaders
  and the Elite Four count too. Afterwards each player gets their own
  experience, levels, moves, evolutions and prize money, as in a regular
  battle. Bag items can't be used in a co-op battle, as in the game's link
  battles.
- **Link rooms.** Walking into a Pokémon Center's link rooms on two devices
  works too, the way two 3DS consoles do over local wireless.

All players need the **same version** of the app: different versions do not
link. Their cartridges' languages may differ: an English and a Spanish game
play together. Going to the background (the home screen, another app) leaves
the session.

**Trades, battles between players and the minigames (Berry Blender, Pokémon
Jump, Dodrio Berry Picking) are not fully tested yet**: they will most likely
work, but back up your save before trying them.

## Versioning

Releases follow Emerald 3DS's version numbers: **0.5.0** here is Emerald
3DS 0.5.0 ported to Android, and each new Emerald 3DS release is ported as
its own version. Features added only in this project get a fourth number on
top of the version they build on: **0.5.0.1**, **0.5.0.2**...

## Status

What works and what does not yet, compared with Emerald 3DS:

| | Status |
| :--- | :--- |
| Game, both screens, touch interface | Working |
| Voxel overworld and 3D battles | Working |
| Sound and music | Working |
| Fast-forward | Working |
| Day/night lighting | Working |
| Building the game data in the app | Working, for every language below |
| Updates from the app | Working from 0.6.0.0: offered at start, installed once you confirm |
| English, French, Spanish | Working, tested on the Thor |
| Italian, German | In the app; tested on the Android emulator, Thor testing pending |
| Japanese, Brazilian Portuguese | Not ported yet (a Japanese ROM is recognized and reported as not supported) |
| Follower Pokémon (HeartGold/SoulSilver sprites) | Working: downloaded by the app |
| Visible wild Pokémon | Working |
| The PC's boxes, the shop, trades and the PokéNav | Working, with the original game's picture on the bottom screen |
| Co-op multiplayer (Bluetooth) | Working: up to four players on the map, co-op battles against trainers, link rooms. Trades, battles between players and minigames not fully tested |
| Single-screen devices | Experimental: on-screen controls, menus of their own for the buttons (GENERAL → MENUS → NEW SINGLE-SCREEN MENUS), battles included. Tested on a Galaxy Z Flip7 |
| Stereoscopic 3D | Not applicable (New 3DS only) |

Report problems in this repository's issues, with your device, the app
version and what you were doing. Please do not report problems with this
port to the Emerald 3DS project.

## About this repository

**This repository contains no game content.** It holds the port's own code,
the tools that build it, and the recipe tooling that lets the app rebuild the
game data from *your own* cartridge. Nothing derived from the ROM is
distributed here or in the releases.

| Component | Location | Role |
| :--- | :--- | :--- |
| Engine | [pret/pokeemerald](https://github.com/pret/pokeemerald) · [`upstream.lock`](upstream.lock) | The Pokémon Emerald decompilation, pinned to a specific revision. |
| Port patches | [`patches/pokeemerald/`](patches/pokeemerald) | Emerald 3DS's changes to the engine, plus the Android build's (`9000-android-clang.patch`). |
| Shared port code | [`3ds_port/`](3ds_port) | Emerald 3DS's game bridge, touch interface and voxel overworld, which the Android build reuses. |
| Android backend | [`android_port/`](android_port) | Video (OpenGL ES 3), audio (AAudio), input, the two-screen shell, and the in-app data builder. |
| Data builder | [`builder/`](builder/) | Emerald 3DS's builder; the recipe format the app's builder (`android_port/app/java/.../PackBuilder.java`) follows. |

## Building from source

```sh
python tools/bootstrap.py --make           # pinned upstream + patches + port -> build/upstream
android_port/tools/build.sh                # the development APK, every language, installed over adb
android_port/tools/dev_rom.sh ROM.gba      # play a ROM in it (any supported language)
```

One APK carries every supported cartridge language (English, French,
Italian, German, Spanish): the app reads the player's ROM, recognizes its
language and builds that language's game data from it
([languages](docs/ANDROID-LANGUAGES.md)).

`build.sh` finds the clean ROMs by SHA-1 in `--roms DIR` (default
`~/Documents/gba_roms`); `LANGS=en,fr` narrows the languages. It needs the
Android SDK and NDK (`ANDROID_HOME`, default `~/Android/Sdk`), a Python with
Pillow in `build/venv`, libclang's Python bindings for the system `python3`
(the arm64 build's layout check, `android_port/tools/check_overlays.py`) and
podman (the voxel programs). English also needs the original game's ELF, built
from the pinned decompilation (`build/gba-elf/pokeemerald/pokeemerald.elf`, or
`GBA_ELF`), and the other languages `arm-none-eabi-as` (devkitARM's is found
by itself). It reports each step and its time as it goes.

The development app (`com.cer0.emerald.dev`, "Emerald Dev") plays the ROMs
pushed with `dev_rom.sh` and keeps them, rebuilding a language's data by
itself when a build changes it. The release APK is
`android_port/tools/build.sh --release`: every language, checked by
`tools/release_audit.py` against each ROM.

The build is 64-bit (`arm64-v8a`). `ANDROID_ABI=armeabi-v7a` still builds
the 32-bit library, unsupported; build it in a tree of its own, as the two
share `build/`.

The [development guide](docs/DEVELOPMENT.md), [architecture](docs/ARCHITECTURE.md)
and [asset pipeline](docs/ASSET_PIPELINE.md) documents come from Emerald 3DS
and describe the shared code; the Android-specific parts live in
`android_port/`.

## Credits

This project is a fork of **[Emerald 3DS](https://github.com/ZallaxDev/emerald-3ds)
by Zallax and contributors**, and would not exist without it: the touch
interface, the voxel overworld, the enhancements, the data builder and the
recipe system are their work. This fork ports it to Android: a new
Android backend (video, audio, input, two-screen shell), an in-app data
builder, layouts for other screen sizes and for a single screen, and
Android-only features.

The French, Italian and German versions of the app are the work of
**[@andyst-dev](https://github.com/andyst-dev)** (pull requests #1 to #3).

If you enjoy this, consider supporting the original project: follow
[@DustZallax on X](https://x.com/DustZallax), join the
[Emerald 3DS Discord](https://discord.com/invite/tfqHF8496P), or
[buy Zallax a coffee](https://ko-fi.com/zallax).

Also built on:

- **[pret/pokeemerald](https://github.com/pret/pokeemerald)**: the Pokémon
  Emerald decompilation the game runs on.
- **[pret/pokeheartgold](https://github.com/pret/pokeheartgold)** and
  **poke-corpus**: the follower Pokémon's sprites and texts, which the app
  downloads from pinned forks; they are never distributed with it.
- **[pokeemerald-multiplatform](https://github.com/gradenGnostic/pokeemerald-multiplatform)**
  (MIT): the voxel renderer's original logic, adapted by Emerald 3DS
  (see [`3ds_port/src/voxel/NOTICE.md`](3ds_port/src/voxel/NOTICE.md)).

## Licence

The original Emerald 3DS code, tools and documentation, and this fork's own
additions, are licensed under [CC BY-NC-SA 4.0](LICENSE-PORT.md): you may
fork, change and share them with credit, not for profit, and under the same
licence. The decompilation, the game and third-party components keep their
own terms; see [NOTICE.md](NOTICE.md) and [docs/PROVENANCE.md](docs/PROVENANCE.md).
AI-assisted tooling was used during development: [AI_DISCLOSURE.md](AI_DISCLOSURE.md).

Emerald for Android is an unofficial fan project, not affiliated with or
endorsed by Nintendo, Game Freak, Creatures, The Pokémon Company or the
Emerald 3DS project. Pokémon and Pokémon Emerald are trademarks of their
respective owners.
