# NERO — Audio-Reactive Visual Plugin for FL Studio

Put Nero on the Master (or any mixer track), press play, and your project drives the visuals.
Audio passes through untouched — Nero only *watches* the signal.

## Features
- **6 themes**: Nebula, Inferno, Ocean, Matrix, Neon City, Aurora (each has its own animated backdrop + particle physics)
- **8 wave shapes**: Wave Line, Spectrum Bars, Radial Burst, Ribbons, Spiral Galaxy, Lissajous, Tunnel, Fusion
- **Colour modes**: Theme / Single / Dual / Triple / Rainbow, with 3 hue knobs + saturation
- **Reactivity** (sensitivity), **Speed**, **Glow**, **Smooth**, **Backdrop** and **Particles** controls
- 64-band FFT, bass/mid/high energy, and beat detection (kicks trigger shockwaves, flashes, particle bursts)
- Resizable window, all settings saved with your FL Studio project

## Get the plugin (easiest: no software to install)
1. Create a free GitHub repo and upload this folder.
2. Open the **Actions** tab → **Build Nero** → when it finishes, download **Nero-VST3-Windows** (or macOS).

## Or build it yourself
Requirements: CMake 3.22+, Visual Studio 2022 (Windows, "Desktop development with C++") or Xcode (macOS).
```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target Nero_VST3
```
Output: `build/Nero_artefacts/Release/VST3/Nero.vst3`

## Install in FL Studio
1. Copy `Nero.vst3` to `C:\Program Files\Common Files\VST3\` (macOS: `/Library/Audio/Plug-Ins/VST3/`).
2. FL Studio → Options → Manage plugins → **Find installed plugins** (with "Verify plugins" on).
3. Add it to a Mixer insert (Master works great) and press play.

## Licence note
Built on JUCE, which is free under AGPLv3 or a commercial licence. For selling closed-source, get a JUCE licence.
