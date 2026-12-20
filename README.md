# Wristboard

A Gboard-Wear–style on-screen keyboard for **Tizen 4.0 Wearables**, built for the
Samsung Gear S3 Frontier (SM-R760, 360×360 round display). Wristboard ships as:

1. **Wristboard Keyboard** (`com.wristboard.tizen`) — a real system IME that can
   replace the Samsung keyboard in any app.
2. **Wristboard Lab** (`com.wristboard.tizen.lab`) — a standalone demo app that
   hosts the same keyboard full-screen in an in-memory text field, and activates
   Wristboard as the system keyboard when opened.

Both apps share one portable C++17 rendering/input core (`core/`) and a thin
EFL/Elementary shell (`tizen-app/`).

| Home (Light) | Typing + suggestions (Spanish) | Symbols | Emoji |
|---|---|---|---|
| ![IME letters](docs/screenshots/device-ime-letters.png) | ![IME suggestions](docs/screenshots/device-ime-suggestion.png) | ![IME symbols](docs/screenshots/device-ime-symbols.png) | ![IME emoji](docs/screenshots/device-ime-emoji.png) |

| Seeded from an existing field | Replaced in the app | Committed to Wristrix |
|---|---|---|
| ![Seeded](docs/screenshots/device-ime-seeded.png) | ![Replaced](docs/screenshots/device-ime-replaced.png) | ![Committed](docs/screenshots/device-ime-committed.png) |

Host-rendered previews of all 18 states (dark, light and AMOLED themes, popups,
overlays, PIN pad, glide trail, toast) are in
[`docs/screenshots/previews/`](docs/screenshots/previews/) — start with the
[contact sheet](docs/screenshots/previews/contact-sheet.png).

## Features

- **Real system IME**: full-screen (`ime_set_size(360, 360, 360, 360)`), commits
  text with `ime_commit_string`, edits existing text via
  `ime_delete_surrounding_text`, reads existing fields on focus through
  `ime_request_surrounding_text`, hides with `ime_request_hide`.
- **Languages**: English QWERTY and Spanish (ñ key, accented vowels via
  long-press alternates, Spanish space bar label `ES`). Suggested words and
  autocorrect follow the selected language.
- **Suggestions and autocorrect**: up to two suggestion cards in the top strip,
  frequency-ordered prefix suggestions, next-word bigrams, user-learned words and
  bigrams, Damerau–Levenshtein autocorrect, double-space period.
- **Glide typing** (offline decoder): path resampling, letter-coverage score with
  order and turn penalties, rank prior and confidence gate (see
  [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md)).
- **Key previews**: popup bubble above the pressed key, and a horizontal popup for
  long-press accents/symbols.
- **Haptics**: short vibration pulses on key press, suggestion accept, glide
  completion and long press (through the Tizen haptic device API; toggleable).
- **Pages**: letters, two symbol pages (`?123` → `=\<`), colour emoji picker with
  six categories, and a 3×4 PIN pad when an app requests a number-only field.
- **Themes**: Material-You-style **Dark** (default), **Light** and true-black
  **AMOLED**, switchable from the in-keyboard settings sheet.
- **Round-display layout**: every key rectangle fits inside the 360×360 circle
  (asserted by unit tests).
- **Password-aware**: when the host reports password mode, previews,
  suggestions and word learning are disabled.
- **Settings persistence**: settings are written to `data_dir()/settings.conf`
  and shared by both shells.

## Status

Built, tested and installed on a **Gear S3 Frontier (SM-R760), Tizen 4.0.0**.

Verified on the physical watch:

- TPK builds, signs, installs (`pkgcmd`) and launches both apps.
- IME is registered in the system IME database, enabled from the IME list, and
  made the active ISE (opening Wristboard Lab sets `/DefaultIseUuid =
  com.wristboard.tizen` through ISF; see *Device setup*).
- Wristboard appears as the full-screen keyboard in **Wristrix**
  (`com.wristrix.tizen`, the test app requested for verification): letters
  (QWERTY + Spanish `ñ`/`ES`), suggestion strip (`Hol` → `hola`), accepting a
  suggestion, existing-text seeding on focus (`H` → suggestions `ha`, `hay`),
  word replacement in the app field with the trailing space preserved, single and
  repeated Backspace committed to the app, `?123` symbols page, emoji page with
  colour emoji rendered from the device font, emoji committed to the app,
  hiding the keyboard with the chevron (`ime_request_hide -> 0`), and
  dismissing it with the blue check/Done action (`ime_request_hide -> 0`,
  `ime_app_hide_cb`, `docs/screenshots/device-ime-check-closed.png`).
- Opening Wristboard Lab switches the active keyboard from Samsung to Wristboard
  (`activate IME: active is now com.wristboard.tizen`).
- Lab on-device: idle, typing, chevron toggle, emoji picker and colour emoji in
  the preview line.
- Autocorrect in Spanish: `qeu` + space → `Que ` with next-word suggestions
  `tal` / `haces` (`docs/screenshots/device-ime-autocorrect.png`).
- Double-space period: `Ok` + two fast spaces → `Ok. ` with auto-capitalization
  for the next sentence (`docs/screenshots/device-ime-double-space.png`).
- Glide typing: synthetic straight swipe across the top row (`t` → `p`) commits
  `Tipo ` through the real glide detector/decoder/commit path
  (`docs/screenshots/device-ime-glide.png`); the project owner also confirmed
  real-finger glide strokes on the glass.
- Haptics: key presses produce real `feedbackd` monotone vibration requests
  (9–12 ms) from the Wristboard process; the project owner confirmed the
  vibration is clearly felt on the wrist.
- Number-only PIN pad confirmed working on the watch by the project owner
  (2026-12-20).
- Microphone chip: shows the `Voice input isn't available` placeholder toast
  (`docs/screenshots/device-ime-mic-toast.png`).
- Second third-party app: **Mensajes** (`com.samsung.message`) new-message
  recipient field hosts Wristboard full-screen with the send action arrow;
  typed `Hola` commits into the field without sending
  (`docs/screenshots/device-ime-messages.png`).
- Shift-cancel fix in Wristboard Lab: first Shift tap on an auto-capitalized
  empty field gives lowercase keys and commits `a`
  (`docs/screenshots/device-shift-lowercase-a.png`); the next tap gives
  one-shot uppercase and commits `S` (`aS`,
  `docs/screenshots/device-shift-uppercase-s.png`); a quick double-tap enters
  Caps Lock (`docs/screenshots/device-shift-caps-lock.png`).
- Rebuilt TPKs (Wristboard, Wristrix, Wristmap) install on the watch with the
  current signing roots and launch; older Wristrix/Wristmap packages signed
  with the previous roots had to be uninstalled first.

Known firmware quirk:

- On this firmware the stock **IME Selector**'s radio button moves to
  Wristboard visually but ISF keeps using Samsung; opening **Wristboard Lab**
  once switches the active keyboard reliably.

## Repository layout

```
core/                  Portable C++17 keyboard core (host + Tizen)
  include/wristboard/  Public headers (types, layout, theme, dictionary, glide,
                       emoji, settings, editor, render, keyboard)
  src/                 Implementation + frequency word lists (words_en/es.inc)
  tests/               Host unit tests and PNG preview generator
tizen-app/             Tizen 4.0 wearable project
  src/ime_main.cpp     System IME shell (IME C API <-> KeyboardSession)
  src/lab_main.cpp     Wristboard Lab demo shell (+ IME activation)
  src/wb_shell.cpp     Frame, haptics, settings, input, timer
  inc/wb_shell.h
  tizen-manifest.xml   Two ui-apps in one package (IME + Lab)
  res/fonts/           Bundled Poppins (SemiBold/Medium/Regular) + Noto Sans
  res/licenses/        OFL licence texts for the bundled fonts
  shared/res/          Shared app icon
scripts/               build.sh, test.sh, preview.sh, install.sh, local-ci.sh
tizen-root/            MIT Gear S3 rooting/signing toolkit + WRISTBOARD.md flow
docs/                  ARCHITECTURE.md, DESIGN.md, DEVICE.md, screenshots/
AGENTS.md              Working notes for coding agents
```

## Build and test (host)

Requirements: Linux, `g++` (C++17), `pkg-config`, cairo and freetype development
packages. Pillow (`python3-pil`) is optional for the preview contact sheet.

```bash
./scripts/test.sh      # build + run core unit tests (639 checks)
./scripts/preview.sh   # render 18 host PNG previews into build/preview/
./scripts/local-ci.sh  # syntax + tests + previews + Tizen build + TPK checks
```

## Build and install (Tizen 4.0 wearable SDK)

The shell scripts look for a full Tizen 4.0 wearable SDK in
`$TIZEN_SDK`, `~/tools/tizen-sdk-full` or `~/tools/tizen-sdk`, and use the
signing profile `wristrix-tizen` (override with `TIZEN_PROFILE`).

The `wristrix-tizen` profile signs with locally generated author and
distributor roots; the watch runs a custom no-verity ramdisk and a rootfs
patched to trust those roots. Keep signing material and its `.pwd` files
outside the repo (on the maintainer host:
`~/.local/share/wristboard-signing/out`) and back them up; regenerating roots
requires re-patching/reflashing the watch rootfs or `pkgcmd` rejects new TPKs
with `Invalid certificate chain`. The vendored MIT toolkit in
[`tizen-root/`](tizen-root/) contains the root-generation, profile
registration/verification, backup, rootfs patch/check and Odin packaging
scripts; the full flow, current root fingerprints and recovery steps are in
[`tizen-root/WRISTBOARD.md`](tizen-root/WRISTBOARD.md). Never commit `.pem`,
`.p12`, `.pwd`, keys, certificates, firmware images or `.tpk` files. If `sdb
devices` stays `unauthorized` with no dialog on the watch after a stock rootfs
flash, `tizen-root/tools/disable_sdbd_popup.sh` renames the stock
`com.samsung.sdbd-syspopup` prompt in the rootfs (opt-in; disables the
on-watch sdb authorization prompt).

```bash
./scripts/build.sh               # cross-compiles core + shells, signs the TPK
./scripts/install.sh             # installs tizen-app/build/com.wristboard.tizen-*.tpk
./scripts/install.sh --launch    # ... and opens Wristboard Lab
```

## Device setup on the watch

1. Connect `sdb` over Wi-Fi (`sdb connect <watch-ip>:26101`; tested with
   `sdb` from the Tizen SDK).
2. `./scripts/install.sh` pushes and installs the TPK with `pkgcmd`.
3. **Enable the IME**: open *Settings → Input method → IME list* (or
   `app_launcher -s org.tizen.inputmethod-setting-list`), tap **Wristboard
   Keyboard** and accept the "turn on" warning. This sets `is_enabled = 1` in
   `/opt/usr/home/owner/.applications/dbspace/.ime_info.db` for
   `com.wristboard.tizen`.
4. **Activate it**: open **Wristboard Lab** once. Lab calls
   `isf_control_set_active_ime("com.wristboard.tizen")`; ISF starts the IME and
   updates `/opt/usr/home/owner/.config/.scim/global` to
   `/DefaultIseUuid = com.wristboard.tizen`.
5. Open an app with a text field (for example **Wristrix → Sign in**) and tap
   the field: Wristboard replaces the Samsung keyboard edge to edge.

More device notes, log tags, database inspection commands and troubleshooting
are in [`docs/DEVICE.md`](docs/DEVICE.md).

## Using the keyboard

- **Top strip**: while composing, a blue preview line shows recent text. With
  suggestions available, the strip shows a leading chevron chip, up to two
  suggestion cards, and the blue action button. Tapping the chevron reveals the
  full toolbar (emoji, `?123`, microphone placeholder, and hide on the next tap).
  Typing any letter restores the suggestion cards.
- **Toolbar**: chevron (reveal tools while suggestions show, otherwise hide),
  emoji picker, `?123` / `ABC` page toggle, microphone chip (shows
  "Voice input isn't available"), blue action button (enter/done/go/…). The
  check/Done action sends the return key and closes the keyboard; Send and
  arrow actions leave it open.
- **Space**: tap inserts a space (with autocorrect and next-word learning);
  double-tap within 330 ms inserts `. `; long-press opens the language picker
  (English / Español).
- **`?123`**: long-press opens the settings sheet — theme chips
  (Dark / Light / AMOLED) and switches for Haptics, Key popup, Suggestions,
  Autocorrect and Glide typing.
- **Letters**: tap to type, long-press for accented/symbol alternates (for
  example `a` → `á`, `n` → `ñ`), glide across letters for a whole word.
- **Backspace**: tap deletes one character; hold repeats every 75 ms.
- **PIN layout**: shown automatically when the host requests
  `NUMBERONLY` (`Page::Pin`, digits plus backspace and action).

## Documentation

- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) — core modules, data flow,
  layout geometry, IME bridge and build pipeline.
- [`docs/DESIGN.md`](docs/DESIGN.md) — visual language, geometry on the round
  face, interaction model and themes.
- [`docs/DEVICE.md`](docs/DEVICE.md) — physical-device workflow, Tizen input
  method internals and the findings from the Gear S3.
- [`CHANGELOG.md`](CHANGELOG.md) — what changed and what was verified.
- [`AGENTS.md`](AGENTS.md) — conventions and checklist for future contributors
  and coding agents.

## Fonts and licences

Bundled text fonts (Poppins SemiBold/Medium/Regular and Noto Sans
Regular/Bold) are distributed under the SIL Open Font License; licence texts
are packaged in `res/licenses/`. The colour emoji font is **not** bundled and
is never committed — at runtime Wristboard uses the watch's system emoji font
(preferring `/usr/share/fallback_fonts/BreezeColorEmoji.ttf`). Signing keys,
certificates, profiles, TPKs, databases and runtime settings are excluded by
`.gitignore`.
