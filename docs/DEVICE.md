# Device notes (Gear S3 Frontier, SM-R760, Tizen 4.0.0)

Everything below was observed on a physical **SM-R760 running Tizen 4.0.0**
(360×360, 180 px radius) reached over Wi-Fi with `sdb` from the Tizen SDK.
Where something is still unverified it is marked as such.

## Build, install and activate

On the development machine:

```bash
./scripts/test.sh          # host unit tests (639 checks)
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

Tested in **Wristrix** (`com.wristrix.tizen`, "Sign in" field),
**Mensajes** (`com.samsung.message`, new-message recipient field) and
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
- **Check action**: on the Wristrix sign-in field (`return_key=0`, blue check
  icon), tapping the check button sends Return and calls
  `ime_request_hide -> 0`; the system reports `ime_app_hide_cb` and reveals
  the Continue button (`docs/screenshots/device-ime-check-closed.png`).
  Send and arrow return-key actions leave the keyboard open.
- `?123` switches to the symbols page, `ABC` returns; the emoji page renders
  real colour emoji (glyphs from `/usr/share/fallback_fonts/BreezeColorEmoji.ttf`)
  and tapping one commits it to the app (`device-ime-emoji.png`).
- Wristboard Lab: idle, typing with suggestions, chevron → full toolbar,
  emoji page and colour emoji in the preview line.
- **Autocorrect** (Lab, Spanish): typing `qeu` + space commits `Que `
  (capitalization preserved) and shows next-word suggestions `tal` / `haces`
  (`docs/screenshots/device-ime-autocorrect.png`).
- **Shift behavior** (Lab): from the initial auto-capitalized empty field
  (uppercase key labels), the first Shift tap cancels auto-capitalization
  (lowercase labels) and typing commits a lowercase `a`
  (`docs/screenshots/device-shift-lowercase-a.png`); the next Shift tap
  enables one-shot uppercase and typing commits uppercase `S` (`aS`,
  `docs/screenshots/device-shift-uppercase-s.png`); a quick double-tap
  activates Caps Lock (accented arrow, uppercase labels stay lit after
  several letters, `docs/screenshots/device-shift-caps-lock.png`).
- **Double-space period** (Lab): typing `Ok` then two space taps inside the
  330 ms window commits `Ok. ` and auto-shifts to uppercase for the next
  sentence (`docs/screenshots/device-ime-double-space.png`).
- **Glide typing** (Lab): a synthetic straight swipe across the top letter row
  (`t` → `p`, 167 px) reproducibly decodes and commits a valid Spanish word,
  `Tipo ` (`docs/screenshots/device-ime-glide.png`). This exercises the real
  `touch_move` → glide detection → decoder → commit path. The injector only
  generates straight swipes; the project owner separately confirmed real
  finger glide typing on the glass.
- **Haptics**: taps in Lab reach `feedbackd` (`edbus_vibrate_monotone` with
  9–12 ms pulses attributed to the Lab process, e.g. pid 9237) with no
  `haptic open failed` errors. The project owner also confirmed on 2026-12-20
  that the vibration is clearly felt on the wrist.
- **Number-only/PIN field**: the project owner confirmed on 2026-12-20 that
  the number-only PIN pad works on the watch.
- **Microphone toast**: tapping the mic chip shows the 1.8 s placeholder toast
  `Voice input isn't available` (`docs/screenshots/device-ime-mic-toast.png`).
  Voice input itself is not implemented.
- **Other third-party app (Mensajes, `com.samsung.message`)**: focusing the
  recipient field of *Nuevo mensaje* starts Wristboard with
  `context layout=0 password=0 return_key=6`, shows the blue send-action arrow
  and commits the typed text `Hola` into the field. Nothing was sent
  (`docs/screenshots/device-ime-messages.png`).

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
- **Shift could not cancel auto-capitalization**: at an empty field or
  sentence start the Shift key rendered as active, but the first tap switched
  to explicit shift-on (still uppercase) because auto-capitalization and manual
  shift were conflated. Shift now has distinct Auto / Off / On / Caps states;
  verified on the watch in Wristboard Lab (first tap lowercase `a`, second tap
  one-shot uppercase `S`, double-tap Caps Lock).
- **Check action did not dismiss the keyboard**: tapping the blue check button
  on a Default/Done field (observed in Wristrix sign-in) sent Return but left
  the full-screen IME covering the app. `KeyboardController::commit_action()`
  now calls `editor_->hide()` for Default/Done and the PIN check key; Send and
  arrow actions keep their previous behavior. Verified on the watch
  (`ime_request_hide -> 0`, `ime_app_hide_cb`).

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
`input_generator_tool screen_capture <name>.png`; pull them with `sdb pull`
(`screen_capture` is not a standalone command on this firmware). When the
charger is connected the charging overlay dims the screen and can swallow the
first tap after a screenshot; wait briefly, take a fresh screenshot and retry
if a tap did not register.

`input_generator_tool touch tap x y <repeats>` repeats at roughly 400 ms
(measured 1/2/4 repeats ≈ 1.70/2.12/2.92 s on this watch), which is slower
than the 330 ms double-space / double-Shift window. To verify the double-space
period or the Shift double-tap, start two separate one-shot injector processes
with a ~120 ms stagger so both taps land inside the window; if the charging
overlay swallows a tap, retry from a fresh capture.

## Device database inspection

The IME database is copied off the device before querying with host `sqlite3`
(direct `sqlite3` on the device fails):

```bash
sdb pull /opt/usr/home/owner/.applications/dbspace/.ime_info.db /tmp/opencode/ime.db
sqlite3 /tmp/opencode/ime.db "select * from ime_info;"
```

Expected: row for `com.wristboard.tizen` with `is_enabled = 1`.

## Signing roots, rootfs patch and recovery

Wristboard's `wristrix-tizen` profile signs with a locally generated author
root and distributor root exported as legacy PKCS#12 (the Tizen 4.0 CLI cannot
read AES-encrypted `.p12`). On the maintainer host the signing material lives
outside every repository at `~/.local/share/wristboard-signing/out` (mode
`0700`, private files `0600`); it includes `author.p12`/`dist.p12` and their
`author.pwd`/`dist.pwd` files. Never put it in `/tmp` and never commit it.
Verify it and keep a private backup outside any git checkout:

```bash
cd tizen-root
./tools/check_signing_material.sh
./tools/backup_signing_material.sh /path/outside/repo/wristboard-signing-$(date +%F).tar.gz
./tools/register_profile.sh      # only if the SDK profile needs re-registering
```

The patched watch rootfs currently trusts these roots (2026-12-20):

- author root: `81:BB:DC:66:F0:0D:D7:78:7D:A2:C4:C5:52:AE:7F:4B:E5:DE:51:7F`
- distributor root: `DA:AC:DC:B6:2A:7F:2F:D3:F4:6C:72:29:4E:E6:82:7A:2D:F6:29:FE`

If the roots are regenerated or the material changes, patch the stock
`rootfs.img` again (`python3 tools/patch_rootfs.py rootfs.img out/author_root.pem
out/dist_root.pem`), verify (`python3 tools/check_rootfs.py ...` and
`e2fsck -fn rootfs.img`), repackage with `tools/make_odin_tar.sh` and reflash
rootfs via Odin/NetOdin/Thor (AP, Re-Partition OFF, Nand Erase OFF, Auto Reboot
ON; wait for `rootfs.img written and verified successfully`). The watch already
runs a custom no-verity ramdisk, so only rootfs needs reflashing after a root
change; a stock watch also needs the patched no-verity ramdisk. Signing
material and rootfs images must stay out of git. Full instructions are in
[`../tizen-root/WRISTBOARD.md`](../tizen-root/WRISTBOARD.md).

If `sdb devices` stays `unauthorized` and no authorization dialog appears on
the watch after flashing a stock rootfs, the stock `com.samsung.sdbd-syspopup`
prompt is not working (the earlier rooted rootfs had it disabled). Rename the
popup binary in the rootfs image before flashing with
`sudo tizen-root/tools/disable_sdbd_popup.sh rootfs.img`; `sdbd` then logs
`no popup program, authentication disabled` and accepts the host without the
watch prompt. Only do this on a watch and network you control; rename
`sdbd-syspopup.disabled` back to `sdbd-syspopup` to restore the stock prompt,
then repackage and reflash the rootfs as above.

**Observed on 2026-12-20:** after flashing the rootfs image with the popup
binary renamed, `sdb connect <watch-ip>:26101` immediately reached the watch
in `device` state with no watch dialog. The rebuilt Wristboard, Wristrix and
Wristmap TPKs were then installed with the current roots; the older Wristrix
and Wristmap packages signed with the previous roots had to be uninstalled
first (`Invalid certificate chain` on update). All three packages launch on
the refreshed rootfs.

## Known firmware quirk

All documented features and polish items are verified on the physical watch as
of 2026-12-20. Remaining firmware quirk:

- The stock **IME Selector** does not activate Wristboard; use Wristboard Lab
  to switch.

No temporary helper apps remain installed on the watch; only the Wristboard
TPK and the existing apps are present.
