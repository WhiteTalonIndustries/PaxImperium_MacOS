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

- Screen 8 (`FUN_004882e0`) is the new-game "Species Selection Window": view 11000, background Main.img 11000,
  palette index 3, cursor frames from 210. Its panes:
  - 11020–11027: 8 animated specimen tubes (class 8037), frames Main.img 11100 + 20·n, 15 frames each at 30 fps
  - 11030–11038: hidden full-height animations in the centre (8037), probably the selected species
  - 11010–11017: hidden hotspots over the tubes (8021)
  - 11102/11103: ◀ ▶ arrows (8002) around 11100 (8028, species name); 11101 (8024) is the description box
  - buttons 11802 Stock, 11803 Custom, 11800 Accept, 11801 Cancel, 11104 Delete, 11105 Design
  - Behaviour (listener `FUN_00488610`): hovering a hotspot 11010+i sends message 11010+i → `FUN_00488c10`
    (select); sprite completion messages 11020–11038 → `FUN_00488dd0`. State machine (+0x1e4):
    0 idle → 1 tube i plays forward → 2 centre 11030+i plays forward → 3 shown (`FUN_004890a0` sets name 11100
    from species +0x38, description 11101 from +0x44). Another selection: 3 → 4 centre plays reverse → 5 tube plays
    reverse → 1 with the new tube. On entry the screen selects tube 0, plays music track 3 and loops sound 45000.
    Sounds (`FUN_00485940`): voice 20000+g on select, 20100 when shown, 20200+g on return, 9280+g tube;
    g = i − (i>0) − (i>3) − (i>6). States 6–8 are the custom-species path.
- Sprite runtime (`FUN_00409b40`): a sprite rests on its current frame until `FUN_00409aa0(start, loop)` (forward)
  or `FUN_00409af0(start, loop)` (reverse; start 0 = last frame). At the end it stops on the last frame (or loops)
  and broadcasts its pane id.

- Accept (11800, `FUN_00488720`): stores the chosen species in the new-game settings, plays 37100
  ("Species selected") and switches to screen 10. Cancel (11801, `FUN_00488840`) goes to screen 1.

## Game Setup — screen 10 (`FUN_00441da0`, view 10000, palette 5, cursor 50)
Listener `FUN_00442230`:

| Message | Control | Action |
|---|---|---|
| 10002 | Number of Stars spinner (20–100) | store the value; regenerate the universe preview (`FUN_00489e60`) |
| 10003 | Computer Opponents spinner (3–15) | store the value |
| 10004 | Difficulty spinner (1–5) | store the value |
| 10100 | START | `FUN_004423f0` |
| 10101 | CANCEL | screen 8 |
| 10102 | NEW UNIVERSE | `FUN_00489e80` (regenerate) |
| 10103 / 10104 | fleet arrows | fleet style −/+ (0–15, wraps) |
| 10105 / 10106 | flag arrows | flag −/+ (0–29, wraps) |

Panes: 10001 universe preview (class 10001), 10005 empire name (class 8017 is an *edit field*; its first
field is the maximum length, 15), 10006 fleet (class 10002), 10007 flag (class 10003). Spinner values,
fleet and flag are kept in preferences.
- Fleet (`FUN_0043b370`): ships `fleet·1000 + 1101 / 1301 / 1401` from **Combat.img**, left-anchored at
  x+15 / x+95 / x+180 and vertically centred, over two animated backdrop layers (not ported).
- Flag (`FUN_00435370`): `3000 + flag` from **Empire.img**, centred.
- Archive globals: 99bc Main, 99c0 Universe, 99c4 Planets, 99c8 Combat, 99cc Ships, 99d0 Infra,
  99d4 Advisors, 99d8 Tech, 99dc Empire, then Surface.
- Picture anchor modes (`FUN_0042f3f0`): 1 left / v-centre, 5 centre, 7 bottom-centre, 0xd right / v-centre, …

### Control classes used here
- **8025 caption** (`FUN_004477e0`): STR# text; style bit 1 = bold, bit 4 = shadow; align 0 / 1 / 2;
  baseline = bottom − descent; colour 10 when disabled.
- **8027 spinner** (`FUN_0040ab50` / `FUN_0040ac20` / `FUN_0040ae50`): parts are [left image][middle image]
  [right image] (+100 pressed, +200 disabled). Click steps ±1 with sound and sound+100, and holding repeats
  after 500 ms then every 25 ms. Dragging the middle scrubs the value. The value is drawn centred in pft9.

## Species templates — RACE (`Data/GameData`) and custom species (`Data/SpecData`)
One class (reader `FUN_00472730`, writer `FUN_004728f0`, defaults `FUN_004725e0`, cost `FUN_00472a70`):
```
u32 id, u16 len + name, u16 len + description, u32 portrait (0..17 → Advisors.img (n+1)·1000),
u32 temperature (160/130/100/70/40/10 = Very Hot..Very Cold), u32 tolerance (20/40/60),
4 × u8 atmosphere   (Carbon Dioxide, Methane Ammonia, Oxygen Nitrogen, Sulfur Dioxide)
5 × u8 physical     (Anaerobic, Subterranean, Psychic, Predator, Aquatic)
7 × u8 cultural     (Warrior, Scientist, Politician, Spy, Builder, Nomad, Merchant)
5 × s8 characteristics −5..+5 (Research, Reproduction, Construction, Espionage, Finance; shown 50%..150%)
5 × s8 research levels −1..+1 (Weapons, Shielding, Ship, Colonial, Space; shown Low/Normal/High)
```
- RACE resources prefix this with u32 class 7105; SpecData is `u16 'II'` followed by records.
- **Cost** (budget 10): atmospheres cost (count − 1) unless Anaerobic; physical traits cost 5/5/3/2/2;
  cultural traits cost 2 each; plus the sum of all 10 signed values. All 8 stock species cost exactly 10.
  A template over budget is reset to defaults on load.
- Stock species: Humans, Kar'Tsoran, Gorak, Yssla, Schreki, Tekari, D'naren, Kybus (tube order).

## Player Design Window — screen 9 (`FUN_00486970`, view 11300, palette 4, background 25000)
Listener `FUN_004873f0`:

| Message | Control | Action |
|---|---|---|
| 11301 | CANCEL | sound 37000, screen 8 |
| 11302 | CLEAR | reset to defaults |
| 11303 | ACCEPT | append to SpecData (`FUN_004879a0`), sound 36900, screen 10 |
| 11304 / 11305 | portrait arrows | previous / next portrait (wraps 0..17) |
| 11306–11321 | trait checkboxes | toggle |
| 11322–11331 | spinners | set the value |
| 11332–11337 | temperature buttons | radio |

- Unchecking the last atmosphere auto-checks its partner: CO₂↔Methane, Oxygen↔Sulfur (`FUN_00487280`).
- Anaerobic hides the atmosphere boxes and their cost column; Subterranean disables temperature and hides
  the marker (`FUN_00487ff0`). Marker x = 0x18b + (temperature + 75) × 0.6 (`FUN_00487780`).
- ACCEPT is enabled when cost ≤ 10 and name and description are non-empty. Name is at most 11 characters,
  description at most 512. A new design starts as "Unnamed".
- Spinners show text through a runtime STR# list (+0xc8): 11302 = percentages, 11301 = Low/Normal/High.
- The species screen's Design (11105) passes the current stock or custom species as the template.
  Stock/Custom (11802/11803) switch modes; the arrows cycle; Delete (11104) removes a custom species and
  rewrites SpecData. In custom mode the centre shows hologram 11038 (states 6 → 7 → 8).

### More control classes
- **8016 checkbox** (`FUN_0040d380` / `FUN_0040d260`): u32 STR# list, u32 index, u8 style, u8 font,
  u8 colour, u8 checked colour, u8 align, u32 image (+100 when checked), u32 sound. Toggles on mouse-down.
- **8028 readout** (`FUN_00447440`): u32 style, u32 align, u32 font, u32 colour, u32 shadow colour (stored in
  that order: 0x50, 0x58, 0x60, 0x54, 0x5c). Text is set at runtime.
- **8009 picture**: image chosen at runtime from an archive index (`FUN_00469bc0`: 0 Main, 1 Universe,
  2 Combat, 3 Ships, 4 Infra, 5 Advisors, 6 Tech, 7 Empire).
- Screens set their background explicitly (`FUN_004a4090`); it can differ from the view's own id.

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
Each character advances by its glyph width **minus 1**: the font's spacing byte (+0x24) is set to 1 by
`FUN_0043b5c0` and subtracted per character in both measuring (`FUN_0043b980`) and drawing (`FUN_0043bcb0`).

## VIEW — UI layouts (`Data/ViewData`, 32 views)
A PowerPlant-style serialized pane tree. **All 32 views parse to their exact last byte** with the table
below (`src/ui/View.cpp`).

How the layouts were recovered:
- Classes are registered with `FUN_00472ff0(class_id, factory)`. A factory returns `obj + k`, the stream
  interface. Its vtable is stored at `obj[k]`; slot 2 is the reader and slot 3 the writer.
- `re/view_classes.py` follows factory → constructor → vtable → reader and expands base-class readers.
  Readers Ghidra missed were decompiled with `re/ghidra/DecompAt.java`.
- Stream ops (offsets into the stream vtable): `+0x28` u32, `+0x2c`/`+0x30` u16, `+0x34` u8,
  `+0x1c` string (u16 length + bytes). `FUN_00443dc0` reads a point (2 × i32).

```
pane header (32 bytes): i32 class, then FUN_0045c4b0: i32 id, i32 x, y, w, h, i32 visible, i32 enabled
top level (FUN_004a3ce0): header (class 8000, id = background PPIC), u16 count, children, u8 ?,
                          u16 len + window name ("Species Selection Window", "Game Start Window", …)
8200 container (FUN_0044a540): header, u32 ?, u16 count, children (recursive)
8034 list (FUN_0042c8d0): header, u32 ?, u32 count, count × 29-byte items (FUN_00494090)
```
Bytes after the 32-byte header, per class:

| Class | Extra | Class | Extra | Class | Extra | Class | Extra |
|---|---|---|---|---|---|---|---|
| 8002 button | 40 | 8019 | 10 | 8031 | 24 | 8040 | 0 |
| 8009 | 4 | 8021 hotspot? | 8 | 8032 | 4 | 8041 | 20 |
| 8012 | 4 | 8024 text box? | 5 | 8033 | 25 | 8042 | 8 |
| 8016 | 21 | 8025 | 28 | 8035 | 20 | 9000 | 1 |
| 8017 label | 10 | 8027 | 33 | 8036 / 8038 | 0 | 9003 | 20 |
| 8028 | 20 | 8037 sprite | 19 | 8039 | 48 | 10002 / 10003 / 18001 | 1 |

The other classes (9002, 10001, 13002, 14001, 14900, 18002, 19500, 19600, 19650, 19800, 22001, 22002,
24001, 24002, 26001, 26002) are header only (0 extra bytes).

**8017 label** (`FUN_00492db0`): u32 (+0x50), u8 (+0x54), u8 font id (+0x59), u8 ×3, u8 (+0x55). Its text is set at runtime.

**8037 animated sprite** (`FUN_00409940`): u32 ? (0), u32 first PPIC, u32 frame count, u8 loop, u32 fps
(the reader stores 1000/fps as the frame delay), u8, u8.

**8002 button** (`FUN_0040c110`; writer `FUN_0040c1c0`), 72 bytes in total:
```
+32 u8 ?          +33 u32 image (PPIC, background slice)   +37 u32 STR# list   +41 u32 STR# index
+45 u8 color      +46 u8 hover_color   +47 u8 ?   +48 u8 ?   +49 u8 align (1 = centred)   +50 u8 font id   +51 u8 ?
+52 i32 text_x    +56 i32 text_baseline (relative to the button)   +60 8 bytes ?   +68 u32 sound? (11000)
```
Run the app with `--debug` (or press D) to see every pane outlined with its class and id.

## Galaxy generation (verified identical to the original)
`re/verify_galaxy.py` runs the original `FUN_00497e00` in Unicorn and compares it with the port. Stars,
types, planets (every random field), orbits and the lane graph all match for 20/35/50/100-star
galaxies. `re/verify_preview.py` does the same for the Game Setup preview (6 seeds × 100 stars).

- **RNG** (`FUN_00472e40` seed / `FUN_00472f30(n)`): `s = s·1103515245 + 12345; return (s>>16 & 0x7fff) % n`.
  There is one global generator.
- **New game** (`FUN_004423f0` → `FUN_0045e5c0` → `FUN_0043ebf0`). Settings record: +4 seed, +8 stars,
  +0xc opponents, +0x10 humans, +0x14 difficulty, +0x18 player. The game then switches to screen 11
  (view 22000, palette 0).
- **Universe** (`FUN_00497e00`, universe = game+0x1c):
  1. Seed. Each star: `x = r(450), y = r(450)`, rerolled until inside [20, 430] and not within 30 px on
     both axes of any earlier star (`FUN_0049cc50`; touching rectangles are allowed).
  2. Reseed; star types `r(7)`.
  3. Names: `r(102)` until unused → STR# 1000.
  4. Per star (`FUN_0047a030`): `count = r(3) + 2 + r(3)` planets, all **constructed first** (each
     constructor: `r(20)`, then 18 moon orbits `r(5)+20, r(3600)·0.1°, 25/radius, r(100)<30 → retrograde`)
     and pushed on the front of a list. Then `count` distinct slots `r(6)`. Ascending slots are set up
     from the list head (`FUN_0046a3d0`): temperature `(type − slot + 3)·25`; class `4` if temperature < 1
     and `r(2)`, else `r(3)+1` (class 4 in slot 1 → 3); `r(5)+1`; moons `r(class)`; atmosphere 5 for
     gas giants else `r(5)`; orbit `r(3600)·0.1°`, speed `50/radius`, `r(100)<30` → retrograde; then
     `Σ r(3)` over moons and `r(5)+1`. Orbit radii by slot: 38, 64, 90, 116, 152, 178.
  5. Lanes (`FUN_00498970`): every pair with distance `(int)sqrt`, sorted with the MSVC `qsort` (ported to
     keep tie order), then Prim's MST (rescan from the start after each accepted edge). Gates are filled
     from the back on A and at the first free slot on B (`FUN_0047a320`).
  6. Gates sit 175 units from the star centre at the `atan2` angle towards the destination (`FUN_00498240`).
- **Images**: system-view star `Universe.img (type+100)·50`; map and preview dot `2000 + type`; planet
  `Planets.img 300001 + atmosphere·10000`; gas giants 400001 (401001 when colder than −25).
- **Preview** (class 10001, `FUN_00489eb0` / `FUN_00489da0`): the same placement for 100 stars, showing the
  first N. Its initial seed is time-random < 25000; NEW UNIVERSE uses `r(10000)`.

## New game: empires and home systems (verified identical to the original)
`re/verify_newgame.py` runs the whole original `FUN_0043ebf0` in Unicorn: the game's own resource managers
(`FUN_0043fec0` GameData, `FUN_00444ba0` HullData, `FUN_004919e0` TechData, `FUN_0048b230` StrData) load the real
files through emulated `CreateFileA`/`ReadFile`, after the stream classes are registered (`FUN_0040d540`) and the
tech category table is built (`FUN_004737e0`). It compares the generator state after the universe and at the end,
every empire's flag, fleet style, species climate, home star and planet, and the number of first contacts, for 9
setups (20–100 stars, 3–15 opponents, difficulty 1–5, all species).

1. `FUN_0043efc0`, right after seeding: for each AI, `r(8)` species (GameData RACE by index), `r(16)` fleet style,
   `r(30)` flag, `r(30)` name (STR# 46000, rerolled until unused), then the flag and fleet style are rerolled until
   unused (the human's are taken). Empire objects: human class 0x1bbf (0xfd8 bytes), AI 0x1bbe (0x10b0).
   The AI then designs its starting ships and attitudes are rolled (`FUN_0046d7a0`) — not ported; the universe
   reseeds, so nothing later depends on them.
2. Universe (`FUN_00497e00`). The gate constructor (`FUN_004a50f0`, called when `FUN_0047a270` sizes each star's
   gate array, star by star) rolls `r(45)`: its animation frame of Universe.img 8000.
3. `FUN_004987c0`, per empire in order:
   - home star `FUN_00498520`: d = stars / empires (int, min 2.0); 10 rounds × 10 tries of a random free star
     whose jump distance (`FUN_004981b0`, BFS over the lanes) to every taken star is ≥ d, relaxing
     d = max(2, (d − 2)·0.1) after each failed try; then 10 tries with d = 2; then any free star.
   - home planet: the first with minimal |t − T + tolerance| (T, tolerance = species climate).
   - `FUN_004983f0`: class 3, +0x204 = 5, +0x1e8 = 2, one orbit step, atmosphere = the first the species breathes
     (anaerobic: gas → 3, else unchanged), temperature = T, value +0x208 = 11 (AI) or 11 − 2·(difficulty − 1).
   - `FUN_0046f4f0`: AI only, two `r(100)` (ship design options); colony + a type-5 system record (`r(10)` in its
     id, `FUN_00469030`); contact check (`FUN_00479810`); fleets orbiting the home planet at radius 30 with
     `r(3600)·0.1°` and `r(100) < 30` retrograde (`FUN_00499fc0`): human 2 fleets (difficulty 5/4–3/2–1 → 0/1/2
     ships of category 2, then one category-0 ship), AI `difficulty` fleets of one category-2 ship.
   - The player's home star and planet become the selection (universe +0x9c54 / +0x9c58).
- **Contacts** (`FUN_00479810`): founding a colony checks every star one jump away; any other empire present there
  with relation 200 (never met) goes to relation 1 both ways, and each is notified (+0x84; for the player
  `FUN_004704f0`: a message and `First Contact.smk`). Happens at setup when home stars are neighbours.
- **Star knowledge** (star +0xb8 + 4·empire, `FUN_0047a6f0`): 0 unknown, 1 seen before, 2 observed (a colony or
  fleet there, `FUN_00479540`; allies share; psychic species always 2). Recomputed while the game runs
  (`FUN_004795b0`).
- **Date** (game +0x14): u32 year 2100, u8 part; shown "%i.%d" with part / 10 (`FUN_00440a30`).

## The bridge — screen 11 (`FUN_00449c80`, view 22000, palette 0, cursor 0xbe)
Music track 14, ambience 45100 looped. Listener `FUN_00449e20` (3001 = pointer entered a hotspot, 3002 = left):

| Hotspot | Station | Screen | Key (app command, `FUN_0045dc70`) |
|---|---|---|---|
| 22008 | Sector Display (the map) | 12 | F2 (301) |
| 22002 | Research | 13 | F3 (302) |
| 22006 | Planetary Surface | 14 | F7 (306) |
| 22005 | Ship Design | 15 | F8 (307) |
| 22004 | Domestic Policy | 16 | F5 (304) |
| 22001 | Fleet Command | 17 | F4 (303) |
| 22003 | Foreign Affairs | 18 | F6 (305) |
| 22007 | Game Options | 19 | Esc (308) |

F1 (300) is the bridge itself. Entering a station sets its hologram's (22201–22207, class 8037) image offset
(sprite +0x84) to +50 — the highlighted frames — and its caption (22101–22107) appears after 100 ms. 22109 is the
date readout; 22009 (class 22002, `FUN_0044cd60`) is the event message line: the current message's text in pft10,
colour by message type 0x7e / 0xb2 / 0xe0, clicking runs the message's action. Hidden spots 22500 / 22501 left and
right of the screen count clicks (resetting each other, past 20 back to 12); from 12 the picture 22502 shows
Empire.img 9988 + n (left) or 10988 + n (right).

### Class 9000 — galaxy map (`FUN_004549d0`; draw `FUN_00455660`)
Mode +0xa4: 0 galaxy (`FUN_00455af0`), 1 star system (`FUN_004556d0`). +0xb4 = bridge style, +0xa8 = large style.
Galaxy → pane: `local = size · g / 450` (system view: 441). Drawing order: selection marker (Infra.img 1050+f, bridge
1100+f, large 1000+f, centred on the selected star, f = 0..9 advancing each redraw); lanes of every star the player
knows, colour 0x17 (bridge 0x1d), then the selected star's in 0x16 (bridge 0x52); stars (`FUN_004898a0`);
hover label. Star icon (`FUN_0047a930`, Universe.img, +100 on the bridge): unknown 20000, seen 20009, observed
20010 + t or 20020 + t if the player owns a planet there, t = the worst attitude of other owners towards the player
(< 1 → 3, 1..3 or 200 → 2, 4..6 → 1). Fleet overlays at observed stars: 20030 own, 20031 relation 4..6,
20032 1..3 or 200, 20033 < 1. Hover (`FUN_00455180`): nearest star within 40 units (`FUN_00499430`); after 400 ms
its name in pft10 (large: pft14), 2 px right of the star, kept inside the pane; colour 0x16 / 0x52 if known,
0x10 / 0xb3 if not. Click selects the star; double-click selects it and opens screen 12 (`FUN_004555d0` state 5).
The pane redraws every 40 ms (+0x78, `FUN_00454d50`); each redraw advances the marker one frame.

**System mode** (`FUN_004556d0`, the selected star). System space is 441 × 441 with the star at (220, 220);
pane = `trunc(size · s / 441 + 0.5)` per axis, so orbits come out as ellipses. Objects are 40 × 40 boxes around
their position (`FUN_00499f90`); positions are `trunc(centre + r · cos/sin)` (`FUN_0049a0a0`). Drawing order:
1. Background Universe.img `1 + star index % 7` (441×261; large style only, `FUN_004565e0`).
2. Unknown star: "Unexplored", pft12, 0x19, right-aligned at (right − 2, top + 31).
3. Star (`FUN_004898a0`): Universe.img `(type + 100)·50 + f`, f 0..14 every 100 ms (small style +1000: not in the archive).
4. If known: gates (`FUN_004a53c0`: Universe.img 8000 + f every 66 ms; idle gates skip 8..36, so they are a dot
   until +0x8c starts the full 0..44 vortex; selected: destination name pft10 centred 16 below, 0x16 / 0x19 unknown),
   planets (`FUN_0046adf0`: Planets.img `image + rotation + 20·trunc(norm(angle − 5) / 10)`, rotation 0..19 every
   125 ms, 720 frames = 36 light directions × 20; owner's flag Empire.img 6000 + flag at (−15, −15) top-left when
   observed; moons Universe.img 28 at `planet + r·cos/sin(whole degree)`, one orbit step per redraw; selected: name
   pft9 centred at y + classValue / 2, colour by attitude 0x12 / 0x10 / 0x16, else 0xff), then if observed
   fleets (`FUN_00436230`: Infra.img `(fleet style + 1)·50 + heading`, flag at (−15, −15)).
   Small-style icons: planets 20054 + {own 1, 4..6 → 2, 1..3 → 3, < 1 → 4}, gates 20059, fleets 20060–20063 — none
   of these are in the shipped Universe.img.
5. Star only seen before: every other row of the pane in 0xb5 (`FUN_00442b70`).
6. Star name, pft12, right-aligned at (right − 2, top + 15), 0x16 (0x19 unknown).
7. Marker (`FUN_00456280`) on the selected object if it is at this star (`FUN_00454f40`), else at the pane origin.

Click (`FUN_00455320` → `FUN_00479260`): in a known system the nearest of fleet / planet / gate / star whose box
holds the point becomes the selection (universe +0x9c58, `FUN_00499300`).

Draw anchors (`FUN_0042f3f0`): 5 centred, 10 top-left, 11 bottom-left, 7 bottom-centre, 13 right-middle, ….
Fonts: `DAT_004da350` pft10, `354` pft11, `358` pft12, `35c` pft14.

## Sector Display — screen 12 (`FUN_0049a760`, view 13000, palette 5, cursor 0x32, music 14)
Setup `FUN_0049a920` / `FUN_0049a980` / `FUN_0049ab70`; listener `FUN_0049ac60`. Pane 13100 (441×261, large style)
shows the selected star's system and 13101 (266×134) the galaxy: empire +0x52c is 1 after a new game
(`FUN_0049b590`). 13102 SWAP VIEWS (`FUN_0049b540`) would exchange them, but the button is hidden and disabled in
the view and nothing shows it. 13103 GOVERNOR. Left panels by the selection type (`FUN_0049bde0` →
`FUN_0049b5c0`): 13800 planet (13803–13806 values for STR# 39000 rows), 13920 lists, 13104; command icon groups
13200 / 13220 / 13230 / 13240 (STR# 13000: Main Control, Zoom In/Out, BUILD, DELETE, …) — not ported yet.

### Command icons (class 8039, ctor `FUN_00409150`, reader `FUN_00409380`, draw `FUN_00409560`)
Child pane rects inside a class 8200 group are in view coordinates, not relative to the group (13200 and its
icons are all at 452,303; 31108's child 31109 likewise). Class 8039 is the 8002 button (same 40 data bytes:
picture +1, sound +36; the second point +28/+32 is the icon offset) plus u32 first icon image and u32 frame count.
Draw: Main.img picture (+100 while pressed), then Main.img first+frame at the offset. Hit test: the picture's
opaque pixels (`FUN_00409450`). The icon animates only while the mouse is over it (66 ms a frame, back to the
first frame on leaving); entering / leaving sends 3001 / 3002, which put the icon's name (STR# 13100) in
13105 (`FUN_0049c670`). Groups by selection (`FUN_0049bde0` → `FUN_0049b5c0`):
- star: 13600 (no icons).
- planet 13200: 13201 EXAMINE PLANET (→ screen 14) always; 13202 colonise when there is no colony and the
  player has a fleet with ships at the star; for the player's colony 13204 ABANDON PLANET, 13203 BUILD A SHIP
  (Shipyard, not building, nothing damaged), 13207 BUILD (not building, some structure buildable: TECH of the
  type, count < 5 and < its +0x48), 13206 repair (building or a structure under 100 %), 13205
  SCRAP/DOWNGRADE ORBITAL (any structure). A new game's home colony shows 13201, 13203, 13204, 13205.
- 13205 → 13240: one icon per structure the colony has (13241–13246 = Battle Station, Fighter Base, Missile
  Base, Minefield, Fleet Academy, Shipyard) → dialog 26. 13207 → 13230: the same order for buildable types.
- fleet 13220: for the player's fleet 13221 EXAMINE FLEET (→ screen 17), 13222 MOVE, 13223 ATTACK, 13224
  INTERDICT, and 13225 COLONIZE PLANET if it has ships. MOVE / ATTACK / COLONIZE set the map cursor mode (+0xb0
  = 1 / 2 / 3, `FUN_00454d90`).

### Governor panel 13800 (GOVERNOR, message 13103)
GOVERNOR toggles: with 13800 showing it restores the selection's panels (`FUN_0049bde0`); otherwise, unless empire
+0x4f0 is set, `FUN_0049b5c0(0x35e8)` shows 13800, 13600 and 13105 and hides 13104 and the icon groups. A class 8200
group's leading u32 (+0x48) is a Main.img picture drawn behind its children: 39500 for 13800 (171×425), 13001 (the
empty icon cells) for the icon groups. `FUN_0049c0f0` fills it: 13802 (class 19800, `FUN_00469860`) shows the
player's officer of type 5 for the star (`FUN_00469840(5, star, 0)` → `FUN_0046df50`: the empire's +0x708 list,
role +0x34, star +0x2c) as Advisors.img image + (variant+1)·50, centred (every officer has pictures +50 and +100);
13803–13806 its ratings 2, 0, 1, 3 (`FUN_00469580`, ×100 truncated, + STR# 109/2 "% ") beside Domestic / Research /
Espionage / Fleet (STR# 39000/0–3); 13811 "Governor of " + star + " sector" (STR# 83/5, 83/6). 13801 FIRE (0x35e9)
dismisses the governor — not ported yet.

Officers (`FUN_00469030(role, star, empire)`): image (species portrait + 1)·1000 + rand(10); a governor (role 5) is
rated 0.02 in all four (0.04 for Politician species, cultural trait 2), a specialist (roles 0–3) (rand(5) + 6)·0.01
in its own field (+8 for Politicians). Each empire object starts with specialists 0–3 (`FUN_0046e670`, before the
universe reseed; an AI's starting ship designs, FUN_00406xxx, roll in between, so only the player and the first AI
are reproduced exactly) and a governor of its home system (`FUN_0046f6f0`).

### Info panel 13104 (class 19650, `FUN_0049ce70`; draw `FUN_0049cfb0`, click `FUN_0049d090`, idle `FUN_0049cef0`)
Redrawn every 100 ms; frame +0x58 runs 0..31 for a planet, 0..19 for a star. Main.img 13012 is drawn last at the
bottom-left (anchor 11). Colours by the owner's relation to the player: own 0x16, 200 (unmet) 0xff, <1 0x12, <4 0x10,
else 0x16. Coordinates are relative to the pane (L, T, B).
- **Star** (`FUN_0049d860`): unexplored → STR# 83/7 pft10 centred at T+30. Otherwise one 66-px row per planet, pft9:
  Planets.img image+20+frame centred (L+22, T+24); owner flag Empire.img 1000+flag centred (L+46, T+18) when colonised
  and observed; name (L+36, T+38); "pop/max" (own) or "--/" + capacity (`FUN_0046dea0` for the player's species)
  right at L+128; Main.img 17001+habitability (17017 gas giant) centred (L+138, T+34); richness STR# 14001
  [trunc(wealth−1)] right at (L+146, T+18). Gas giants get no figures. A click on a row selects that planet (not gas giants).
- **Planet** (`FUN_0049d2a0` + `FUN_0049e390`): surface Universe.img 22120+atmosphere at (L, B) anchor 11; for an
  observed colony the structures (Universe.img, anchor 11, count in pft10, a 30×3 health bar Combat.img 20002/20003):
  Battle Station f+(n+119)·100, Fighter Base f+(n+169)·100, Missile Base f+(n+129)·100, Minefield ten × f+(n+149)·100
  on a diagonal, Shipyard f+16000, Fleet Academy f+14000. Then name pft11 (L+22, T+15), habitability icon, STR# 14000
  rows (Wealth, Population, Income, Espionage, Research, Construction, Strength) with figures right-aligned at L+148,
  "--" for colonies not the player's; population bar (L+6..L+114, T+57..62). Income is `$` + output·10 − expenses.
  Not ported yet: the city lights (improvements), Strength (`FUN_00468bc0`, needs component designs), the build line at T+164.
- **Fleet** (`FUN_0049de80`): name pft10 (L+6, T+15), Main.img 13010 + "nX", Speed / OP Level / Strength (STR# 20000
  6–8), Jump Range / Ships (STR# 21000 9, 12). Name and figures need ship designs — not ported yet.

The home colony (planet +0x210) starts with maximum population 40 = population, growth 0, outputs 0, allocations
50/50/50/50 and 1, and two structures: Fighter Base (design 15, 1500 hp) then Shipyard (design 10, 500 hp).

## Sounds
- `FUN_00485940(id, loop)` plays a sound by numeric ID through Miles. IDs below 33000 use the effects volume
  (`DAT_004d27a4`); 33000 and up are voices (`DAT_004d27a0`).
- IDs map to files through a hard-coded switch, `FUN_00485f70(id, char *out)`. `re/emulate_sound_table.py` runs
  that function in Unicorn for every ID 0–65535 and recovers all **124** entries. They are generated into
  `src/media/SoundTable.inc`, and all 124 resolve and load (`--sound-check`).
- The paths' case differs from the files on disk (`Sound\Species\Selects\Flselect.wav` vs
  `SPECIES/SELECTS/FLSELECT.WAV`), so the port resolves them case-insensitively.
- Buttons (class 8002, `FUN_0040c270` / `FUN_0040c310`): mouse-down plays the button's sound (usually 11000
  `Btnin`). Mouse-up over the same button plays sound+100 (11100 `Btnout`) and only then broadcasts the
  button's message. Releasing outside cancels.
- Species window: select 20000+g, front lock 20100, return 20200+g, back lock 20300+g (the code computes it as
  pane − adjustments + 9280), ambience 45000 (looped). Here g ∈ 0..4 is the tube's position (far-left … far-right).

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
- `re/ghidra/DecompList.java` — decompile a list of addresses, creating functions where Ghidra had none (used to
  recover the ~900 methods reachable only through vtables, and `func_0x…` call targets).
- `re/pax_emu.py` — shared Unicorn harness (heap, imports, file I/O, RNG log). Needs `.venv` with pefile, unicorn.
- `re/ghidra/ExportDecomp.java` — headless Ghidra script that writes every function's decompilation to one C file:
  ```
  JAVA_HOME=$(brew --prefix openjdk@25)/libexec/openjdk.jdk/Contents/Home \
  $(brew --prefix ghidra)/libexec/support/analyzeHeadless <projdir> Pax2 -import "Pax Imperia.exe" \
      -scriptPath re/ghidra -postScript ExportDecomp.java $PWD/re/out/pax2_decomp.c
  ```
  (JDK 21 is rejected by Ghidra 12.) Output is gitignored: it is derived from copyrighted code.

## Ship build list 13920 (sector panel mode 0x3660)

Opened by 13203 BUILD A SHIP. Shows 13920 + 13600, hides 13104/13105 and the icon groups;
a map click re-selects and returns to the normal panels.

- Group 13920: Main.img background 13003. 13921 planet name, 13924 column header (class 8034:
  u32, u32 count, 29-byte items {u16 list, u8 idx, u8 align, i32 x,y,w,h (view coords), font +26, colour +28};
  STR# 20004 TYPE/NAME), 13922 rows (14 px, code at x+5, name at x+40, pft10, selected = empire
  +0x548 colour 0x1c, else 0x9f), 13923 scrollbar (track +50, arrows +200), 13925 design view,
  13927 BUILD SHIP (STR# 20000/39), "Build how many?" STR# 13920/0. Double-click on a row = 14022.
- Design view: Combat.img ship (category + (fleetStyle+1)*10)*100 + frame+1, 32 frames at 66 ms;
  title code+" "+name pft11 colour 0x45; labels STR# 21000 indices 0,1,9,4,13 then 10,11.
- Designs: empire +0x568, 100 slots; design +0x8 name, +0x14 code, +0x60 category, +0x64 hull,
  +0x98 empire. Human start (FUN_0046d950): Scout/Destroyer/Transport (STR# 26000/27..29),
  code = STR# 20005[cat] + per-category count (+0x770): SC0, DD0, TN0. Empire +0x548 = 1.
- Stat values (FUN_0047d0e0 colonize, 47cbb0 jump, 47d7d0 speed, 47c6e0 strength, 47d210 cost,
  47c520 maintenance, 47d5c0 hp) need hull/component data and are not ported yet.
