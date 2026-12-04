# D.A PRODUCTION RIPPLE — IMPACT

An onset-sensitive creative stereo echo. Transients excite four short waves.
Successive waves alternate sides and travel farther from the centre. The
original stereo audio stays intact and the wet signal can add level.

- **Spread** sets lateral movement. At 0%, echoes stay centred. On mono
  tracks, echoes preserve their timing and level response to Decay.
- **Rate** changes free-running echo spacing from 360 ms to 30 ms.
  A faster Rate means a shorter interval. During automation, the
  interpolated echo times can create pitch glide.
- **Decay** controls the strength of the later echoes. A finite tap bank bounds
  the tail. **Active** toggles the smoothed bypass.
- Click the preset name to open the menu of 50 factory presets in five
  categories. Manual edits outside the factory bank display **Custom**.
- Drag a knob, type a value, or double-click to return it to its default.
  Host automation and saved sessions use stable parameter IDs.

## Build

Copy the extracted project to the root of a GitHub repository, including
`.github/workflows/build.yml`. Push and open **Actions → Build RIPPLE**.
The workflow builds Windows x64 VST3 and macOS universal VST3/AU, runs
the DSP checks and uploads platform ZIPs.

For local builds, install CMake 3.22+, Git and a native C++ toolchain.
On Windows use Visual Studio 2022 and Desktop development with C++.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

On macOS use Xcode with the command line tools.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Bundles are in `build/Ripple_artefacts/Release`. To compile and test the
standalone DSP without fetching JUCE, configure with `-DRIPPLE_DSP_ONLY=ON`
in a separate build directory.

## Release verification

Run CI, validate the built formats, then audition the presets and check host
scanning, GUI scaling, knob gestures, automation, offline bounce, and session
recall on supported DAWs. Release signing, notarization, and JUCE distribution
licensing depend on your credentials and licence. The design folder contains
the original concept and generated texture atlas. The Assets folder contains
the six separately embedded textures.
