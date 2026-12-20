# Changelog

All notable changes to Wristboard are documented here. Verification notes
refer to the physical Gear S3 Frontier (SM-R760, Tizen 4.0.0) unless stated.

## [0.1.0] — 2026-12-20

### Added

- Portable C++17 keyboard core (`core/`): layout builder for letters, two
  symbol pages, emoji picker and PIN pad; `KeyboardController` state machine;
  Material-You-style Dark, Light and AMOLED themes; cairo renderer with
  Poppins + Noto Sans fonts; English and Spanish dictionaries (top 1000 words
  each, prefix suggestions, Damerau–Levenshtein autocorrect, bigram
  prediction, user-learned words); offline glide decoder; six-category colour
  emoji tables with FreeType bitmap rendering; settings serialization.
- Tizen 4.0 wearable package `com.wristboard.tizen` containing:
  - **Wristboard Keyboard** (`com.wristboard.tizen`), a real full-screen
    system IME (`exec=wristboard-ime`, `nodisplay=true`, IME category),
    with commit/delete/surrounding-text/return-key/hide bridging.
  - **Wristboard Lab** (`com.wristboard.tizen.lab`), a full-screen demo app
    sharing the same keyboard and activating Wristboard as the system IME.
- Gboard-Wear interaction: toolbar hidden while suggestion cards show (only
  chevron, up to two suggestions and the blue action button); chevron reveals
  the full toolbar; typing restores suggestions.
- Key preview popups, long-press accent/symbol popups, haptics, glide trail,
  toasts, language and settings overlays, password-mode suppression.
- Host test suite (639 checks), 18-state PNG preview generator with contact
  sheet, Tizen cross-build script, sdb install script and local CI with TPK
  content/secret checks.
- Documentation: `README.md`, `AGENTS.md`, `docs/ARCHITECTURE.md`,
  `docs/DESIGN.md`, `docs/DEVICE.md`, and device screenshots.

### Fixed (found on hardware / validation)

- **IME word replacement race**: using forwarded BackSpace key events
  together with `ime_commit_string` could reorder deletes after commits
  (observed `HolHo` instead of `Hola ` in Wristrix). Deletion now uses
  `ime_delete_surrounding_text(-count, count)`, ordered with commits; key
  events remain as fallback. Verified in Wristrix.
- **Focus seeding**: focusing a field with existing text now requests
  surrounding text, seeds the editor buffer and calls
  `KeyboardController::external_text_changed()` so suggestions and
  auto-capitalization refresh. Verified in Wristrix (`H` → `ha`, `hay`).
- **Shift could not cancel initial auto-capitalization**: at an empty field
  or sentence start the Shift key rendered as active, but the first tap
  switched to explicit shift-on (still uppercase) because auto-capitalization
  and the manual Shift state were conflated. Shift now has distinct Auto /
  Off / On / Caps states: the first tap cancels auto-capitalization to
  lowercase, the next tap enables one-shot uppercase, and double-tap still
  enters Caps Lock. Covered by host unit tests (639 checks) and verified on
  the watch in Wristboard Lab (lowercase `a`, then one-shot uppercase `S`,
  then Caps Lock).
- **Check action left the keyboard open**: tapping the blue check button on a
  Default/Done return-key field (Wristrix sign-in) sent Return but did not
  dismiss the full-screen IME. `KeyboardController::commit_action()` now calls
  `editor_->hide()` for the check/Done action and the PIN check key; Send and
  arrow actions still leave the keyboard up. Covered by host tests and verified
  on the watch (`ime_request_hide -> 0`, `ime_app_hide_cb`, Continue button
  revealed; `docs/screenshots/device-ime-check-closed.png`).

### Verified on the watch

- TPK builds, signs, installs and launches both apps.
- Wristboard IME enabled and made active (`/DefaultIseUuid =
  com.wristboard.tizen` via Wristboard Lab), appears full-screen in Wristrix,
  commits text, accepts suggestions, replaces existing words, deletes single
  and repeated characters, switches to symbols and emoji pages, inserts colour
  emoji, and hides via `ime_request_hide -> 0` (chevron) or the blue check
  action (`ime_request_hide -> 0` + `ime_app_hide_cb`, revealing the Wristrix
  Continue button; `docs/screenshots/device-ime-check-closed.png`).
- Spanish autocorrect (`qeu` + space → `Que ` with next-word suggestions),
  double-space period (`Ok` + two fast spaces → `Ok. ` plus next-sentence
  auto-capitalization), and synthetic straight-line glide typing (`t` → `p`
  → `Tipo `) in Wristboard Lab.
- Haptic calls reach `feedbackd` (`edbus_vibrate_monotone`, 9–12 ms) from the
  Wristboard process; the project owner confirmed the vibration is clearly
  felt on the wrist.
- Number-only PIN pad works on the watch (project owner confirmation). Real
  finger glide typing on the glass also works (project owner confirmation).
- Microphone chip shows the `Voice input isn't available` placeholder toast.
- Wristboard works as the full-screen IME in another third-party app:
  **Mensajes** (`com.samsung.message`) new-message recipient field, with the
  send action arrow and typed text committed to the field (nothing sent).
- Shift-cancel fix in Wristboard Lab: the first tap on an auto-capitalized
  empty field gives lowercase keys and commits `a`; the next tap gives
  one-shot uppercase and commits `S` (`aS`); a quick double-tap enters Caps
  Lock and keeps uppercase labels lit
  (`docs/screenshots/device-shift-lowercase-a.png`,
  `device-shift-uppercase-s.png`, `device-shift-caps-lock.png`).
- Rebuilt TPKs for Wristboard, Wristrix and Wristmap installed with the
  current signing roots on the reflashed rootfs (older Wristrix/Wristmap
  packages signed with the previous roots were uninstalled first) and launch
  on the watch.

### Known firmware quirk

- The stock IME Selector does not switch the active IME on this firmware;
  opening Wristboard Lab is required.
