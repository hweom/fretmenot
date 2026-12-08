# FretMeNot

Formerly BeatTab. Existing songs with a `beattab 1` header still load.

A guitar-mounted performance reader built around **section → bar → beat**.
Lyrics annotate musical time; whitespace never encodes timing.

Milestone 1 is ready for notation and UI evaluation. It includes a dependency-free
C++17 core, file-backed library, and native SDL2 simulator with a **480 × 800 portrait**, 1-bit framebuffer for the Xteink X4 Pro. **No firmware is built or flashed.**

## Run

macOS (Xcode command-line tools and Homebrew):

```sh
brew install sdl2
cd ~/code/fretmenot
make
make test golden
make run
```

Linux (Debian/Ubuntu): `sudo apt install build-essential libsdl2-dev`, then the
same `make` commands. The test suite needs only a C++17 compiler and Make.
Run commands from the repository root.

```sh
./build/fretmenot --search 'Amber'        # original folk-style example
./build/fretmenot --search 'tab'          # filter title/artist, then N/B to browse
./build/fretmenot --library /path/to/songs
make validate                          # scan and report file:line diagnostics
make sanitize                          # address + undefined-behavior checks
make snapshots                         # 40 deterministic PGM renderings in build/
./build/fretmenot --snapshot build/song.pbm
```

The simulator opens at the panel's native 480 × 800 size, with Retina support.
Press **Tab** to show or hide the lab controls beside the panel. The panel is rendered pixel-for-pixel;
your OS display scaling and physical monitor size are not a real device's DPI.
Its surrounding shell is schematic, not a dimensionally certified enclosure.

## Controls

| Input | Action |
| --- | --- |
| Tab | Show / hide the lab sidebar |
| Up / Down | Physical page keys: previous / next bar |
| P | Physical power: simulated sleep / wake |
| Space, or tap PLAY/PAUSE on panel | Play / pause |
| R, or tap RESTART | Restart |
| Left / Right | Previous / next section occurrence (desktop shortcut) |
| + / - | Tempo multiplier, 25–200% |
| 1 / 2 / 3 / 4 | Compare bars per row |
| L | Lyrics below, inside, or aligned to timeline |
| F / U | Full / partial refresh |
| G | Ghosting: off, 18%, 40% |
| [ / ] | Front-light brightness |
| N / B | Next / previous matching song |
| F5 | Rescan manually edited files; report invalid songs in terminal |
| Escape | Quit |

Up/Down and P simulate the two case-side keys and power. Click a bar to seek. The footer provides touch-accessible playback/navigation. Other
keys are explicitly desktop development conveniences, not invented hardware.

## Song example

```text
fretmenot 1
id "my-song"
title "My song"
artist "Me"
key "Am"
tempo 120
time 4/4
capo 2

section "Verse"
| <Am> +0.5 Count a steady rhythm
| <C> {tab 5 3 1} +2 <G> {tab 6 3 1}

play "Verse" 2
```

Beat positions are **1-based**; `5/2` means beat 2½. Tempo is always **quarter
notes per minute**, so a 6/8 bar at 120 lasts 1.5 seconds. Use `+0.5` to advance half a beat or `@3` to jump to beat 3. Chords and
lyrics share that cursor. Tab events use `{tab STRING FRET DURATION}` at the
cursor; string 1 is high E. `+1/8n` advances an eighth note in any meter. See
[the full format specification](docs/FORMAT.md).

Add optional `capo 2` to a song's header for a top-right capo pictogram and fret
number. Omit it to hide the indicator; `capo 0` explicitly means no capo. Values
0–24 are supported. Chord shapes and tab frets are not transposed automatically.
Amber Road demonstrates capo 2.

## What's included

- Parser, normalized exact fractions, deterministic serializer, bounded repeat expansion.
- Recursive `.song` scanning, stable IDs, duplicate detection, title/artist search,
  artist/title ordering, and source diagnostics. Song files remain authoritative.
- 13 synthetic fixtures covering all requested musical cases and 3 original examples;
  no copied commercial lyrics or tabs.
- Headless layout, packed monochrome raster primitives, timeline-driven playback,
  current-bar highlighting, touch and button action routing.
- Partial/full refresh requests with BUSY latency, coalescing, ghost retention,
  simulated full-refresh flash, front light, and refresh counters.
- Unit tests, sanitizer checks, and 40 golden framebuffer hashes.

## Evaluation boundaries

This is an exploratory **Milestone 1**, not the full Phase 1 product. Favorites,
setlists, recently played, live filesystem watching, a device song browser, tap
tempo, lyric range syntax, and polished typography remain deferred. Search is a
launch argument; F5 reloads files. There is no database server or network access.

Refresh delays (800 ms full / 160 ms partial) and ghosting are **illustrative**,
not measured device waveforms. The renderer uses black and white only; optical
gray in the simulator represents residual ink, not a verified grayscale mode.
The model and current Noto Sans renderer support UTF-8 Latin-1, basic Cyrillic and common punctuation.
Long/dense content is clipped with ellipses; notation needs evaluation before
adding sophisticated collision handling. Tab durations are retained in the model,
but this first cheat-sheet renderer prints fret onsets, not full rhythmic notation.

[Architecture and decisions](docs/ARCHITECTURE.md) ·
[Hardware research and unresolved questions](docs/HARDWARE.md) ·
[Evaluation checklist](docs/EVALUATION.md)

Lyric placement defaults to **Timeline**, which aligns phrases to their beat
positions (for example, `| +0.5 Enter here`). Press **L** to compare
left-aligned Below/Inside layouts; those modes do not show timing offsets.
**F5** reloads the song while retaining the selected lyric layout and bars per row.

The simulator opens in portrait with **one bar per row**, with row heights fitted to their content. Its desktop window never shrinks below native panel size; the optional lab
sidebar expands the window without shrinking the panel. Resizing keeps touch targets aligned; F5 keeps the selected bar count.

The panel resolution is confirmed by the [ExplorInk X4 Pro hardware report](https://explorink.com/hardware/xteink-x4-pro/): 800 × 480 native, rotated to 480 × 800 portrait. Desktop resizing uses integer scaling and letterboxing to keep bitmap strokes even.

All bundled songs use the compact notation. Legacy files still load. To convert
additional files with backups and musical-equivalence checks, build
`make build/convert-songs` and run `./build/convert-songs /path/to/song.song`.

The default single-bar layout uses a compact chord strip and thin bar boundaries,
leaving each full-width row as much room as its lyrics need. Beat offsets remain visible in
Timeline mode. Press 1 to return to this layout after comparing 2/3/4 columns.

Text uses Noto Sans glyphs rasterized separately at each size, with proportional
wrapping and monochrome output. Printable Latin-1, basic Cyrillic and common
punctuation are supported. Normal builds need no font library; see
[font provenance and regeneration](assets/fonts/README.md).

Single-bar rows have an eight-pixel gap. Chord-only bars stay short; lyrics use
the same 20px font and 24px line spacing, with row height based on actual wrapping
and beat offsets. Notes and tablature reserve their own space. Pages fit as many
complete rows as possible; navigation and tap targets use those same boundaries.

To open your personal library (currently `~/Documents/fretmenot/`):

```sh
cd ~/code/fretmenot
./build/fretmenot --library ~/Documents/fretmenot
```

## Vocal practice annotations

Use `fretmenot 2` to put sung pitches and vowel timing directly into lyrics:

```text
| <Am> W[e](C3 @2) s[ai](D3)l h[o](E3 @3)me
| <F> St[a](C4 @1 dur=1)y[](B3 @2 dur=1) @3 <G> with m[e](A3 @4 dur=1)
```

`[vowel](pitch @beat)` pins a vowel; omit `@beat` to space it evenly between
pins, or use `+0.5` relative to the previous explicit cursor. `dur=` is optional
and never advances the cursor. Empty `[]` continues a vowel over another note;
add `tie` for an adjacent same-pitch hold. The e-ink app uses the lyric anchors
but hides sung notes. Existing v1 songs still load. See [the format guide](docs/FORMAT.md#inline-vocal-anchors-version-2)
for spacing, duration, continuation and serialization rules. PDF generation is
not implemented yet.
