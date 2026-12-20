# Design

Wristboard adapts the Gboard-Wear interaction model to a 360×360 round Tizen
4.0 display. The face is used edge to edge: a slim preview/status strip at the
top, a toolbar/suggestion strip below it, and the large key area in the lower
two-thirds of the circle.

## Visual language

- **Material You palette**: soft blue accents, rounded pills and suggestion
  cards, slight tonal separation between keys and background rather than
  heavy borders. Letters and labels use Poppins (SemiBold/Medium/Regular);
  Noto Sans is the bundled fallback for glyphs Poppins lacks.
- **Three themes** (`core/src/theme.cpp`):
  - **Dark** (default): charcoal-blue `#0F1218` background, `#E8EBF0` text,
    `#A8C7FA` accent/action button, `#232A36` chips, `#1C222D` suggestion
    cards, `#3B4456` key popup bubbles.
  - **Light**: near-white `#F6F8FC` background, `#1F2430` text, `#0B57D0`
    accent, `#E6ECF4` chips, white popup bubbles with dark text.
  - **AMOLED**: true black `#000000` background (pixels off), `#F2F3F5` text,
    `#9DBBFF` accent, dark `#202226` chips and `#16181C` suggestion cards.
- **Blue action button**: a pill on the right of the top strip holding a
  return/check icon; it is the only saturated large element and corresponds
  to the host's return key (Enter, Done, Go, Join, Login, Next, Search, Send,
  Sign in).
- **Suggestion cards**: up to two rounded cards on the suggestion strip, with
  a highlighted variant for the active/first candidate. When suggestions are
  available the full toolbar is hidden (Gboard-Wear behaviour): only a chevron
  chip, the suggestion cards and the action button remain.

## Geometry on the round face

The screen is 360×360 with a 180 px radius; every tappable key rectangle is
asserted to fit inside the circle by `core/tests/test_main.cpp`.

```
y=42   centered preview line (last ~22 codepoints, rich text + colour emoji)
y=55   strip height 36 (toolbar) / 34 (suggestion cards)
       toolbar chips 44 wide, gap 5, from x=58: chevron, emoji, ?123/ABC, mic
       action button 42×36 at x=264
       suggestion mode: chevron at x=58, two cards between x=108..258, action at 264
y=108  row 1: Q W E R T Y U I O P          (10 keys, h=43)
y=157  row 2: A S D F G H J K L Ñ          (10 keys in Spanish, 9 in English)
y=206  row 3: shift, Z X C V B N M, backspace
y=256  row 4: shift(/symbols), comma, space, period, backspace/action
```

Key boxes are separated by narrow gaps; the outer keys follow the circle's
chord so the top row is slightly wider than the bottom rows. Rows 1–3 sit at
roughly 64 keys per watch face at 43 px height, which keeps targets larger
than 30 px while remaining inside the curved edge.

### Pages

- **Letters**: as above. Spanish replaces the rightmost bottom-row keys with
  `Ñ` and shows `ES` on the space bar; English shows `EN`.
- **Symbols**: two pages reachable from `?123`. Page 1: `1–0`,
  `@ # $ _ & - + ( ) /`, `= * " ' : ; ! ?`, and bottom row `=\<`, comma,
  space, period, backspace. Page 2 (`=\<`) adds brackets, operators and a
  `?123` key to return.
- **Emoji**: six category chips (Smileys, Gestures, Hearts, Food, Animals,
  Objects), 4×5 emoji grid (20 per category, 33–36 px glyphs) and a bottom row
  with `ABC`, language space and emoji backspace. Colour emoji are rendered
  from the device's system font.
- **PIN** (`InputMode::NumberOnly`): 3×4 grid of 72×56 cells at rows
  `y = 102, 164, 226`, digits 1–9 then blank/0/backspace and action. No
  suggestion strip.

## Interaction model

- **Touch**: tap types; long-press on a letter opens the horizontal alternate
  popup (accents in Spanish: `a → á`, `e → é/è`, `i → í`, `o → ó`, `u → ú/ü`,
  `n → ñ`, plus common symbols). Long-press on space opens the language
  sheet; long-press on `?123` opens the settings sheet.
- **Key preview**: pressing a key shows a rounded bubble above it with the
  key's glyph (disabled in password mode and when the *Key popup* toggle is
  off).
- **Circle containment**: keys and hit areas near the edge are inset so the
  entire target remains inside the display circle.
- **Tactile feedback**: short vibration on press, suggestion accept, glide
  completion and long-press thresholds; the *Haptics* toggle disables it.
- **Glide typing**: dragging across letters draws a fading trail and decodes
  the word on release; short taps remain normal taps. A glide can be ended on
  the space bar to accept with a space.
- **Suggestions and autocorrect**: while typing, the preview line shows the
  in-progress word and the strip offers up to two suggestions (prefix words,
  next-word bigrams, learned words). Tapping a card replaces the composing
  word and adds a space. Pressing space autocorrects unknown words with a
  close dictionary match; double-tapping space within 330 ms produces `. `.
- **Password mode**: when the host marks the field as password, previews,
  suggestions, autocorrect, glide decoding and word learning are disabled.
- **Settings**: the `?123` long-press sheet offers theme chips
  (Dark / Light / AMOLED) and toggles for Haptics, Key popup, Suggestions,
  Autocorrect and Glide typing. Changes apply immediately, persist to
  `settings.conf` in the app data directory and are shared by the IME and Lab.

## Motion and polish

- Popups and the long-press alternate highlight appear immediately on touch
  and follow the finger horizontally while held.
- Pressed keys use a tonal highlight (`key_pressed`) and a subtle confidence
  feel from haptics.
- The glide trail fades out over roughly one second.
- Toasts (for example "Voice input isn't available") render as a small pill
  near the top and disappear automatically.
- Overlays use a translucent scrim over the keyboard, with the sheet content
  in the lower half of the circle for reachability.

## Previews

`scripts/preview.sh` renders all states (themes, suggestions, Spanish layout,
popups, symbols, emoji, PIN, overlays, glide trail, toasts, emoji preview) to
PNG with the same cairo renderer used on the watch. The full set is committed
under `docs/screenshots/previews/`; `contact-sheet.png` shows them on one
sheet. Device captures of the IME in Wristrix and of Wristboard Lab are in
`docs/screenshots/device-*.png`.
