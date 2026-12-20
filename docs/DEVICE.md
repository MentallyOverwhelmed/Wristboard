# Device notes (Gear S3 Frontier, SM-R760, Tizen 4.0.0)

Everything below was observed on a physical **SM-R760 running Tizen 4.0.0**
(360×360, 180 px radius) reached over Wi-Fi with `sdb` from the Tizen SDK.
Where something is still unverified it is marked as such.

## Build, install and activate

On the development machine:

```bash
./scripts/test.sh          # host unit tests (615 checks)
./scripts/preview.sh       # 18 PNG previews + contact sheet
./scripts/build.sh         # cross build + signed TPK
~/tools/tizen-sdk/tools/sdb connect <watch-ip>:26101
./scripts/install.sh       # push TPK + pkgcmd install
```

`./scripts/install.sh` uses the full SDK's `sdb` (`~/tools/tizen-sdk-full/tools/sdb`
or `~/tools/tizen-sdk/tools/sdb`). The watch IP changes with Wi-Fi; if
`sdb devices` is empty ask the owner to reconnect/recharge the watch. The
shell runs as `owner` (uid 5001); there is no root.

The TPK installs both apps in one package (`com.wristboard.tizen`, name
"Wristboard Keyboard"):

```bash
# IME list: enable "Wristboard Keyboard" (is_enabled=1 in .ime_info.db)
sdb shell app_launcher -s org.tizen.inputmethod-setting-list

# Activate Wristboard as the active ISE
sdb shell app_launcher -s com.wristboard.tizen.lab
```

On this firmware the stock **IME Selector** (`org.tizen.inputmethod-setting-selector`)
updates its radio button but does **not** tell ISF to switch the active ISE
(`/opt/usr/home/owner/.config/.scim/global` stays `ise-multilingual` and
Samsung keeps appearing). Opening **Wristboard Lab** once fixes this: Lab
calls the hidden `isf_control_set_active_ime("com.wristboard.tizen")` from
`libscim-1.0.so.8` (the app holds `http://tizen.org/privilege/imemanager`),
after which the global config shows:

```
/DefaultIseUuid = com.wristboard.tizen
```

and the IME process starts (`Wristboard IME starting`, `IME created`).
`ime_manager_is_ime_enabled()` can report `enabled=0` even with
`is_enabled=1` in the database; activation still works. The IME must still be
enabled from the IME list first.

Check on the device:

```bash
sdb shell "grep DefaultIseUuid /opt/usr/home/owner/.config/.scim/global"
sdb shell "dlogutil -d | grep -E 'Wristboard' | tail -20"
```

## Verified on hardware

Tested in **Wristrix** (`com.wristrix.tizen`, "Sign in" field) and in
**Wristboard Lab**:

- Full-screen IME appears when the Wristrix field gains focus; logs show
  `ime_set_size(360,360) -> 0`, `context layout=0 password=0 return_key=0`,
  `ime_request_surrounding_text -> 0`, `surrounding_text len=… cursor=…`.
- Letters QWERTY + Spanish `ñ`/`ES` render; typing `Hola` shows suggestions
  (`hola`); tapping the suggestion commits to the Wristrix field (capture
  `device-ime-committed.png`).
- **Existing-text seeding**: focusing a field that already contains `H`
  requests surrounding text, seeds the buffer and shows `ha` / `hay`
  suggestions (`device-ime-seeded.png`).
- **Word replacement**: typing `hol` and tapping `hola` replaces the word in
  place and appends a space (`device-ime-replaced.png`). Backspace deletes
  single and repeated characters in the field.
- Hiding the keyboard with the chevron calls `ime_request_hide -> 0` and the
  system reports `ime_app_hide_cb`; focus returns to Wristrix.
- `?123` switches to the symbols page, `ABC` returns; the emoji page renders
  real colour emoji (glyphs from `/usr/share/fallback_fonts/BreezeColorEmoji.ttf`)
  and tapping one commits it to the app (`device-ime-emoji.png`).
- Wristboard Lab: idle, typing with suggestions, chevron → full toolbar,
  emoji page and colour emoji in the preview line.

### Bugs found and fixed on hardware

- **Replacement race**: forwarding `ime_send_key_event(BackSpace)` in the same
  action as `ime_commit_string` could deliver the BackSpaces *after* the new
  letters, producing e.g. `HolHo` instead of `Hola `. Fix: `ImeEditor::delete_backward`
  now uses `ime_delete_surrounding_text(-count, count)` (ordered with
  commits; returns 0 on Wristrix/EFL fields). Key events remain only as a
  fallback when that call fails (it logs an error).
- **Focus seeding**: without requesting surrounding text and calling
  `KeyboardController::external_text_changed()` after seeding, suggestions
  and auto-cap did not refresh for existing text. Fixed and verified.

## IME bridge notes

- `ime_delete_surrounding_text` is declared in `inputmethod.h`; the Tizen 4.0
  device library `libcapi-ui-inputmethod.so.0` exports it.
- `ime_request_hide()` is **not** in Tizen 4.0's public `inputmethod.h`; it is
  declared `extern "C"` in `tizen-app/src/ime_main.cpp` and returns 0 on this
  firmware.
- `ime_request_surrounding_text(-1, 0)` and the `on_surrounding_text`
  callback work on Wristrix/EFL fields.
- ISF kills the IME process when it sits in the background (AMD logs
  `STATUS_BG` / `Auto restart soft ISE`) and relaunches it on the next focus.
  In-memory editor state does not survive; buffers are rebuilt from
  surrounding text at focus time.

## Input injection and screenshots (no root)

`/opt/usr/home/owner` shell with `input_generator_tool`:

```bash
sdb shell "input_generator_tool touch tap 180 157 1"     # tap
sdb shell "input_generator_tool touch long_tap 180 278 600"
sdb shell "input_generator_tool touch swipe 100 130 250 180"
sdb shell "input_generator_tool key 1 1"                 # Back/Home
sdb shell "input_generator_tool key 0 1"                 # Power
```

Screenshots are written to `/opt/usr/media/DCIM/Screenshots/<name>.png` by
`screen_capture name.png`; pull them with `sdb pull`. When the charger is
connected the charging overlay dims the screen and can swallow the first tap
after a screenshot; wait briefly, take a fresh screenshot and retry if a tap
did not register.

## Device database inspection

The IME database is copied off the device before querying with host `sqlite3`
(direct `sqlite3` on the device fails):

```bash
sdb pull /opt/usr/home/owner/.applications/dbspace/.ime_info.db /tmp/opencode/ime.db
sqlite3 /tmp/opencode/ime.db "select * from ime_info;"
```

Expected: row for `com.wristboard.tizen` with `is_enabled = 1`.

## Unverified / limitations

The following are covered by host tests and previews but were **not**
verified on the physical watch or not yet observed reliably:

- **PIN / number-only layout** (`NUMBERONLY`) in a real host field.
- **Glide typing** with a continuous finger stroke on glass (the synthetic
  swipe injector cannot produce arbitrary curved paths; the decoder and trail
  are unit-tested and preview-rendered).
- **Double-space period** and **autocorrect** timing (the 330 ms double-space
  window is shorter than the tap-injection latency used during testing), and
  haptic feel, the microphone placeholder toast, and behavior inside other
  third-party Tizen apps besides Wristrix.
- The stock **IME Selector** still does not activate Wristboard; use
  Wristboard Lab to switch.

No temporary helper apps remain installed on the watch; only the Wristboard
TPK and the existing apps are present.
