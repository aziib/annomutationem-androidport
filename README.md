<p align="center">
  <img src="docs/images/banner.png" alt="ANNO: Mutationem title screen running on Android" width="100%">
</p>

<h1 align="center">ANNO: Mutationem for Android</h1>

<p align="center">
  <a href="https://github.com/aziib/annomutationem-androidport/releases/latest"><img src="https://img.shields.io/github/v/release/aziib/annomutationem-androidport?style=for-the-badge&color=e0245e&label=Download" alt="Download"></a>
  <img src="https://img.shields.io/badge/Android-10%2B%20%C2%B7%20ARM64-3ddc84?style=for-the-badge&logo=android&logoColor=white" alt="Android 10 or newer, ARM64">
  <img src="https://img.shields.io/badge/Dual%20screen-supported-f2a541?style=for-the-badge" alt="Dual screen supported">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-3b7ddd?style=for-the-badge" alt="GPLv3"></a>
  <a href="https://github.com/sponsors/aziib"><img src="https://img.shields.io/badge/Sponsor-GitHub-ea4aaa?style=for-the-badge&logo=githubsponsors&logoColor=white" alt="GitHub Sponsors"></a>
  <a href="https://ko-fi.com/megaaziib"><img src="https://img.shields.io/badge/Donate-Ko--fi-ff5e5b?style=for-the-badge&logo=kofi&logoColor=white" alt="Ko-fi"></a>
</p>

<p align="center">
  <a href="#-features">Features</a> ·
  <a href="#-install-the-game">Install the game</a> ·
  <a href="#-saves">Saves</a> ·
  <a href="#%EF%B8%8F-settings">Settings</a> ·
  <a href="#-vulkan-and-custom-drivers">Vulkan</a> ·
  <a href="#-cheats">Cheats</a> ·
  <a href="#-build-it-yourself">Build</a> ·
  <a href="#-known-limits">Known limits</a>
</p>

> [!NOTE]
> **👋 This is my fourth recompilation project!** The others are the [Rune Factory 4 Special](https://github.com/aziib/runefactory4special-androidport), [Rune Factory 3 Special](https://github.com/aziib/runefactory3special-androidport) and [STORY OF SEASONS: A Wonderful Life](https://github.com/aziib/SoSAWL-androidport) Android ports.
> If you enjoy it and want to help me make more, you can [become my GitHub sponsor](https://github.com/sponsors/aziib) or [donate on Ko-fi](https://ko-fi.com/megaaziib). Thank you! 💖

This is an unofficial Android port of the **PC (Steam) version of ANNO: Mutationem**. It is not a Windows emulator such as Wine or Box64. The app translates the game's own x86-64 code to ARM64 on your device, and replaces the Windows, Direct3D 11, sound, controller and Steam parts with Android ones.

> [!IMPORTANT]
> **You need your own copy of the game.** No game data or game program is included. [Buy ANNO: Mutationem on Steam](https://store.steampowered.com/app/1368030/).

<p align="center">
  <img src="docs/images/city.png" alt="Ann in the neon city, running on a Retroid Pocket Duo" width="100%">
</p>
<p align="center"><sub>Running on a Retroid Pocket Duo.</sub></p>

## ✨ Features

| | |
| --- | --- |
| 📦 **Install from a zip** | Zip your Steam copy on the PC and the app unpacks it into its own game data, on the device or on the SD card |
| 💾 **Saves** | Import and export as a zip, to and from the PC version |
| 🎮 **Controllers** | Xbox button layout, as the game shows it. Touch buttons hide when a gamepad is connected |
| 🖥️ **Second screen** | Menu, Map, L3, R3, LB, RB, LT, RT and the frame rate on the second display of dual screen handhelds |
| 🌋 **Vulkan renderer** | Choose OpenGL or Vulkan at start. Vulkan can use your own driver zip, such as Turnip ([details](#-vulkan-and-custom-drivers)) |
| 📳 **Rumble** | On the device, on the gamepad, or off |
| 🎞️ **FPS cap up to 120** | 30, 40, 45, 60, 90 or 120. The screen switches to 60 or 120 Hz to match |
| 🌗 **HDR and gamma** | Keep the game's deep HDR look, or brighten the shadows |
| 📊 **Frame rate counter** | Real game frames, the slowest frame, and how long the game, the drawing and the graphics chip take |
| ⚙️ **Settings while playing** | Press Android **Back** at any time |
| 🔫 **Cheats** | Infinite health, no reload, game speed ([details](#-cheats)) |

## 📦 Install the game

**You need:** an ARM64 device with Android 10 or newer and OpenGL ES 3.2, the Steam version of the game, and about **11 GB of free space** on the device or SD card for the installed game. While installing, the zip needs room too.

### 1. Zip the game on your PC

1. Install **ANNO: Mutationem** on your PC with Steam.
2. In Steam, right-click the game, then choose **Manage → Browse local files**. This opens the `ANNOMutationem` folder, with `Anno.exe` and `Anno_Data` inside.
3. Go up one folder, right-click `ANNOMutationem` and choose **Compress to → ZIP file** (on Windows 10: **Send to → Compressed (zipped) folder**).
4. Copy the zip (about 9 GB) to your device or its SD card.

### 2. Install the app and the game data

1. Download the APK from the [latest release](https://github.com/aziib/annomutationem-androidport/releases/latest) and install it. Android may ask you to allow installing from this source.
2. Open the app and tap **Install the game (OBB) from a zip**. Tapping **Start game** before that asks the same.
3. Choose where the game goes: **On the device** or **On the SD card**.
4. Choose the zip. The app unpacks it with a progress bar, which takes a few minutes. You can cancel at any time.
5. When it says **The game is installed**, you can delete the zip to free its space.

The game data goes into the app's own `Android/obb/com.rama.anno` folder. **Delete the installed game data** removes it again. To move the game to the other storage, install it there and the old copy is removed.

### 3. Play

Tap **Start game** and choose the renderer: **OpenGL** or **Vulkan** (see [Vulkan and custom drivers](#-vulkan-and-custom-drivers)). The first start prepares the game's code for your device, which takes about 15 seconds on a Retroid Pocket Duo. Later starts reuse it.

## 💾 Saves

**Import saves from a zip** and **Export saves to a zip** are on the start screen.

- On the PC the saves are in `%USERPROFILE%\AppData\LocalLow\ThinkingStars\Anno\SavesDir`, with names like `_save0.db`, `_auto.db` and `GameData.db`. Zip them and import the zip.
- Export makes a backup, or lets you take your progress back to the PC.

> [!WARNING]
> Uninstalling the app can delete its saves. Export them first.

## ⚙️ Settings

These are on the start screen and in the Android **Back** menu while playing (Show frame rate is in the Back menu).

| Setting | Choices |
| --- | --- |
| FPS cap | 30, 40, 45, 60, 90, 120 |
| Picture size | 1080p, 900p, 720p. Menus and texts stay sharp |
| Draw distance | Far, Medium, Near |
| HDR | On: the game's own look, with deep shadows and strong colour. Off: brighter shadows and softer colour |
| Gamma | 0.80 to 2.00. 1.00 is the game's own picture, higher is brighter in the dark parts |
| Renderer | OpenGL (the device's own driver) or Vulkan (ANGLE), asked at start unless you turn that off |
| Vulkan driver | System, or a driver zip you imported |
| Rumble | On the device, on the gamepad, or off |
| Touch buttons | Only without a gamepad, always or never, with an opacity slider |
| Second screen buttons | On or off |
| Show frame rate | On or off |

> [!TIP]
> **Too dark?** Turn **HDR** off and set **Gamma** to 1.20 as a start.
> **Too slow?** Lower the in-game resolution or **Graphics settings** in the game's own options, and use a lower **Picture size**. On the Retroid Pocket Duo the game runs at about 30 fps at 1280 x 720 with the game's Low preset.

## 🌋 Vulkan and custom drivers

The game draws with Direct3D 11, which this port turns into OpenGL ES. There are two ways to run that on your device:

| Renderer | What it uses |
| --- | --- |
| **OpenGL** | Your device's own OpenGL ES driver. Tested on the Retroid Pocket Duo |
| **Vulkan** | [ANGLE](https://chromium.googlesource.com/angle/angle), Google's OpenGL ES on Vulkan, with your device's Vulkan driver or a custom one |

**To use a custom driver** such as Turnip:

1. Download a driver zip made for your GPU. It is the same format as for emulators: a zip with a `meta.json` and the driver's `.so` file.
2. In the app, tap **Import a Vulkan driver (zip)** and choose the zip.
3. Tap **Start game** and choose **Vulkan (your driver's name)**.

**Vulkan driver** switches between the system driver and the drivers you imported, and **Delete the driver** removes one. The frame rate counter (Show frame rate in the Back menu) shows which renderer and driver are in use. If a custom driver does not load, the app falls back to the system driver and says so there.

> [!NOTE]
> The Vulkan renderer is new and has not been tested on a device yet. If the picture is wrong or the game does not start, go back to OpenGL and please [tell me](https://github.com/aziib/annomutationem-androidport/issues) which driver you used.

## 🔫 Cheats

Open **Cheats** on the start screen, or press Android **Back** while playing.

| Cheat | What it does |
| --- | --- |
| Infinite health | Your health stays full |
| No reload | The gun stays loaded |
| Game speed | x1.5, x2 and x3 super speed, or x0.5 and x0.25 bullet time |

> [!WARNING]
> Not every cheat has been tested in the game yet. Export your saves first, and please report the ones that do not work.

## 🔨 Build it yourself

<details>
<summary><b>Show the build steps</b></summary>

You need:

| Tool | Version |
| --- | --- |
| JDK | 11 or newer (17 used) |
| CMake and Ninja | CMake 3.20 or newer |
| Android SDK build-tools | 36.0.0 |
| Android SDK platform | 36 |
| Android NDK | 28.2.13676358 |
| Bash | Git Bash on Windows, or the normal shell on Linux and macOS |

With Android's `sdkmanager` you can install the Android parts like this:

```bash
sdkmanager "build-tools;36.0.0" "platforms;android-36" "ndk;28.2.13676358"
```

Then build:

```bash
git clone https://github.com/aziib/annomutationem-androidport
cd annomutationem-androidport
export ANDROID_HOME=/path/to/android-sdk
bash android/build.sh
```

**Vulkan renderer (optional):** ANGLE can only be built on Linux, so the workflow [Build ANGLE for Android](.github/workflows/angle.yml) builds it in GitHub Actions, with the small patch in `tools/angle_patch.py`. Download its `angle-android-arm64` artifact and unpack it into `build/angle/` before you build. Without it, the app is built with the OpenGL renderer only.

The script writes the app to `dist/anno-port.apk`. It downloads nothing, and no game files are needed to build. I have only built it on Windows so far.

The first build makes your own signing key, `android/debug.keystore`. Android does not install your build over the released APK, because the keys differ. Export your saves, uninstall the old app, then install yours.

</details>

### What is in the source

| Folder | What it does |
| --- | --- |
| `recomp/` | Reads the PC program and translates its x86-64 code to ARM64 |
| `runtime/` | Stands in for Windows, Direct3D 11 (on OpenGL ES 3.2), sound, controllers and Steam, with the cheats and picture settings |
| `android/` | Start screen, game install from a zip, settings, touch buttons, second screen and the build script |
| `third_party/` | Zydis, bcdec and libadrenotools |
| `tools/` | The ANGLE patch for custom drivers |

## 🐞 Known limits

- **This is an early version.** Only a part of the game has been tested, so keep backups of your saves.
- The graphics chip is the limit on most phones. Expect about 30 fps on a Retroid Pocket Duo, so the 90 and 120 caps are for faster devices.
- The **Upscaler** setting has no effect in the game yet, because the game draws its 3D picture together with its menus.
- The Vulkan renderer is new and untested on devices so far.
- DLC is turned off.
- Steam does not run on Android. There are no achievements and no cloud saves, so move saves with the zip import and export.
- Only the Retroid Pocket Duo has been used for testing. If it crashes or looks wrong on your device, please [open an issue](https://github.com/aziib/annomutationem-androidport/issues) with your device name and `Android/data/com.rama.anno/files/log.txt`, copied before you start the game again.

## 💖 Support

This is my fourth recompilation project, and I would love to make more. If you want to support that:

- [Become my GitHub sponsor](https://github.com/sponsors/aziib)
- [Donate on Ko-fi](https://ko-fi.com/megaaziib)
- Star the repository and report problems you find

**My other ports:** [Rune Factory 4 Special](https://github.com/aziib/runefactory4special-androidport) · [Rune Factory 3 Special](https://github.com/aziib/runefactory3special-androidport) · [STORY OF SEASONS: A Wonderful Life](https://github.com/aziib/SoSAWL-androidport)

## 📄 License and credits

The source code of this port is under the [GNU GPL v3](LICENSE). It uses [Zydis](https://github.com/zyantific/zydis) (MIT), [bcdec](https://github.com/iOrange/bcdec) (see its license file), [ANGLE](https://chromium.googlesource.com/angle/angle) (BSD 3-Clause) and [libadrenotools](https://github.com/bylaws/libadrenotools) (BSD 2-Clause), and adapted parts of AMD FidelityFX Super Resolution 1.0 (MIT) and Qualcomm Snapdragon Game Super Resolution 1 (BSD 3-Clause), see [NOTICES.txt](NOTICES.txt). The cheats follow the ideas of a PC trainer, rebuilt for this port. No part of the trainer is included.

This is a fan project. It is not made, approved or supported by ThinkingStars, Lightning Games, Valve or the makers of any trainer. ANNO: Mutationem, its logo, its artwork and the game pictures shown here belong to their owners, and are not covered by the GPL.
