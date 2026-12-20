#!/usr/bin/env bash
# Local CI for Wristboard: shell lint, core tests, PNG previews, Tizen cross
# build, and TPK content / secret checks. Safe to run without a device.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

step() { printf '\n==> %s\n' "$*"; }
fail() { printf 'local-ci: FAIL: %s\n' "$*" >&2; exit 1; }

step "Shell syntax"
for s in scripts/*.sh; do
  bash -n "$s"
  printf '  ok  %s\n' "$s"
done

step "Core unit tests (host)"
./scripts/test.sh | tee build/local-ci-tests.log | tail -4
grep -q ' 0 failures' build/local-ci-tests.log || fail "unit tests reported failures"

step "Host previews (cairo + bundled fonts)"
if pkg-config --exists cairo freetype2 && [ -f tizen-app/res/fonts/Poppins-SemiBold.ttf ]; then
  ./scripts/preview.sh >/dev/null
  count=$(find build/preview -maxdepth 1 -name '*.png' ! -name 'contact-sheet.png' | wc -l)
  printf '  rendered %s preview PNGs\n' "$count"
else
  printf '  skipped (cairo/freetype dev packages or bundled fonts missing)\n'
fi

step "Tizen wearable cross build"
SDK="${TIZEN_SDK:-$HOME/tools/tizen-sdk-full}"
if [ -x "$SDK/tools/arm-linux-gnueabi-gcc-9.2/bin/arm-linux-gnueabi-g++" ]; then
  ./scripts/build.sh > build/local-ci-build.log 2>&1 || {
    tail -30 build/local-ci-build.log >&2
    fail "Tizen build failed (see build/local-ci-build.log)"
  }
  tail -2 build/local-ci-build.log

  step "TPK inspection"
  TPK="$(ls -t tizen-app/build/com.wristboard.tizen-*.tpk | head -1)"
  [ -f "$TPK" ] || fail "no TPK produced"
  python3 - "$TPK" <<'PY'
import sys, zipfile, xml.etree.ElementTree as ET

tpk = sys.argv[1]
z = zipfile.ZipFile(tpk)
names = set(z.namelist())
required = {
    "tizen-manifest.xml",
    "bin/wristboard-ime",
    "bin/wristboard-lab",
    "res/fonts/Poppins-SemiBold.ttf",
    "res/fonts/Poppins-Medium.ttf",
    "res/fonts/Poppins-Regular.ttf",
    "res/fonts/NotoSans-Regular.ttf",
    "res/licenses/OFL-Poppins.txt",
    "res/licenses/OFL-NotoSans.txt",
    "shared/res/wristboard.png",
}
missing = sorted(required - names)
assert not missing, f"TPK missing files: {missing}"

# Never ship secrets, local settings, device databases or emoji fonts.
for n in names:
    low = n.lower()
    assert not low.endswith((".pem", ".p12", ".pfx", ".key", ".jks", ".keystore")), f"secret in TPK: {n}"
    assert "settings.conf" not in low, f"runtime settings in TPK: {n}"
    assert low.endswith(".db") is False, f"database in TPK: {n}"
    assert "emoji" not in low, f"emoji font must come from the device, not the TPK: {n}"

manifest = ET.fromstring(z.read("tizen-manifest.xml"))
ns = {"t": "http://tizen.org/ns/packages"}
apps = {a.attrib["appid"]: a for a in manifest.findall("t:ui-application", ns)}
assert "com.wristboard.tizen" in apps and "com.wristboard.tizen.lab" in apps, sorted(apps)
ime = apps["com.wristboard.tizen"]
assert ime.find("t:category", ns).attrib["name"] == "http://tizen.org/category/ime"
assert ime.attrib.get("nodisplay") == "true"
assert apps["com.wristboard.tizen.lab"].attrib.get("nodisplay", "false") != "true"
privs = {p.text for p in manifest.findall("t:privileges/t:privilege", ns)}
for need in ("http://tizen.org/privilege/ime", "http://tizen.org/privilege/imemanager",
             "http://tizen.org/privilege/haptic"):
    assert need in privs, f"missing privilege {need}"

# Compressed executables inside the archive are ELF files.
for exe in ("bin/wristboard-ime", "bin/wristboard-lab"):
    assert z.read(exe)[:4] == b"\x7fELF", f"{exe} is not an ELF binary"
print(f"  TPK ok: {tpk} ({len(names)} entries, IME + Lab, privileges ok, no secrets/emoji fonts)")
PY
else
  printf '  skipped (Tizen SDK toolchain not found; set TIZEN_SDK)\n'
fi

step "Repository hygiene"
if git rev-parse --git-dir >/dev/null 2>&1; then
  if git ls-files | grep -E '(^|/)(build/|.*\.tpk$|.*\.pem$|.*\.p12$|.*\.key$|.*keystore.*|.*\.db$|settings\.conf$|.*Emoji.*\.ttf$)' >/dev/null; then
    fail "generated or secret files are tracked by git"
  fi
  printf '  no generated/secret files tracked\n'
fi

printf '\nlocal-ci: PASS\n'
