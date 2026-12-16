# Pax Imperia: Eminent Domain — native macOS port

A from-scratch reimplementation of *Pax Imperia: Eminent Domain* (Heliotrope Studios / THQ, 1997)
as a native Apple Silicon macOS app. It runs on the original game data, which you must own
([GOG](https://www.gog.com/game/pax_imperia_eminent_domain)); **no game assets are included in this repository.**

Status: early. Formats are decoded, and the original boot sequence (logos → intro) plays, followed by an asset browser.
The game itself is being reimplemented from reverse-engineering notes in [docs/FORMATS.md](docs/FORMATS.md).

## Improvements over the original
- Native arm64, Retina / high-DPI, resizable window and fullscreen, with nearest / pixel-art / smooth scaling.
- Movies use GOG's 24-bit AVI versions instead of the 256-colour Smacker files, upscaled 2×.
- Music can use the GOG soundtrack MP3s in place of the CD-audio OGGs.

## Build
```sh
brew install sdl3 cmake ninja ffmpeg innoextract
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build
```

## Import your game data
From the GOG installer or an extracted game folder, plus the GOG extras (soundtrack, AVI movies):
```sh
tools/import_assets.sh --gog setup_pax_imperia_2.0.0.12.exe \
                       --mp3 pax_imperia_ost_mp3 [--upscale 2]
```
This writes to `~/Library/Application Support/PaxImperium/` (`game/` original data, `media/` converted movies and music).

## Run
```sh
open "build/Pax Imperia.app"        # or: "build/Pax Imperia.app/Contents/MacOS/Pax Imperia" --skip-movies
```
Movies skip on any key or click. Browser keys: ←/→ image (Shift ×50), ↑/↓ archive, P/Shift-P palette,
A auto-palette, F filter, M next music track, ⌥⏎ fullscreen, ⌘Q quit.
`--archive Main --id 46000 --pal 1005 --shot out.png` renders one frame to a PNG and exits.

## Layout
```
src/res     II resource files      src/gfx    PPIC/CPLT decoding, 8-bit screen
src/media   movies & music (AVFoundation)
tools/      import_assets.sh, paxres.py (asset dumper)
re/ghidra   headless Ghidra export script
docs/       reverse-engineering notes
```

## Legal
This project contains no code or data from the original game. It is an interoperability
reimplementation and needs a legitimately purchased copy to run.
