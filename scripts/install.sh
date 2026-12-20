#!/usr/bin/env bash
# Install a built Wristboard TPK onto a connected Tizen wearable.
set -euo pipefail

cd "$(dirname "$0")/.."

find_sdb() {
  local cand
  for cand in "${TIZEN_SDK:-}/tools/sdb" "$HOME/tools/tizen-sdk-full/tools/sdb" \
              "$HOME/tools/tizen-sdk/tools/sdb" "$(command -v sdb 2>/dev/null || true)"; do
    if [ -n "$cand" ] && [ -x "$cand" ]; then
      echo "$cand"
      return 0
    fi
  done
  return 1
}

SDB="$(find_sdb || true)"
if [ -z "$SDB" ]; then
  echo "error: sdb not found; install the Tizen SDK or put sdb on PATH" >&2
  exit 1
fi

TPK=""
LAUNCH=0
for arg in "$@"; do
  case "$arg" in
    --launch) LAUNCH=1 ;;
    *) TPK="$arg" ;;
  esac
done

if [ -z "$TPK" ]; then
  TPK="$(ls -t tizen-app/build/com.wristboard.tizen-*.tpk 2>/dev/null | head -1 || true)"
fi
if [ -z "$TPK" ] || [ ! -f "$TPK" ]; then
  echo "error: no TPK found; run scripts/build.sh first or pass a .tpk path" >&2
  exit 1
fi
TPK="$(cd "$(dirname "$TPK")" && pwd)/$(basename "$TPK")"

DEVICE="${SDB_SERIAL:-}"
if [ -z "$DEVICE" ]; then
  DEVICE="$("$SDB" devices | awk 'NR > 1 && $2 == "device" { print $1; exit }')"
fi
if [ -z "$DEVICE" ]; then
  echo "error: no authorized device detected — connect the watch and run sdb devices" >&2
  exit 1
fi

REMOTE="/opt/usr/home/owner/apps_rw/tmp/$(basename "$TPK")"
echo "==> Pushing $(basename "$TPK") to $DEVICE"
"$SDB" -s "$DEVICE" push "$TPK" "$REMOTE"
echo "==> Installing with pkgcmd"
"$SDB" -s "$DEVICE" shell "pkgcmd -w -i -t tpk -p $REMOTE"
"$SDB" -s "$DEVICE" shell "rm -f $REMOTE" >/dev/null 2>&1 || true
echo "Installed com.wristboard.tizen (IME + Lab)"
if [ "$LAUNCH" -eq 1 ]; then
  "$SDB" -s "$DEVICE" shell "app_launcher -s com.wristboard.tizen.lab"
fi
