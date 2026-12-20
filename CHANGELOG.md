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
- Host test suite (615 checks), 18-state PNG preview generator with contact
  sheet, Tizen cross-build script, sdb install script and local CI with TPK
  content/secret checks.
- Documentation: `README.md`, `AGENTS.md`, `docs/ARCHITECTURE.md`,
  `docs/DESIGN.md`, `docs/DEVICE.md`, and device screenshots.

### Fixed (found during device testing)

- **IME word replacement race**: using forwarded BackSpace key events
  together with `ime_commit_string` could reorder deletes after commits
  (observed `HolHo` instead of `Hola ` in Wristrix). Deletion now uses
  `ime_delete_surrounding_text(-count, count)`, ordered with commits; key
  events remain as fallback. Verified in Wristrix.
- **Focus seeding**: focusing a field with existing text now requests
  surrounding text, seeds the editor buffer and calls
  `KeyboardController::external_text_changed()` so suggestions and
  auto-capitalization refresh. Verified in Wristrix (`H` → `ha`, `hay`).

### Verified on the watch

- TPK builds, signs, installs and launches both apps.
- Wristboard IME enabled and made active (`/DefaultIseUuid =
  com.wristboard.tizen` via Wristboard Lab), appears full-screen in Wristrix,
  commits text, accepts suggestions, replaces existing words, deletes single
  and repeated characters, switches to symbols and emoji pages, inserts colour
  emoji, and hides via `ime_request_hide -> 0`.

### Not yet verified on hardware

- PIN/number-only layout in a real field, continuous finger glide typing,
  double-space period / autocorrect timing, haptic feel, microphone toast,
  and behavior in other third-party apps besides Wristrix.
- The stock IME Selector does not switch the active IME on this firmware;
  opening Wristboard Lab is required.
