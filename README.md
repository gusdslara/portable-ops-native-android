# Portable Ops Native

Native PC ports of Metal Gear Solid: Portable Ops and Portable Ops+, built by
static recompilation on [PortableKit](https://github.com/zexk/PortableKit).
Linux and Windows, Vulkan and SDL3.

**This fork** adds an Android build of Portable Ops (ULUS-10202) for arm64
phones and handhelds, and for Wear OS watches. See [Android and Wear OS](#android-and-wear-os).
Upstream: [zexk/portable-ops-native](https://github.com/zexk/portable-ops-native).

Work in progress. Public packages are not available yet.
[Build from source](docs/BUILDING.md) or check the [release status](docs/RELEASE.md).

## Features

- Right-stick camera, keyboard and controller bindings
- Widescreen, resolution scaling, anti-aliasing and anisotropic filtering
- Adjustable field of view, detail distance and camera speed
- Frame interpolation with latency prediction
- PPSSPP-format texture packs
- Optional Peace Walker Fulton recovery and crouchwalking in PO
- PO+ online play through SaveMGO or a private server

## Install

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

This fork packs Portable Ops (USA, ULUS-10202) as an Android app. The runtime
changes live on the `android-wear` branch of
[gusdslara/PortableKit](https://github.com/gusdslara/PortableKit/tree/android-wear),
the `portablekit` submodule here.

| APK | Devices | Needs |
| --- | --- | --- |
| `*-android-arm64.apk` | arm64 phones and handhelds | Android 10+, Vulkan 1.1 |
| `*-wearos-armv7.apk` | Wear OS watches (32-bit userspace) | Vulkan 1.1, about 500 MB free RAM; tested on a Galaxy Watch7 (Wear OS 6) |

Both APKs use one application id (`io.github.gusdslara.portableopsnative`) and
one release key. The APKs hold the port's code only, never game data: you need
your own legally obtained copy of the game as an ISO.

Install on a phone:

1. Install `*-android-arm64.apk`.
2. Start it and pick your ISO on the setup screen (or `adb push` it to
   `/sdcard/Android/data/io.github.gusdslara.portableopsnative/files/`).
   The first start installs from it, then runs the game.

Install on a watch:

1. Install `*-wearos-armv7.apk` (for example `adb install` over Wi-Fi debugging).
2. Open the app. It shows a QR code: scan it with your phone, or type the
   address in a browser on any device on the same Wi-Fi, and send the ISO
   from that page. With no Wi-Fi, tap the screen to start the watch's own
   network and join it first. The upload keeps going if the watch locks or
   the screen turns off, and picks up where it stopped if the connection
   drops; keep the page open until it says done. The ISO is about 1.4 GB:
   expect 20 to 30 minutes over a watch's Wi-Fi.
3. The game starts when the ISO is in place (or when you next wake the
   screen). `adb push` into the folder above works too.

The ISO stays on the device: the game reads it in place.

Touch controls: the left half of the screen is a floating stick, wherever
your thumb lands, and a drag on the free right half turns the camera. On a
phone the face buttons sit on an arc around the bottom-right corner, L and R
at the top corners. On round screens the controls sit on a ring around the
edge and the game picture is a 16:9 rectangle inside the circle. Circle
confirms and Cross goes back, as in the PSP menus (after the name entry,
answer YES with Circle).

Gyro camera: turning the phone or the watch turns the camera, and tipping it
looks up or down. It is on by default. Menu → Controls → Gyro camera has the
switch, the sensitivity and the inverts.

Performance: phones draw at twice the PSP's resolution at 60 frames a
second. Watches draw 70% of their screen's picture (Menu → Video → Render
scale) at the game's own 30 frames. Settings you already saved stay as they
are; Menu → Video → Restore video defaults picks up the new defaults.

Building: generate the main and module corpora from your ISO
([docs/BUILDING.md](docs/BUILDING.md)), then
`scripts/package-android.sh po --target phone|wear`. CI only checks that the
Android build compiles (`--skeleton`, no game code). There is no iOS build.

Updates: the APKs carry gl-updater (`packaging/android/gl-updater`), which
installs new builds from apps.gustavolara.pro. Publish a signed release with
`../apps-hub/publish.py android portable-ops <apk>` (phone) and
`... --channel wearos <apk>` (watch).

## Known issues

- Peace Walker features and multiplayer are experimental.
- Windows builds have been tested under Wine; native Windows acceptance and
  full campaign testing are pending.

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

These builds contain recompiled program code and require your own legally
obtained copy of the game. They include no disc image, game assets or data
extracted from one. This project is not affiliated with, endorsed or sponsored
by Konami Digital Entertainment. Metal Gear, Metal Gear Solid and Portable Ops
are trademarks of Konami Digital Entertainment; all trademarks belong to their
respective owners.
