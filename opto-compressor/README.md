# Opto Compressor

An LA-2A-style optical compressor for Logic Pro (Audio Unit), with an added DIRT control.

![The plugin's front panel](docs/panel.png)

## Install

You need an Apple silicon Mac with macOS 12 or later.

1. Download the newest `Opto-Compressor` `.pkg` file from [Releases](https://github.com/steveobd/sjoaudio-free/releases).
2. Open it and follow the installer, then quit and reopen Logic Pro.
3. On a track, choose an audio effect slot, then **Audio Units > SJO Audio > Opto Compressor**.

### Uninstall

Delete `Opto Compressor.component` from `/Library/Audio/Plug-Ins/Components`, or from
`~/Library/Audio/Plug-Ins/Components` if you built it yourself. Then reopen Logic Pro.

## Controls

| Control | What it does |
|---|---|
| PEAK REDUCTION | Sets how much it compresses. 0 is none. |
| GAIN | Makes up the level afterwards. |
| COMPRESS / LIMIT | COMPRESS is about 5 to 1. LIMIT is slightly firmer, about 7 to 1. |
| DIRT | Adds saturation. 0 is the standard sound. |

There are no attack or release controls, as on the hardware. The compressor grabs a loud sound within a few
milliseconds. It lets go quickly at first and then more slowly, and takes longer after a sustained sound.

The meter shows gain reduction. Drag the bottom-right corner to resize the window.

This is an independent project, not affiliated with or endorsed by the makers of the original hardware.

## Build from source

You need Xcode and [CMake](https://cmake.org) 3.22 or later. The first build downloads JUCE.
Run these from the `opto-compressor` folder:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Building also installs the plugin in `~/Library/Audio/Plug-Ins/Components`.

### Make the installer

```bash
packaging/make-installer.sh
```

This writes a `.pkg` to `dist/`. The version comes from the `project` line in `CMakeLists.txt`, so raise it there and
rebuild first. The installer puts the plugin in `/Library/Audio/Plug-Ins/Components`. On a Mac where you also
build the plugin, keep only one of the two copies.

That installer is unsigned. To sign and notarize it, you need Developer ID Application and Developer ID Installer
certificates in your keychain, and a login saved with `xcrun notarytool store-credentials`. Then run:

```bash
SIGNING_TEAM_ID=<your team ID> NOTARY_PROFILE=<your saved login> packaging/make-installer.sh
```

## Licence

Licensed under the [GNU Affero General Public License v3.0](../LICENSE).
Built with [JUCE](https://juce.com), used under the same licence.
