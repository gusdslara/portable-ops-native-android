# Portable Ops Native for Android and Wear OS

[![Release](https://img.shields.io/github/v/release/gusdslara/portable-ops-native-android?sort=semver)](https://github.com/gusdslara/portable-ops-native-android/releases/latest)
[![Android build](https://github.com/gusdslara/portable-ops-native-android/actions/workflows/android.yml/badge.svg)](https://github.com/gusdslara/portable-ops-native-android/actions/workflows/android.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)
[![Listed on recomp.fyi](https://img.shields.io/badge/listed%20on-recomp.fyi-3361d6)](https://recomp.fyi/game/metal-gear-solid-portable-ops-psp)

**This is a fork of [portable-ops-native](https://github.com/zexk/portable-ops-native) by zexk**, native ports of
Metal Gear Solid: Portable Ops and Portable Ops+ built by static recompilation on
[PortableKit](https://github.com/zexk/PortableKit). The port and the recompiler are theirs: for the game work, for
Windows and Linux, and for Portable Ops+, go to the original. It also has its own Android app for 64-bit phones now.
Our version adds, for Portable Ops (USA, ULUS-10202):

- a **Wear OS app**, with a picture and touch controls laid out for a round watch;
- **32-bit ARM**, which most watches need, next to 64-bit, on the watch and the phone;
- **translation on the device**: the app compiles your own ISO, so the APKs carry no game code;
- **ISO transfer to the watch** by QR code, or by the watch's own network when there is no Wi-Fi.

> **Bring your own game.** We do not host, include, send or link to disc images or BIOS files. You need your own,
> legally obtained copy of the game as an ISO.

**How the game runs:** recompiled. The game's PSP code becomes native code on your device; an interpreter covers each
level's few start-up instructions and the odd stretch the translator could not reach
([details](#how-it-works)). The PSP's own system functions, video and sound are reimplemented by PortableKit.

Android and Wear OS packages are in the [releases](https://github.com/gusdslara/portable-ops-native-android/releases).
This fork publishes no desktop packages: the desktop sections below come from the original, whose
[releases](https://github.com/zexk/portable-ops-native/releases) have them, and may be older than what it does today.
To build from source, see [the build notes](docs/BUILDING.md).

## Features

- Right-stick camera, keyboard and controller bindings
- Widescreen, resolution scaling, anti-aliasing and anisotropic filtering
- Adjustable field of view, detail distance and camera speed
- Frame interpolation with latency prediction
- PPSSPP-format texture packs
- Optional Peace Walker Fulton recovery and crouchwalking in PO
- PO+ online play through SaveMGO or a private server

## Install on a computer

Requires a Vulkan-capable GPU and your own unmodified PSP ISO.

| Game | Disc | Version |
| --- | --- | --- |
| Portable Ops | ULUS-10202 | 1.02 |
| Portable Ops+ | ULUS-10290 | 1.01 |

1. Extract the entire package for your edition.
2. Run `PortableOpsNative` or `PortableOpsPlusNative` (`.exe` on Windows).
3. Select your ISO when setup opens.

Later launches start the game directly. Run with `--install` to reopen setup.
Keep the bundled libraries, overlays and fonts beside the executable.

Saves and settings live in the user-data folder. Replacing the program keeps
them. Create a `portable` folder beside the executable to store them there
instead. Paths and troubleshooting: [SUPPORT.md](SUPPORT.md).

## Controls and settings

Press **Esc** or **L3 + R3** to open the settings menu. Bindings are in
**Controls**, along with camera options. Graphics and interpolation are in
**Video**.

- **F3**: toggle the performance overlay
- **F11**: switch between fullscreen and a window
- **F12**: save a screenshot in the user-data folder's `screenshots/`
  (**System > Open the screenshots folder**)

**Game > Menu > Open the menu when switching away** (off by default) brings
up the pause menu when another window takes the focus.

Both games have **Game > Startup** toggles for skipping the logos and opening
movie. **Game > Controls > Analog stalking** (off by default) stalks while the
movement stick is tilted only slightly; it is checked in PO, not yet in PO+.

**Audio > Mix** has levels for music, effects and voices, all at 100% by
default; PO adds one for cutscenes. They scale the game's own mix, under
**Audio > Master**. Grunts, radio calls and speech the game leaves unmarked
count as voices. The opening movie follows Master only.

## Peace Walker features

PO only. Both are off by default, under **Game > Peace Walker**.

- **Fulton recovery**: press Triangle beside an unconscious or prone held-up
  soldier. Snake is free after attaching the device; the soldier keeps lifting,
  so you can recover another. The capture jingle plays without the banner.
- **Crouchwalking**: move while crouched. Hold Triangle for the slower stalking
  gait; release movement to return to crouch idle. With the Mk22 out, the
  upper body uses PW's Mk.22 crouchwalk clips (outside first person); an
  older import offers the import again to add them.

Use the feature's import action to select a Peace Walker PSP ISO or Master
Collection installation folder. Then enable it and choose **Restart to apply**,
which starts the game again at the title screen. Importing assets leaves the
feature off. The source is read-only and is not needed after import. Converted
asset folders are accepted too.

## Online play

PO+ connects to SaveMGO's community server by default. The included
`mpo-server` runs a private server. To choose another server:

```sh
MGSPOP_ONLINE_SERVER=127.0.0.1:8080 ./PortableOpsPlusNative
```

Server setup: [build notes](docs/BUILDING.md#private-server).
Protocol: [server/PROTOCOL.md](server/PROTOCOL.md).

## Android and Wear OS

This fork packs Portable Ops (USA, ULUS-10202) as an Android app for phones
and Wear OS watches. **Bring your own game:** the APKs contain the port's own
code only, never the game. You need your own legally obtained copy of the
game as an ISO; the app turns it into native code on your device the first
time it starts.

| APK | Devices | Needs |
| --- | --- | --- |
| `*-android.apk` | phones and handhelds, arm64-v8a and armeabi-v7a | Android 10+, Vulkan 1.1 |
| `*-wearos.apk` | Wear OS watches, armeabi-v7a (most) and arm64-v8a | Vulkan 1.1, about 500 MB free RAM |

**What was tested:** the phone app with the real game on a Galaxy A23 and a Galaxy S23 (64-bit). 32-bit phones and
64-bit watches were built but not run on a real device, and a play session on a physical watch is not on record for
the current way of preparing the game. Please report problems with the device model.

### Play on a phone

1. Install `*-android.apk` from the
   [releases](https://github.com/gusdslara/portable-ops-native-android/releases).
2. Open it and pick your `.iso` on the setup screen.
3. The first start prepares the game for your phone: a "Preparing the game"
   screen translates and compiles it (about 40 seconds on a Galaxy A23). Each
   level does the same, in a second or two, the first time you reach it.
4. Play. Later starts go straight to the game.

### Play on a Wear OS watch

1. Install `*-wearos.apk` on the watch (for example with `adb install`
   over Wi-Fi debugging).
2. Open the app. It shows a QR code and an address.
3. **Send the ISO to the watch:** scan the QR code with your phone, or type the
   address in a browser on any device on the same Wi-Fi, and send the ISO from
   that page. With no Wi-Fi around, tap the screen: the watch starts its own
   network; join it from the phone, then open the address. The ISO is about
   1.4 GB, so expect 20 to 30 minutes over a watch's Wi-Fi. The transfer keeps
   going with the screen off and resumes if the connection drops; keep the
   page open until it says done. (`adb push` of the ISO into
   `/sdcard/Android/data/io.github.gusdslara.portableopsnative/files/` works
   too.)
4. The game prepares itself as on a phone (longer on a watch) and starts.

### What stays on your device

The ISO stays where you put it: the game reads it in place. What the app makes
from it, the translated and compiled game, is kept in the app's own storage,
sealed with checksums of your game and of the compiler, and is never uploaded
anywhere. The translated source is deleted as soon as it is compiled.
Uninstalling the app removes it all.

On round screens the touch controls sit on a ring around the edge and the game
picture is a 16:9 rectangle inside the circle. Circle confirms and Cross goes
back, as in the PSP menus (after the name entry, answer YES with Circle).

### How it works

[PortableKit](https://github.com/gusdslara/PortableKit/tree/byo-c-emitter)
recompiles the game's MIPS code to C (`psp_recomp --lang c`) inside the app and
compiles it with [TinyCC](https://repo.or.cz/tinycc.git), shipped as the
separate, replaceable LGPL library `libtcc.so`; see
[docs/C_CORPUS.md](https://github.com/gusdslara/PortableKit/blob/byo-c-emitter/docs/C_CORPUS.md).
Building the APKs: `scripts/package-android.sh po --target phone|wear`, from a
checkout without any generated code; `scripts/check-no-game-data.sh` refuses
a package that holds anything of the game. There is no iOS build.

The interpreter is only a safety net: it runs each level's few start-up
instructions, and, on a watch or a 32-bit phone, the odd stretch the
translator could not reach by analysis
([details](https://github.com/gusdslara/PortableKit/blob/byo-c-emitter/docs/C_CORPUS.md#what-still-runs-in-the-interpreter)).

### Build with your own ROM on a computer

On a slow device you can let a computer do the preparation. The app you build
carries your game's code already compiled, so the first start and each level
skip it. Use it when "Preparing the game" is too slow or runs out of memory;
otherwise the released APK is simpler.

1. Clone with submodules:
   `git clone --recursive https://github.com/gusdslara/portable-ops-native-android.git`
2. Put your `.iso` (USA, ULUS-10202) in the repository folder.
3. Run `./build-with-rom.sh --target watch --abi armeabi-v7a` (or
   `--target phone --abi arm64-v8a`). The APK lands in `personal/`; install it
   with `adb install`, or add `--install <adb serial>`, and give the app your
   ISO as usual: the APK does not contain the disc.

It needs Linux with git, Python 3, a C++20 compiler, make, curl, zip, glslang
and a JDK 17+, plus the Android SDK with `ndk;28.2.13676358`,
`cmake;3.22.1`, `build-tools;35.0.0` and `platforms;android-35`; the script lists
what is missing. The stages are thousands of large source files: count on hours
per ABI, a few GB of disk and a large APK. An interrupted build resumes.
`./build-with-rom.sh --help` has the other options.

The APK holds code from your disc. It is for your own use: never publish it.
It does not update itself. Without `--signing` it is signed with your
computer's debug key, so uninstall the released app first (this deletes its
saves).

## Known issues

- Peace Walker features and multiplayer are experimental.
- Windows builds have been tested by the original project under Wine; native Windows
  acceptance and full campaign testing were pending when this fork was last updated from it.

For bug reports, include the build revision (`--version`), game edition, OS,
GPU/driver and steps to reproduce. See [SUPPORT.md](SUPPORT.md).

## Build

[Source builds, stage modules and packaging](docs/BUILDING.md).
PO+ EU and JP have source profiles (`pop-eu`, `pop-jp`); both are compile-tested.

[Changelog](CHANGELOG.md) · [Research](docs/feature-research.md)

Original port code is MIT licensed. See [LICENSE](LICENSE) and
[third-party notices](packaging/THIRD_PARTY_NOTICES.md). Disc images and generated
game code are not included. Unofficial project, not affiliated with Konami.

## Credits and disclaimer

Built on the work of [zexk/portable-ops-native](https://github.com/zexk/portable-ops-native)
and [zexk/PortableKit](https://github.com/zexk/PortableKit) (and the PSPRecomp
and PortableKit contributors), with SDL3, FFmpeg, Dear ImGui, ZXing (watch QR code) and the other libraries in the
[third-party notices](packaging/THIRD_PARTY_NOTICES.md).

The Android builds contain no game code: they translate and compile your own
legally obtained copy of the game on your device. No build includes a disc
image, game assets or data extracted from one. This project is not affiliated with, endorsed or sponsored
by Konami Digital Entertainment. Metal Gear, Metal Gear Solid and Portable Ops
are trademarks of Konami Digital Entertainment; all trademarks belong to their
respective owners.
