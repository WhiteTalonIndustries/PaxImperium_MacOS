# Reverse-engineering notes

Findings about the GOG Windows release of Pax Imperia: Eminent Domain (v2.0.0.12, `Pax Imperia.exe`).
Function names like `FUN_004438c0` refer to the Ghidra auto-names (image base 0x400000).

## Executable
- PE32 i386, MSVC, ~750 KB code. 68 original source file names survive in assert strings
  (`D:\Pax2\Source\CombatShip.cpp`, …) and are the best guide for naming functions.
- Platform surface that the port replaces:

| Original | Used for | Port |
|---|---|---|
| DDRAW `DirectDrawCreate` | 640×480 8-bit palettized display | `gfx/Screen` (SDL3 texture, scaled) |
| MSS32 (Miles) | WAV effects, redbook CD music | `media/Music` (AVFoundation), SFX TBD |
| SMACKW32 | `_Movie/*.smk` | `media/Movie` (AVFoundation, MP4 from AVI) |
| WSOCK32 | TCP/IP multiplayer | TBD |
| CDRVHF32 / CDRVDL32 | imported by ordinal only, purpose unknown | TBD |
| USER32/GDI32/KERNEL32, `timeGetTime` | window, files, threads, timing | SDL3 / std |

## Boot sequence
`FUN_0045da60`: play `Mix_LOGOS.smk`, then `Pax2.smk`, then `FUN_0045e330` (front end).
The movie class (ctor `FUN_0044e7b0`) loads from `Movie\` then `..\Movie\`; the `PlayMovies`
preference skips every movie except `Pax2Credits`, `Pax2` and `Mix_LOGOS`.

## "II" resource file (`Image/*.img`, `Data/*Data`, `Data/pft*`)
Little-endian port of a Mac resource fork.
```
char[2] "II"; u32 type_count
  per type: char[4] tag (byte-reversed: "CIPP" = 'PPIC'); u32 n; n × {u32 id, u32 abs_offset}
payloads; size = next offset − offset
```
Types seen: PPIC (images), CPLT (palettes, PalData), RACE (GameData), HULL (HullData).
IDs can repeat (Main.img lists 2970 entries, 2969 unique).
`PrefData` is a different, GOG-written key/value format:
`"II" u32 count, {u16 len, name, u8 type, u32 value…}` (RedbookVolume, MidiVolume, VoiceVolume, …).

## PPIC — 8-bit RLE image (blitters `FUN_004438c0`, `FUN_00443b30`)
```
u32 palette_id   // always 1003 in every archive — not the palette actually used
i32 ox, oy       // always 0 so far
u32 w, h, data_size, reserved(0)
u32 row_offset[h-1]   // rows 1..h-1; row 0 at 0; relative to data start
data: b < 0xC0 → 1 px of b; b ≥ 0xC0 → (b − 0xC0) px of the next byte
palette index 1 = transparent (not written by the blitter)
```
`FUN_00443b30` is the same loop but writes a single colour for every opaque pixel (silhouettes/highlights).

## CPLT — palette
`u32 id; 256 × {u8 r, g, b}`; ids 1000–1015. Index 0 black, 1 transparent key, 255 white.
The game chooses the palette per screen; the main UI (Main.img 45000/46000) uses 1005.
Until the selection logic is reversed, the browser's auto-palette (`A`) picks the palette that
minimises adjacent-pixel colour difference.

## Screens and the main menu
- `FUN_0045e720(n)` is the screen switcher (0x00–0x15, one constructor each). After the intro the game shows screen 1.
- Screen 1 (`FUN_00441160`) is the main menu. A time-seeded coin flip (`FUN_00472eb0(2)`) picks the variant:
  view 31001 with background 30000 and palette index 15, or view 31000 with background 31000 and palette index 1.
  It also loads a 20-frame animated cursor starting at Main.img 270 or 170 (`FUN_0045ed60`).
- Palette index N means CPLT 1000+N (`FUN_0045c390`, table `DAT_004da308`).
- The menu plays music track 2 (`FUN_004415c0` → `FUN_00485620(2)`). The player confirmed this is the right menu music.
- The menu's click handler is `ListenToMessage` at 0x441340 (listener vtable 0x4bbf00, slot 1). Ghidra misses it
  because of the jump table. Each message is the ID of the button that was clicked:

| Button | Label | Action |
|---|---|---|
| 31100 | Single Player Game | `FUN_004416b0(1)`: show submenu |
| 31101 | Multiplayer Game | screen 2 |
| 31102 | Replay Introduction | play `Pax2.smk` |
| 31103 | Show Credits | play `Pax2Credits.smk` |
| 31104 | Exit Program | app vtable +0x38 (quit), message 10 |
| 31105 | New Game | screen 8 |
| 31106 | Load Game | `FUN_00441760(1)`: hide buttons, show save list 31108 + LOAD 31109 |
| 31107 | Previous Menu | `FUN_004416b0(0)` |
| 31109 / 31211 | LOAD | `FUN_00441880` (load the selected save) |
| 31110 | cancel | close the save list |

- Screen 8 (`FUN_004882e0`) is the new-game race-selection lab: view 11000, background Main.img 11000,
  palette index 3, cursor frames from 210. It has 35 children: buttons (8002), 24 × class 8037 (51 bytes,
  probably the race-tube hotspots), and others.

### VIEW record sizes (tentative, inferred from data)
Fixed sizes seen consistently: 8002 = 72, 8009 = 36, 8016 = 53, 8017 = 42, 8019 = 42, 8021 = 40, 8024 = 37,
8025 = 60, 8027 = 65, 8028 = 52, 8033 = 57, 8035 = 52, 8037 = 51, 8039 = 80, 8042 = 40.
Class 8200 (0x2008) varies in size and is probably a container with nested children. The outliers suggest
optional trailing data. To be confirmed by reading each class's serializer (as `FUN_0040c1c0` was for 8002).

## STR# — string lists (`Data/StrData`, 356 lists)
`u32 ?(0x3ED), u32 count, u32 byte_size, count × {u16 len, Mac Roman bytes}`.
List 31000 holds the main menu labels: Single Player Game, Multiplayer Game, Replay Introduction, Show Credits, Exit Program, New Game, Load Game, Previous Menu.

## pftN — bitmap fonts (`Data/pft8 … pft18`)
```
"II" u16 first u16 last u32 height
face 0: u32 ascent, glyphs[first..last]
face 1: u16 first u16 last u32 ascent, glyphs      (first = 0xFFFF → empty face; pft8 ends with one)
glyph:  u32 width; if width ≠ 0: u32 size, size bytes of 1-bpp MSB-first rows (height rows)
```
Face 0 is plain and face 1 is bold (pft18 has only bold). The game's font IDs (`FUN_004640f0`) are
0 pft9, 1 pft10, 2 pft11, 3 pft12, 4 pft14 and 6 pft8. Adding 0x80 selects bold.

## VIEW — UI layouts (`Data/ViewData`, 32 views)
A PowerPlant-style serialized pane tree. UI classes are registered by ID in `FUN_00472ff0(id, factory)`
(about 40 classes, 0x3EB–0x2008).
```
header: i32 class(8000), i32 background PPIC id, i32 x, y, w, h, i32 ?, i32 ?, u16 child_count
child:  i32 class, i32 id, i32 x, y, w, h, i32 visible, i32 enabled, …class data
```
Class 8002 (0x1F42) is an image-backed text button: 72 bytes total. Serializer `FUN_0040c1c0`.
```
+32 u8 ?          +33 u32 image (PPIC, background slice)   +37 u32 STR# list   +41 u32 STR# index
+45 u8 color      +46 u8 hover_color   +47 u8 ?   +48 u8 ?   +49 u8 align (1 = centred)   +50 u8 font id   +51 u8 ?
+52 i32 text_x    +56 i32 text_baseline (relative to the button)   +60 8 bytes ?   +68 u32 sound? (11000)
```
Other classes have different record sizes, which are not decoded yet.

## Movies
- `_Movie/*.smk` — Smacker, 256 colours, 640×288 (logos 640×480), 15 fps.
- `_MOVIES_AVI/*.avi` (GOG extra) — same cuts and frame counts, Indeo 5, 24-bit colour. Better colour,
  same resolution. `PAX2.avi` has ~14 junk packets after the last frame; ffmpeg warns, output is complete.
- macOS can't decode Indeo 5 or Smacker, so `tools/import_assets.sh` converts to H.264 MP4
  (default 2× Lanczos upscale).

## Music
- `MUSIC/TrackNN.ogg` = CD audio tracks 2–14 (4–12 min each); GOG's `winmm.dll` redirects redbook calls to them.
- GOG soundtrack `NN-Title.mp3` = the same pieces as shorter edits (1–4 min). Verified by envelope
  cross-correlation: MP3 `NN` ↔ CD track `NN+1` for all 13.

## Tooling
- `tools/paxres.py list|export FILE` — dump archives / export PNGs (pure Python).
- `re/ghidra/ExportDecomp.java` — headless Ghidra script that writes every function's decompilation to one C file:
  ```
  JAVA_HOME=$(brew --prefix openjdk@25)/libexec/openjdk.jdk/Contents/Home \
  $(brew --prefix ghidra)/libexec/support/analyzeHeadless <projdir> Pax2 -import "Pax Imperia.exe" \
      -scriptPath re/ghidra -postScript ExportDecomp.java $PWD/re/out/pax2_decomp.c
  ```
  (JDK 21 is rejected by Ghidra 12.) Output is gitignored: it is derived from copyrighted code.
