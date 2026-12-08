# FretMeNot song format, experimental versions 1 and 2

Files are UTF-8 `.song` text. Metadata and section declarations are line-oriented;
bar lines use the compact time-cursor notation below. Blank lines and full-line
`#` or `//` comments are ignored. Diagnostics report path and original 1-based
source line, including when several bars share a line.

Metadata strings use double quotes and backslash escaping. Lyrics on bar lines
are unquoted: apostrophes and quotation marks are ordinary lyric punctuation.
The previous `bar` / `chord` / `lyric` / `note` / `tab` commands remain readable,
including in files that also contain compact bars. Serialization now writes
compact bars with the `fretmenot 1` header. The original `beattab 1` header
is still accepted, so existing libraries do not need conversion.

## Header

First non-comment line: `fretmenot 1` or `fretmenot 2`. Version 2 adds inline
vocal anchors; version 1 and the old `beattab 1` remain supported. Exactly one of each metadata field must
precede all sections:

```
id "stable-human-assigned-id"
title "Display title"
artist "Artist"
key "Am"
tempo 120
time 4/4
```

IDs survive moves, title edits, and serialization. They contain 1–80 lowercase
letters, digits, dash, underscore or dot. The scanner rejects duplicate IDs.
Key is a descriptive string, not transposition logic. Tempo: integer 20–400
quarter notes per minute. Meter numerator: 1–32; denominator: 1,2,4,8,16,32.
Required strings are nonempty and at most 256 bytes.

## Optional capo

Add `capo 2` anywhere in the metadata header (before the first section). This
sets a full-width capo at fret 2 and displays a small neck-and-clamp pictogram
with the fret number in the top-right corner. Valid values are integers 0–24;
`capo 0` explicitly indicates no capo (unclamped neck and 0). Omit the field to
show no indicator. Duplicate or misplaced declarations are errors.

This is a playing instruction: chord labels remain the shapes to play, and tab
frets remain relative to the capo. No automatic transposition is performed;
`key` remains descriptive metadata. Serialization preserves both an omitted
setting and an explicit zero. This optional field is part of experimental v1.

## Time-cursor notation

```
section "Verse"
| <Am> +0.5 Count a steady rhythm
| <C> Carry the tune +2 <G> home
| <F> Sing this @3 <G> together
```

- `|` starts a new bar and resets its cursor to beat **1**.
- `<Am>` places a chord at the cursor.
- Unquoted text places a lyric phrase at the cursor.
- `+0.5` advances the cursor by half a beat; `+2` advances it by two beats.
- `@3` moves the cursor to beat 3, counting from 1. It cannot move backwards.
- Chords, lyrics, notes and tab events do not advance the cursor automatically.

`| <C> First +2 <G> second` and `| <C> First @3 <G> second` have identical
musical timing. A time marker applies to everything after it until the next
marker or bar. This is a sequence of reference points, not syllable-duration
notation. A chord lasts until the next chord or the bar's end; lyrics remain
point annotations, with no implied duration.

Use one bar per line or several on a line:

```
| <Am> First phrase | <G> Second phrase
```

Every `|` starts a bar, including a trailing `|` (an empty bar). It is not a
closing delimiter. A bare `|` is a silent bar. Each compact line must start with
`|`; there are no implicit continuation lines or automatic bar wraps.

## Beats and note values

Bare numbers are beats in the meter's denominator-note unit. `+0.5` advances
half a quarter note in 4/4, but half an eighth note in 6/8. `@1.5` is halfway
between beats 1 and 2; it does not mean halfway through the bar.

Numbers accept integers, decimals up to three places, and fractions (`+1/3`,
`@5/2`). They are represented exactly, without floating-point rounding. Values
are at most 1024; fraction numerators are at most 1024000 and denominators
1–1000. The resulting cursor must also stay within those precision limits.

For classical note values, an optional `n` suffix on a relative marker means a
fraction of a whole note:

```
| <C> +1/8n Sing here
```

`+1/8n` equals `+0.5` in 4/4 and `+1` in 6/8. `@` always uses beat positions;
`@1/4n` is invalid. This keeps absolute locations separate from note lengths.
Tab durations and bar lengths use beats, without `n`.

A cursor can advance to the bar's end as trailing silence, but an event must
start strictly before that end. Duplicate events of the same kind at the same
position are invalid, except tab notes on different strings. Different event
kinds can share one cursor position. Chord labels are opaque, 1–16 bytes; case
is preserved. Text events are nonempty and at most 256 bytes.


## Inline vocal anchors (version 2)

Chords, words, vowels and sung notes stay on the same bar line:

```text
fretmenot 2
id "vocal-practice"
title "Vocal practice"
artist "Original"
key "Am"
tempo 92
time 4/4

section "Verse"
| <Am> W[e](C3 @2) s[ai](D3)l h[o](E3 @3)me
| <F> St[a](C4 @1 dur=1)y[](B3 @2 dur=1) @3 <G> with m[e](A3 @4 dur=1)
| <Am> [](A3 @1 dur=1 tie)
```

`[vowel](PITCH @beat)` marks the UTF-8 lyric range whose **first vowel glyph**
aligns to that beat. The text outside brackets remains part of the lyric:
`n[o](B2 @3)th[i](A2)` is still the word `nothing`. Spaces remain word
boundaries. Square brackets are structural in v2; escape literal `\[` and
`\]`. Ordinary parentheses and apostrophes remain lyric punctuation.

A pitch is A-G, optional `#` or `b`, then octave -1 through 9 (`C3`, `Bb3`,
`F#4`). These are sounding pitches: C4 is middle C. Capo and future PDF clef
choices do not transpose this metadata. E-ink rendering never prints pitches.

Timing has the same units as the original cursor notation:

- `(C3 @2)` pins this vowel to beat 2.
- `(C3 +0.5)` advances half a beat from the **last explicit cursor**, then pins
  this vowel. It is not relative to an automatically spaced vowel.
- `(C3)` leaves the onset unpinned. Between two pins, unpinned vowels are
  evenly spaced by anchor count, using exact rational positions.
- A standalone `@` or `+` also moves the explicit cursor and establishes a
  spacing boundary. `<Am>`, `{note ...}`, and `{tab ...}` use that cursor.
- Neither a pitch, an inferred onset, nor a duration advances the cursor.

For example, `| [a](C3 @2) [e](D3) [i](E3 +1)` resolves to beats 2, 2.5 and 3.
Unpinned vowels preceding the first pin start at the current cursor (initially
beat 1). Trailing unpinned vowels are evenly spaced before the bar end, never
on it. A 4/4 bar with four unpinned vowels resolves to beats 1, 2, 3, 4.
Plain consonants and unmarked words flow between the vowel anchors; they do not
receive pitches or independent musical onsets.

Optional `dur=1`, `dur=0.75`, `dur=1/3`, or `dur=1/8n` records the sung note's
length. Omission means **unknown duration**, not a rest or an inferred note
value. Explicit durations must fit the bar and must not overlap the next note.
An empty `[](PITCH @beat ...)` continues the most recent vowel without repeating
its lyric; it can describe a melisma, a reattack, or a continuation into the
next bar. Add `tie` only for an adjacent note at the same pitch whose preceding
note has an explicit duration. Split cross-bar holds at the bar boundary.
Within-bar held notes may instead use a single combined duration.

A continuation requires an earlier nonempty vowel in source/declaration order,
including across section boundaries. The e-ink app does not display text for
empty continuations. A future notation exporter must resolve continuation
context again for an altered `play` arrangement (for example, a section that
starts halfway through a held syllable).

Vocal onsets must strictly increase within each bar. Unsupported pitches,
backward pins, duplicate pins/attributes, zero/overflowing durations, invalid
ties and overlapping notes produce source-line diagnostics. Limits: 128 vocal
anchors and 4096 lyric bytes per bar; inferred positions must retain the normal
maximum denominator of 1000 (add explicit pins if interpolation exceeds it).
Version 1 retains its existing treatment of literal square brackets.

The model stores plain lyrics, vowel byte ranges, exact resolved onsets,
sounding pitches, optional durations and tie flags. Serialization emits v2
when vocal anchors exist and **materializes every inferred onset as an explicit
pin**; it preserves musical data, not the original choice of relative versus
absolute timing or inferred versus explicit positions. The scanner/reload path
never rewrites the song. The converter checks these additional model fields
before writing, and preserves its original-file backup behavior.

In the default e-ink Timeline layout, vowel starts align with beat positions;
prefix consonants appear to their left. Crowded fragments use additional text
rows instead of moving the timing anchors or shrinking the font. Bar-start
consonants receive a small inset shared by the beat ruler and chord positions.
Below/Inside comparison modes use ordinary wrapped lyrics. Song notes and tabs
still work. A vocal-only continuation bar may show no lyric text.

This format records the data for a future practice-PDF exporter. It does not
itself provide a PDF exporter or infer pronunciation, consonant lead time,
written tuplets, guitar chord voicings, or precise audio alignment.

## Bar settings, notes and tablature

Sections start from song-default meter and tempo. An optional attribute block
immediately after `|` changes the bar settings:

```
section "Bridge"
| {time=3/4 tempo=90} <Am>
| <G>
| {time=6/8 tempo=120 length=3} <C>
```

Meter and tempo inherit within the section. `length` does not inherit: the next
bar defaults to a complete bar in its current meter. A length must be positive
and no longer than the meter's numerator. For example, `| {length=1} <G>` is a
one-beat pickup. Duplicate or unknown attributes are errors.

Notes and tablature share the cursor using explicit inline blocks:

```
| <Am> {note "Let ring"} {tab 5 0 1} +1 {tab 4 2 0.5}
```

`{tab STRING FRET DURATION}` uses strings 1–6 (1 is high E), frets 0–24, and a
positive duration in beats that must fit within the bar. Notes do not implicitly
advance time: simultaneous strings can share a position. Cross-bar sustains,
ties and techniques are deferred.

`{note "text"}` is displayed annotation text; it is not a source comment.
`{lyric "text"}` is also available when exact leading/trailing spaces matter.
Quotes and backslashes inside these quoted blocks use backslash escaping.

## Punctuation and comments

Ordinary apostrophes and double quotes in lyrics need no escaping:

```
| <F#> Don't say "stop", keep singing // source comment
```

On compact lines, `//` begins a comment outside chords and quoted blocks.
A `#` is literal lyric text or part of a chord, not an inline comment there.
Prefix reserved lyric symbols with a backslash to print them literally:
`\|`, `\<`, `\>`, `\+`, `\@`, `\{`, `\}`, and `\\`.
Escape the first slash of a literal `//` as `\//`.

## Serialization and conversion

Serialization writes one compact line per bar, with events ordered by position,
kind, and tab string. It emits relative advances with short exact decimals where
possible, otherwise fractions, and absolute positions when needed for exact
precision. Only changed meter/tempo and non-full bar lengths are emitted.
Metadata, capo, sections, repeats, lyric text and all musical timings survive a
parse/serialize/parse round trip. Original whitespace and comments are not part
of the song model. Library scanning never rewrites source files.

To convert a legacy file explicitly:

```sh
make build/convert-songs
./build/convert-songs /path/to/song.song
```

The converter validates all supplied files and compares every musical model
field before writing. It retains full-line comments below the header and saves
each original as `song.song.pre-cursor.bak`. Existing backups are never
overwritten. Backups do not match the library scanner's `.song` extension.

## Legacy compatibility

The old commands are still accepted:

```
bar
chord 1 "Am"
lyric 1.5 "Count a steady rhythm"
note 3 "Let ring"
tab 3 5 0 1
```

All event positions here are 1-based. These commands can follow a compact bar;
they use their own explicit positions and do not change its inline cursor.
They retain the previous quoted-string and `#` comment rules.

## Arrangement

```
play "Verse" 2
play "Chorus" 1
play "Verse" 1
```

Each line appends complete section occurrences. Counts are 1–64. If no play lines
exist, sections play once in declaration order. Forward section references are
allowed; missing sections are errors. Navigation distinguishes separate repeated
occurrences even when both refer to the same section. A section starts from its
own resolved bar settings on every repeat.

Limits: 1 MiB per file, 128 sections, 1024 bars per section, 128 events per bar,
16384 expanded bars. These are initial parser guardrails, not verified firmware
memory budgets. Large valid libraries still need streaming work before Phase 2.

## Timing

A bar of rational length L in meter N/D at quarter-note tempo Q lasts
`L × 4/D × 60/Q` seconds. Musical positions and quarter-note lengths are exact
fractions; the playback clock converts durations to double-precision seconds.
Playback consumes elapsed time across multiple bars, preserving overshoot. Pausing
freezes the clock. Seeking resets local elapsed time and retains playing state.
At the final bar end playback stops; Play again restarts the song. Restart retains
the current play/pause state. A global tempo multiplier affects all local tempi.
