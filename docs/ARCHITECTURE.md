# Architecture

Wristboard is split into a portable keyboard core and two thin Tizen shells.
Everything that decides what the keyboard looks like or does lives in `core/`;
the shells only translate between Tizen APIs and the core's interfaces.

```
┌────────────────────────── Tizen apps (one TPK) ──────────────────────────┐
│  wristboard-ime (com.wristboard.tizen)      wristboard-lab (.lab)        │
│  ┌──────────────────────────────────┐       ┌──────────────────────────┐ │
│  │ ime_main.cpp                     │       │ lab_main.cpp             │ │
│  │  ImeEditor : Editor              │       │  LabEditor : Editor      │ │
│  │  ime_* lifecycle callbacks       │       │  activate_system_keyboard│ │
│  └───────────────┬──────────────────┘       └────────────┬─────────────┘ │
│                  │        wb_shell.cpp: KeyboardSession  │               │
│                  │  Evas touch → controller, 30 Hz tick,   │               │
│                  │  cairo frame → Evas image, Haptics,     │               │
│                  │  settings.conf under app data dir       │               │
│                  └───────────────────┬─────────────────────┘               │
└──────────────────────────────────────┼─────────────────────────────────────┘
                                       │ Core API (C++17, host-testable)
┌──────────────────────────────────────▼─────────────────────────────────────┐
│ core/                                                                        │
│  types (UTF-8, Color, Rect)      settings (serialize/parse)                  │
│  dictionary (EN/ES, 1000 words)  glide (decoder)                             │
│  emoji (6×20 tables)             theme (Dark/Light/AMOLED)                   │
│  layout (build_layout)           render (cairo Renderer)                     │
│  keyboard (KeyboardController, Editor interface, overlays, suggestions)      │
└──────────────────────────────────────────────────────────────────────────────┘
```

## Core modules

| File | Responsibility |
|---|---|
| `core/include/wristboard/types.h` | Screen constants (360×360, radius 180), `Color`, `Rect`, enums (`Language`, `ThemeId`, `ReturnKey`, `InputMode`), UTF-8 helpers (decode/encode, pop codepoints, lower/upper with Spanish accents). |
| `layout.h/.cpp` | `build_layout(LayoutInput)` produces the `std::vector<Key>` for the active page: letters, symbols, symbols-more, emoji, PIN. Key geometry, toolbar chips, suggestion strip, overlay hit areas. |
| `keyboard.h/.cpp` | `KeyboardController`: touch state machine, shift/auto-cap, suggestions, autocorrect, bigram learning, glide finishing, long-press alternates, repeat, overlays, haptic pulses, toasts. Talks to the host via `Editor`. |
| `dictionary.h/.cpp` | Frequency-ordered word lists (top 1000 EN and ES in `words_en.inc`/`words_es.inc`), accent-folded prefix lookup, Damerau–Levenshtein autocorrect, curated + learned bigrams, learned words. |
| `glide.h/.cpp` | Words-over-path decoder: 160-sample resampling, letter key centers, coverage distance, order and turn penalties, frequency-rank prior, confidence gate. |
| `emoji.cpp` | Six categories × 20 single-codepoint emoji (Smileys, Gestures, Hearts, Food, Animals, Objects) with chip glyphs. |
| `theme.h/.cpp` | Three palettes: Dark (Material You style), Light, AMOLED (true black). |
| `render.h/.cpp` | Cairo renderer. Renders background, keys, glyphs (Poppins + Noto fallback), suggestion cards, toolbar chips, the blue action button, key-popup bubbles, glide trail, overlays, PIN pad and the preview line. Draws colour emoji with FreeType (`FT_LOAD_COLOR`) into cached ARGB bitmaps and blits them because the device cairo (1.14) cannot render colour bitmap fonts. `rich_segments`/`draw_rich_text` handles mixed text + emoji (preview line, labels). |
| `settings.h/.cpp` | `KeyboardSettings` (language, theme, haptics, key preview, suggestions, autocorrect, glide) serialized as `key=value` lines; unknown/missing fields keep defaults. |
| `editor.h` | Host interface: `commit`, `delete_backward`, `text_before_cursor`, `send_enter`, `hide`, `notify`. |

## Controller behaviour

- **Touch flow**: `touch_down` finds the key under the point (or opens overlay
  controls), schedules long-press; `touch_move` may start a glide (mostly on the
  letters page) or update the long-press alternate selection; `touch_up` runs
  the key action. `tick` (30 Hz from the shell) fires long press after 380 ms
  (alternates) / 520 ms (language on space, settings on `?123`), and backspace
  repeat every 75 ms.
- **Shift / auto-cap**: `ShiftState::{Off,On,Caps}`. Effective shift is on when
  shift is latched, caps is on, or the text before the caret is at a sentence
  start (`.`, `!`, `?`, newline or empty). Typing a letter clears a latched
  shift; double-tap shift toggles caps. Long-press accents are offered on
  letters (e.g. `a` → `á`, `n` → `ñ`, `e` → `é/è`, etc.).
- **Suggestions**: `refresh_suggestions()` uses the trailing word for prefix
  suggestions (up to 2) and the word before trailing whitespace for next-word
  prediction. It is a no-op in password mode, when suggestions are disabled, or
  off the letters page. Tapping a suggestion replaces the current word
  (`delete_backward(word codepoints)` + `commit(suggestion)` + `commit(" ")`),
  preserving ALL-CAPS or First-letter capitalization; the previous/next pair is
  learned as a bigram.
- **Autocorrect / double space**: on space, unknown words are replaced by a
  close dictionary word if autocorrect is enabled; two spaces within 330 ms
  become `. ` (`delete_backward(1)` + `commit(". ")`). Autocorrect and
  suggestions are disabled in password mode.
- **Gboard-Wear toolbar logic**: `LayoutInput::show_toolbar` mirrors
  `KeyboardController::rebuild_layout()`:
  `show_toolbar = page_ != Page::Letters || suggestions_.empty() || tools_override_`.
  While suggestions are visible the strip contains only the chevron chip
  (`ToolbarBack`), up to two suggestion cards and the blue action button.
  Tapping the chevron then sets `tools_override_` (reveals the full toolbar
  without hiding the keyboard); tapping it again hides the keyboard. Any text
  change resets `tools_override_` through `after_change()`.
- **Action key**: the blue toolbar action button (and the PIN done key) runs
  `commit_action()`: autocorrect a pending word, call `editor_->send_enter()`,
  and for `ReturnKey::Default` / `Done` (or the PIN page) call
  `editor_->hide()` so the check button dismisses the keyboard. Send/Go/
  Search/etc. leave it open.
- **External text changes**: `external_text_changed()` re-runs `after_change()`
  without modifying the buffer. The IME calls it after seeding text from the
  host's surrounding-text callback, so focusing an existing word immediately
  shows suggestions and sentence-start capitalization.
- **Overlays**: `Overlay::Language` (English / Español) and `Overlay::Settings`
  (theme chips Dark/Light/AMOLED plus five toggles: Haptics, Key popup,
  Suggestions, Autocorrect, Glide typing) have hit-test geometry in
  `overlay_ui`, shared between controller and renderer. Settings changes are
  marked dirty and persisted by the shell.
- **Haptics**: actions call `pulse(ms)`; the shell drains the pending pulse and
  vibrates via `device_haptic_vibrate` when haptics are enabled.

## Geometry (360×360, round)

All coordinates are logical watch pixels; the display circle is centered at
(180, 180) with radius 180. Key rectangles are asserted to lie inside the circle.

- Preview line: baseline `y = 42`, centered, up to the last 22 codepoints of
  text before the caret (mixed text/emoji via `draw_rich_text`).
- Top strip: `y = 55`, height `36` (toolbar) or `34` (suggestion cards).
  - Full toolbar chips: width 44, gap 5, starting at `x = 58` (chevron, emoji,
    `?123`/`ABC`, mic), action button `42×36` at `x = 264`.
  - Suggestion strip: chevron at `x = 58`; cards between `x = 108` and `258`,
    5 px gap; action button at `x = 264`.
- Letter rows (key height 43): `y = 108` (10 keys, `Q…P`), `157` (`A…L,Ñ`),
  `206` (7 keys `Z…M`), `256` (shift `58..110`, space `116..244`, backspace
  `250..302`).
- Symbols: two pages. Page 1 has `1–0`, `@ # $ _ & - + ( ) /`, `= * " ' : ; ! ?`,
  bottom row `=\<`, comma, space, period, backspace. Page 2 (`=\<`) has extra
  brackets/operators and `?123` to go back.
- PIN (`InputMode::NumberOnly`): 3×4 grid, 72×56 cells centered at rows
  `y = 102, 164, 226`; digits plus backspace and action, no suggestion strip.
- Emoji page: six category chips (44 px), 4 rows × 5 emojis (glyph size 33–36 px)
  and bottom row `ABC`, language space, emoji backspace.
- Overlays: settings sheet `Rect{62, 52, 236, 256}`; language sheet centered.

## Emoji rendering

`Renderer::load_fonts` loads Poppins (SemiBold/Medium/Regular) and Noto Sans as
fallback from the packaged `res/fonts/`, plus the emoji font path supplied by
the shell (`emoji_font_path()` probes
`/usr/share/fallback_fonts/BreezeColorEmoji.ttf`, `SECEmoji.ttf`, then Noto).
`ft_emoji_bitmap` loads glyphs with `FT_LOAD_COLOR | FT_LOAD_RENDER` (selecting
the bitmap strike first), converts BGRA or gray coverage to premultiplied ARGB
in an LRU-ish cache (cleared above 240 entries), and `draw_rich_text` splits
strings into text runs and emoji runs by checking `emoji_ft` coverage. The font
itself is never copied into the repository or the TPK.

## Tizen shells

### Shared shell (`wb_shell.cpp`)

- `KeyboardSession::init(font_dir)` loads persisted settings from
  `data_dir()/settings.conf`, loads fonts/emoji, opens the haptic device.
- `attach(win)` creates an `Evas_Object` image (360×360 ARGB), installs pointer
  callbacks, maps window coordinates into the 360×360 logical space, forwards
  down/move/up to the controller.
- `tick()` calls `KeyboardController::tick(now_ms)` (30 Hz `Ecore_Timer`) and
  drains haptics. `render()` draws the cairo surface into the Evas image.
- When settings become dirty, the serialized settings string is saved.

### IME shell (`ime_main.cpp`)

- `ime_app_create_cb`: obtains the main window via `ime_get_main_window()`,
  reads the screen size, calls `ime_set_size(w, h, h, w)` (360, 360), initialises
  the session/editor, attaches the image, starts the timer and renders.
- `ime_app_show_cb`: reads `layout`, `password_mode` and `return_key_type` from
  the `ime_context_h`, resets the controller context, resets the editor buffer,
  requests surrounding text (`ime_request_surrounding_text(-1, 0)`), shows the
  window and renders. `on_layout_set`, `on_return_key_type_set` and
  `on_input_context_reset` keep the context in sync afterwards.
- `on_surrounding_text`: seeds `ImeEditor::buffer_` with the text before the
  cursor (cursor position clamped and backed up to a UTF-8 boundary), calls
  `external_text_changed()` and renders.
- `ImeEditor`:
  - `commit(text)` → `ime_commit_string(text)` and appends to the local buffer.
  - `delete_backward(count)` → `ime_delete_surrounding_text(-count, count)` and
    pops `count` codepoints locally. If the framework returns an error, falls
    back to forwarding `IME_KEY_BackSpace` pressed/released key events and logs
    the fallback. (Using key events together with commits caused a race where
    BackSpaces landed after the new letters; see `CHANGELOG.md`.)
  - `send_enter()` → `ime_send_key_event(IME_KEY_Return, PRESSED/RELEASED, true)`.
  - `hide()` → `ime_request_hide()` (declared `extern "C"`, not in the public
    header on Tizen 4.0), falling back to hiding the window if it fails.
- `ReturnKey` mapping converts `Ecore_IMF_Input_Panel_Return_Key_Type` values
  (Done, Go, Join, Login, Next, Search, Send, SignIn) to the core enum.

### Lab shell (`lab_main.cpp`)

- `LabEditor` is an in-memory buffer; `hide()` logs the request because the
  keyboard fills the whole screen.
- `activate_system_keyboard()` runs at app create: reads the active IME with the
  public `ime_manager_get_active_ime()` (privilege `imemanager`); if it is not
  `com.wristboard.tizen`, it `dlopen`s `libscim-1.0.so.8` and calls the
  non-exported `isf_control_set_active_ime("com.wristboard.tizen")`, then logs
  the new active IME. This works around the stock IME Selector, which updates
  its radio button on this firmware without notifying ISF.
- The Lab window is a standard Elementary window with a conformant holding the
  keyboard image, so it behaves like a normal full-screen watch app.

## Manifest and package

`tizen-app/tizen-manifest.xml` declares package `com.wristboard.tizen`
(api-version 4.0, profile `wearable`) with:

- `com.wristboard.tizen` — ui-application, `exec=wristboard-ime`,
  `nodisplay=true`, `taskmanage=false`, category
  `http://tizen.org/category/ime`, label "Wristboard Keyboard".
- `com.wristboard.tizen.lab` — ui-application, `exec=wristboard-lab`,
  `nodisplay=false`, `taskmanage=true`, label "Wristboard Lab".
- Privileges: `http://tizen.org/privilege/ime`,
  `http://tizen.org/privilege/imemanager`,
  `http://tizen.org/privilege/haptic`.
- Shared icon `shared/res/wristboard.png`.

## Build pipeline

`scripts/build.sh`:

1. Cross-compiles `core/src/*.cpp`, `tizen-app/src/{wb_shell,ime_main,lab_main}.cpp`
   with the SDK's gcc-9.2 `arm-linux-gnueabi-g++` against the
   `wearable-4.0-device.core` rootstrap (C++17, `-O2`, `-fPIC`).
2. Links `wristboard-ime` and `wristboard-lab` with gcc-6.2's
   `arm-linux-gnueabi-g++` (plus gcc-6.2 libstdc++) against Elementary, Ecore,
   Evas, app framework, `capi-ui-inputmethod`, `capi-ui-inputmethod-manager`,
   cairo, freetype, dlog, dl, pthread, m.
3. Stages `bin/`, `res/` (fonts + licences), `shared/res/` (icon), manifest and
   `project_def.prop`, writes `build.info`, and runs
   `tizen package -t tpk -s wristrix-tizen`.
4. Strips binaries and prints the TPK path (`tizen-app/build/com.wristboard.tizen-0.1.0.tpk`).

`scripts/install.sh [--launch] [tpk]` discovers the device through `sdb`,
pushes the newest TPK to `/opt/usr/home/owner/apps_rw/tmp/`, installs with
`pkgcmd -w -i -t tpk -p <path>` and optionally launches the Lab app.

## Tests and previews

- `core/tests/test_main.cpp` (639 checks): UTF-8 helpers, emoji tables, layout
  geometry and circle containment, dictionaries (suggestions, autocorrect,
  bigrams, Spanish accents), glide decoding/gating, settings round-trip,
  controller typing/autocorrect/editing/shift/backspace repeat, Spanish accent
  popups, pages (symbols, emoji, PIN), Gboard-style toolbar visibility and
  suggestion cards, seeding existing text (`external_text_changed`), glide +
  toolbar, overlays, password mode and key popups.
- `core/tests/preview_main.cpp`: renders 18 PNG states (themes, suggestions,
  popups, symbols pages, emoji categories, PIN, overlays, glide trail, toast,
  emoji preview) into `build/preview/`; `scripts/preview.sh` optionally builds a
  contact sheet with Pillow.
- `scripts/local-ci.sh`: shell syntax check, tests, previews, Tizen build,
  TPK content/secret inspection (required files, both app ids, IME category,
  privileges, no secrets/settings/DBs/emoji fonts) and git hygiene check.
