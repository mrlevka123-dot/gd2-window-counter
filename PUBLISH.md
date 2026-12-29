# gd2-window-counter — GD 2.2091 Geode mod

Independent reimplementation of an Antic's Counter-style frame window counter.

## Status

Source complete and committed. Local compile is blocked because the machine's
Geode SDK (`D:\GeodeSDK`) has no bundled CMake/Clang toolchain and `cmake` is
not on PATH. Two ways to get a `.geode`:

1. **GitHub Actions** (recommended): push this repo; `.github/workflows/build.yml`
   installs SDK + toolchain on `windows-latest` and uploads the built
   `gd2-window-counter.geode` as a workflow artifact.
2. **Local build**: install CMake + LLVM (e.g. `winget install Kitware.CMake`
   `winget install LLVM.LLVM`), then `geode sdk install --platform win
   --game-version 2.2091` and `geode build`.

## Feature coverage

See `README.md`. Highlights vs Antic's Counter beta.21:

- Accuracy presets Balanced / Accurate / Absolute with shifted tiers
- CBF subframe counting, dependent pair search, past-input depth (0–5)
- Window edge checking that retimes the next click instead of shrinking
- Spam clearance + WAVE spam corridors + doubleclick fix + last-tick exclusion
- Ship release rules (always count), orb-aware robot release skip, dash-orb releases
- Deep Ship Sim (requires Physics Sim), ship steering analysis
- Manual tab: placeholder 1f windows, graph zoom, input deletion, subtick stepping
- Bands with separate marker colors, Reveal Bands, HUD precision/HZ readouts
- Font picker (level-editor fonts + .otf/.ttc/.otc), watermark, comments
- Sawtooth CBF detection, auto comments, uncertain `?` notation, compressed `!(N)`
- Wide Window Precision vs banded precision
- Echo v4/v5/v6, .gdr2, .tcm, .slc replay parsing; 2P macros; Flip 2P Controls
- Disable Start Positions handling for startpos-switcher levels
- Sound packs: Default / Antics (NaN-style) / Custom; swift & multiclick variants
- FFmpeg MP4/MKV/WebM render pipeline w/ per-platform bundled binaries
- Parallel workers, Spare RAM instances, adaptive budget, Physics Sim (experimental)
- Skip Decoration auto-layout-mode with restore, Layout Mode mid-level toggle
- JSON session persistence, CSV/JSON export, autosave on death/finish

## Repo layout

```
mod.json                  Geode mod manifest (GD 2.2091 only)
CMakeLists.txt            GeodeMod cmake wrapper
resources/mod-settings.json  Full settings UI (all Antic-parity options)
src/
  fwc.hpp                 Public types: InputEvent, WindowMark, Engine, etc.
  engine.cpp              Pure counting engine + parsers + session store + renderer
  bridge.hpp/.cpp         (in bindings.cpp) GD object bridge + hooks
  overlay.cpp/.hpp        In-level band/marker/HUD renderer
  gui.cpp/.hpp            Tabbed menu (Counting/Manual/Bands/Display/Render)
  main.cpp                Mod entry, settings listeners, menu button
```

## Notes

- Antic's Counter is closed-source; this is an independent implementation
  derived from public changelogs and local config inspection. No proprietary
  code, assets, or binaries are reused.
- Mac/Android rendering note from Antic's changelog doesn't apply here — the
  renderer uses bundled per-platform FFmpeg binaries.
- Physics Sim is stubbed behind the setting; the threading model is in place
  for a real physics integrator.
