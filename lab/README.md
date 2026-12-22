# Legion Go 2 · SteamOS

This is an unofficial source branch, not an upstream release. `main` tracks
[chiaki-ng](https://github.com/chiaki-ng/chiaki-ng). `go2/stable` is the handheld
baseline. Use `feature/temporal-rendering` for experimental rendering and start
upstream contributions from a clean `main`.

## Handheld changes

- Recognize the Legion Go 2 controller modes, handle rumble after hotplug and
  support one direct DualSense alongside Steam's handheld endpoint. The Bluetooth
  implementation adapts [upstream PR #924](https://github.com/chiaki-ng/chiaki-ng/pull/924)
  with additional sender failure handling. This branch is independent of subsequent
  upstream review changes.
- With direct frame mapping, `CHIAKI_LAB_PRESENT_MODE=arrival` skips the extra
  wait before submission. The swapchain can still block. Compare cadence and power
  with the variable unset. The statistics overlay measures application delay
  through submit return, not display latency.
- The optional [launcher](launch-lab) sets arrival timing and `CHIAKI_LAB_GO2=1`.
  It restores Gamescope WSI unless disabled, and makes an installed LSFG-VK
  manifest visible despite the isolated profile. Frame generation is controlled
  separately; no plugin, proprietary library or account data is included.

## Build and test

Start with the [Linux AppImage workflow](../.github/workflows/build-appimage-x64.yml)
for dependency setup. The reference build used Qt 6.9.3, libplacebo 7.387.0,
SDL2-compat 2.32.74, SDL 3.4.18 and FFmpeg 9.0.2 with Vulkan. With the development
libraries and tools available, run from the repository root in Bash:

```bash
git submodule update --init test/munit third-party/{gf-complete,jerasure,nanopb,curl,cpp-steam-tools}
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCHIAKI_ENABLE_GUI=ON -DCHIAKI_ENABLE_TESTS=ON \
  -DCHIAKI_ENABLE_FFMPEG_DECODER=ON -DCHIAKI_ENABLE_STEAMDECK_NATIVE=ON \
  -DCHIAKI_ENABLE_SETSU=OFF -DCHIAKI_ENABLE_STEAM_SHORTCUT=OFF \
  -DCHIAKI_USE_SYSTEM_CURL=OFF
cmake --build build
ctest --test-dir build --output-on-failure
c++ -std=c++17 -Igui/include lab/presentstats-test.cpp -o build/test-stats
build/test-stats
python3 -B lab/tests/test-launch-lab.py -v
```

The launcher tests use a temporary home and stubs. They do not start a stream.

## Optional isolated profile

Package the executable as `usr/bin/chiaki` with its matching dependencies and
use [AppRun](AppRun) as the executable wrapper at the AppDir root. The wrapper
keeps config, data, cache and state under `~/.local/share/chiaki-go2-lab`. Do
not launch the inner binary directly. Keep this runtime outside the checkout.

For a **new** installation, create the runtime directory and `kit` and `steam`
subdirectories with private permissions. Place the wrapped AppImage at
`kit/chiaki-go2-arrival.AppImage` and the executable launcher at `steam/launch-lab`.
Run the wrapped image once to configure the profile, then point a Steam shortcut
at the launcher. Auto-connect may wake a registered console. Do not overwrite
an existing installation, profile or test marker.

The launcher uses the saved profile and refuses to start if a session or a
pending test is detected. It does not run experiments. Keep debug flags off
in normal use: diagnostic output can contain hardware and timing information,
and developer capture options can write a video frame. Do not publish raw
logs, captures, console identifiers, registration data or local settings.
