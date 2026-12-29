# gd2-window-counter

Independent implementation of a Geometry Dash 2.2091 frame-window counter for Geode.

## Feature parity target (vs Antic's Counter beta.21)

### Counting
- Accuracy presets: **Balanced / Accurate / Absolute** (shifted tiers per beta.19)
- CBF (subframe) counting mode with configurable input Hz
- Dependent Pair Search (Absolute), past-input depth slider (0–5)
- Check Window Edges — retime-aware edge widening (beta.17 fix)
- Spam Clearance + WAVE spam corridors (beta.18 fix)
- Doubleclick fix, last-tick input exclusion, dash-orb release rules
- Ship releases always counted; orb-aware robot release skip
- Ship steering analysis + Deep Ship Sim (requires Physics Sim)
- Count Range %, count-from-start, joint/entry sweeps, isolated shifts
- Sawtooth CBF detection, auto-applied comments, uncertain `?` notation
- Notation compression (`!(N)` runs) for swifts/multiclicks

### Manual tab
- Placeholder 1f windows per input (beta.17 feature)
- Graph zoom slider (beta.18), input delete for scrubbing releases (beta.18)
- Subtick/subframe stepping, loop with delay, speed control
- Text scale, manual start %, move ticks/subticks

### Bands / Display
- Tiered band system with separate marker colors (beta.19)
- Reveal Bands — hide until first input passed (beta.21)
- HUD readouts: bands, precision %, CBF Hz, timing
- Wide Window Precision vs banded precision (beta.19)
- Font picker supporting level-editor fonts + .otf/.ttc/.otc import (beta.18)
- Watermark, comments w/ hold+fade, leg trail + sim trail
- Layout Mode toggleable mid-level; Skip Decoration auto-restore

### Performance
- Parallel workers, Spare RAM low-priority instances (beta.18)
- Adaptive frame budget, step batching, turbo budget
- Physics Sim on separate threads (beta.21, experimental)
- ~1.5x speed improvements, moving-object handling

### Replay / formats
- Echo v4/v5/v6, .gdr2 (GD macro), .tcm (Eclipse), .slc
- 2P macro support with Flip 2P Controls
- Disable Start Positions handling

### Sound
- Default pack + Antics pack (NaN-style window sounds) + custom
- Per-tier sounds, swift/multiclick variants, volume control

### Render
- FFmpeg MP4/MKV/WebM, configurable codec (AMF/NVENC/x264)
- Resolution/FPS/bitrate, fades, after-end, audio mix
- Bundled per-platform ffmpeg binaries

### Persistence
- JSON session save/load, CSV/JSON export
- Autosave on death/finish, per-level session files

## Build

```powershell
geode sdk install --game-version 2.2091 --platform win
geode sdk load .
geode sdk build
```

Output: `gd2-window-counter.geode` — install via Geode or copy to the mods folder.

## Legal

This is an independent implementation. It does not contain or reuse Antic's
proprietary code, binaries, textures, fonts, or sound files. Feature names
and behavior were derived from public changelogs and local config/session
inspection only.
