# Red Fuzz

A Russian-style fuzz pedal for Logic Pro (Audio Unit), with a 12AX7 tube stage after it.

![The plugin's front panel](docs/panel.png)

## Install

You need an Apple silicon Mac with macOS 12 or later.

1. Download the newest `Red-Fuzz` `.pkg` file from [Releases](https://github.com/steveobd/sjoaudio-free/releases).
2. Open it and follow the installer, then quit and reopen Logic Pro.
3. On a track, choose an audio effect slot, then **Audio Units > SJO Audio > Red Fuzz**.

### Uninstall

Delete `Red Fuzz.component` from `/Library/Audio/Plug-Ins/Components`, or from
`~/Library/Audio/Plug-Ins/Components` if you built it yourself. Then reopen Logic Pro.

## Controls

| Control | What it does |
|---|---|
| SUSTAIN | How hard the fuzz is driven. |
| TONE | Bass to treble. In the middle it scoops the mids, as these pedals do. |
| MIDS | Fills in the scoop above 5, or deepens it below. 5 leaves the pedal's own sound alone. |
| TUBE | How hard the fuzz drives the tube. 0 is the plain pedal. Low settings add warmth, high ones squash and thicken. |
| VOLUME | Sets the final level. It comes after the tube, so it doesn't change the sound. |
| Footswitch | Turns the pedal on and off. The lamp is lit while it's on. |

It's made for a guitar or bass recorded straight in, peaking somewhere around -20 to -6 dBFS. Put an amp and cabinet after it,
as you would with a real pedal. Drag the bottom-right corner to resize the window.

This is an independent project, not affiliated with or endorsed by Electro-Harmonix or Sovtek.

## Build from source

You need Xcode and [CMake](https://cmake.org) 3.22 or later. The first build downloads [JUCE](https://juce.com).
Run these from the `red-fuzz` folder:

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

### Change the look

The panel is a set of pictures, rendered from a 3D model in [`design/pedal.py`](design/pedal.py). You only need this if you
change the model. With [Blender](https://www.blender.org) 5.3 installed, this gives a quick still:

```bash
blender -b --factory-startup --python-exit-code 1 --python design/pedal.py -- still.png
```

This renders every knob position into the file the plugin is built from, which takes a few minutes. Rebuild afterwards.

```bash
blender -b --factory-startup --python-exit-code 1 --python design/pedal.py -- assets/panel.zip --samples 192
```

## Licence

Copyright (C) 2026 steveobd. Licensed under the [GNU Affero General Public License v3.0](../LICENSE).
Built with [JUCE](https://juce.com), used under the same licence.
