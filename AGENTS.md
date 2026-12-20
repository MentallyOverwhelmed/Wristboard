# AGENTS.md — working notes for Wristboard

This file is for future contributors and coding agents. Read it before editing.

## What this project is

Wristboard is a full-screen, Gboard-Wear–style keyboard for **Tizen 4.0
wearables** (target: Samsung Gear S3 Frontier, SM-R760, 360×360, Tizen 4.0.0).
One Tizen package (`com.wristboard.tizen`) contains two UI apps:

- `com.wristboard.tizen` — the real **system IME** (`exec=wristboard-ime`,
  `nodisplay=true`, category `http://tizen.org/category/ime`).
- `com.wristboard.tizen.lab` — **Wristboard Lab** (`exec=wristboard-lab`), a
  demo app hosting the same keyboard full-screen. On launch it also makes
  Wristboard the active system keyboard (see *IME activation*).

UI text, code, comments and docs are in **English**. The user-facing
conversation with the project owner is in **Spanish**.

## Architecture in one minute

- `core/` is portable C++17 (no EFL/Tizen dependencies except cairo/freetype
  for rendering). It contains layout, controller, themes, renderer,
  dictionaries, glide decoder, emoji tables, settings serialization and UTF-8
  helpers. The controller talks to the host through the `Editor` interface
  (`core/include/wristboard/editor.h`).
- `tizen-app/` is a thin EFL shell:
  - `src/wb_shell.cpp` / `inc/wb_shell.h`: `KeyboardSession` (Evas pointer input
    → controller, 30 Hz tick, render to cairo ARGB surface → Evas image),
    `Haptics`, settings file under `app_get_data_path()`, font paths.
  - `src/ime_main.cpp`: implements `Editor` on top of the Tizen IME C API and
    runs the `ime_run` lifecycle.
  - `src/lab_main.cpp`: implements `Editor` with an in-memory buffer and
    activates the system IME.
- `scripts/` holds every build/test/install step; `docs/` holds design and
  device documentation; `docs/screenshots/` holds device captures and host
  previews.

More detail: `docs/ARCHITECTURE.md`, `docs/DESIGN.md`, `docs/DEVICE.md`.

## Build / test commands

```bash
./scripts/test.sh        # host unit tests (expects: 639 checks, 0 failures)
./scripts/preview.sh     # 18 PNG previews -> build/preview/ (+ contact sheet)
./scripts/build.sh       # Tizen cross build + signed TPK (needs full SDK)
./scripts/install.sh     # install TPK on connected watch via sdb + pkgcmd
./scripts/local-ci.sh    # everything above + TPK content/secret checks
```

- SDK discovery: `$TIZEN_SDK`, `~/tools/tizen-sdk-full`, or
  `~/tools/tizen-sdk`. Signing profile: `wristrix-tizen` (override with
  `TIZEN_PROFILE`). `tizen package` prints `IOException on cleanup phase`
  after a successful package — the TPK is still produced.
- GCC split: compile with gcc-9.2, link with gcc-6.2 against the wearable-4.0
  device rootstrap. `scripts/build.sh` already encodes include paths and
  libraries; if you add a library, update `LINK_LIBS` there.
- After changing rendering/layout, regenerate previews and inspect the PNGs
  visually (use the `read` tool on the images) before committing.

## Coding conventions

- C++17, 2-space indent, ~100 column limit, `snake_case` functions/variables,
  `PascalCase` types, trailing underscore for private members, anonymous
  namespaces for helpers. Follow the style of the file you edit.
- Keep geometry constants in `core/include/wristboard/layout.h` and the overlay
  geometry in `core/include/wristboard/keyboard.h` (`overlay_ui`). Tests use
  these constants; avoid magic numbers duplicated in renderer and layout.
- The round screen is 360×360 with a 180 px radius. Every tappable key must fit
  inside the circle; `core/tests/test_main.cpp` asserts this.
- Controller state changes go through `after_change()` (clears
  `tools_override_`, refreshes suggestions, rebuilds keys). When the host
  changes the text around the caret without a keystroke, call
  `KeyboardController::external_text_changed()`.
- Haptics: `pulse(ms)` inside the controller; the shell drains it.
- New features need unit tests in `core/tests/test_main.cpp` and, when visual,
  a state in `core/tests/preview_main.cpp`.
- The Lab and IME must behave identically; put behaviour in `core/`, not in the
  shells.

## IME bridge rules (learned on hardware)

- **Commit vs delete ordering**: `ime_send_key_event(BackSpace, …, forward=true)`
  travels a different input path than `ime_commit_string`. Combining them in
  one action (suggestion accept, autocorrect, glide, double-space, replacing a
  composing word) races: commits can land before the BackSpaces and corrupt the
  field. Delete with `ime_delete_surrounding_text(-count, count)` (ordered with
  commits, returns 0 on Wristrix/EFL fields); keep forwarded BackSpace events
  only as fallback when `ime_delete_surrounding_text` fails (it logs an error).
- **On focus** (`ime_app_show_cb`) call `ime_request_surrounding_text(-1, 0)`
  and seed the editor buffer in `on_surrounding_text`; then call
  `external_text_changed()` so suggestions/auto-cap refresh for existing text.
- `ime_app_show_cb` must also `apply_context(context)` (layout, password mode,
  return key) and `reset_context()` on the controller.
- `ime_request_hide()` is not declared in Tizen 4.0's public `inputmethod.h`;
  it is declared `extern "C"` in `ime_main.cpp`. It returns 0 on the watch.
- **IME activation**: the stock IME Selector (`org.tizen.inputmethod-setting-selector`)
  updates its radio UI but on this firmware did not change the active ISE
  (`/opt/usr/home/owner/.config/.scim/global` stayed `ise-multilingual`,
  Wristrix kept Samsung). Calling the hidden libscim symbol
  `isf_control_set_active_ime("com.wristboard.tizen")` from a process holding
  `http://tizen.org/privilege/imemanager` works; Lab does this on launch via
  `dlopen("libscim-1.0.so.8")`. The IME must still be enabled first (IME List
  prompt, `is_enabled=1` in `.ime_info.db`).
- ISF kills/restarts the IME process when it sits in the background (AMD logs
  `STATUS_BG` / `Auto restart soft ISE`) and relaunches it when a field gains
  focus. Do not assume IME state survives between focus sessions; `ImeEditor`
  buffers are rebuilt from surrounding text on focus.

## Device testing without root

- `sdb` is at `~/tools/tizen-sdk/tools/sdb`; the watch is reached over Wi-Fi
  (`sdb connect <ip>:26101`, target `SM-R760`). The watch IP can change; if
  `sdb devices` is empty, ask the owner to reconnect/charge the watch. If it
  stays `unauthorized` with no dialog on the watch after a stock rootfs flash,
  rename `com.samsung.sdbd-syspopup` in the rootfs before flashing with
  `tizen-root/tools/disable_sdbd_popup.sh` (details in
  `tizen-root/WRISTBOARD.md`).
- Shell runs as `owner` (uid 5001); no root. Do not try to `chmod`/execute
  files from `/tmp` or poke privileged vconf files.
- Input injection (`input_generator_tool`): tap `touch tap x y 1`, long press
  `touch long_tap x y delay`, swipe `touch swipe x1 y1 x2 y2`, hardware
  Back/Home `key 1 1`, Power `key 0 1`. Screenshot:
  `screen_capture name.png` then pull from
  `/opt/usr/media/DCIM/Screenshots/name.png`.
- Quirks seen with the charger connected: the charging overlay dims the screen
  and can swallow the first tap after a screenshot; take a fresh screenshot
  after a short wait and retry if a tap appears not to register.
- Logs: `dlogutil -d | grep -E 'Wristboard|ISF_PANEL_EFL|AMD'`. Wristboard uses
  the tag `Wristboard`. The ring buffer is short.
- IME DB: copy `/opt/usr/home/owner/.applications/dbspace/.ime_info.db` off the
  device before querying with host `sqlite3`. Active ISE: read
  `/opt/usr/home/owner/.config/.scim/global` (`/DefaultIseUuid`).

See `docs/DEVICE.md` for the full checklist and exact commands.

## Signing roots and watch rootfs

- Signing material lives outside every repository; on this host it is
  `~/.local/share/wristboard-signing/out` (mode `0700`, private files `0600`).
  Its `.pwd` files are required by the `wristrix-tizen` profile; back up the
  whole `out/` directory with `tizen-root/tools/backup_signing_material.sh`
  and verify with `check_signing_material.sh`. Never commit keys, `.p12`,
  `.pwd`, certificates, firmware images or `tizen-root/out/`.
- The patched watch rootfs trusts the current author root
  (`81:BB:DC:66:F0:0D:D7:78:7D:A2:C4:C5:52:AE:7F:4B:E5:DE:51:7F`) and
  distributor root
  (`DA:AC:DC:B6:2A:7F:2F:D3:F4:6C:72:29:4E:E6:82:7A:2D:F6:29:FE`). Do not
  regenerate roots unless you also re-patch and reflash the rootfs.
- The full toolkit flow and recovery instructions are in
  `tizen-root/WRISTBOARD.md`; `tizen-root/tools/check_rootfs.py` verifies a
  patched `rootfs.img` before flashing. If `sdb` stays `unauthorized` without
  a watch prompt after a stock rootfs flash, `tizen-root/tools/disable_sdbd_popup.sh`
  disables the stock `com.samsung.sdbd-syspopup` prompt before flashing (opt-in;
  this weakens watch-side sdb authentication).

## Git and repository rules

- Commit identity: `MentallyOverwhelmed <149969711+MentallyOverwhelmed@users.noreply.github.com>`.
- Remote: private GitHub repo `MentallyOverwhelmed/Wristboard`, branch `main`.
- Use Conventional Commits (e.g. `feat(core): …`, `fix(ime): …`, `docs: …`).
- **Never commit** build output (`build/`, `tizen-app/build/`), TPKs, signing
  keys/certificates/profiles, passwords, runtime settings, device databases or
  emoji fonts. `.gitignore` covers these; `scripts/local-ci.sh` checks tracked
  files and the TPK contents.
- Keep the project owner's watch clean: uninstall temporary helper apps after
  testing.

## Definition of done for a change

1. `./scripts/test.sh` passes (update the expected count in README/AGENTS when
   adding checks).
2. `./scripts/preview.sh` regenerated and visually checked when rendering
   changed.
3. `./scripts/local-ci.sh` passes.
4. If IME/shell behaviour changed: rebuild, `./scripts/install.sh`, verify on
   the watch (Wristrix field and/or Lab), and update `docs/DEVICE.md` /
   `CHANGELOG.md` with what was actually observed. Document honestly what
   remains unverified.
