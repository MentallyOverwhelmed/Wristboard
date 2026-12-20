#!/usr/bin/env bash
# Register the Tizen signing profile from ./out (or the directory passed as $1).
# Reads the passphrases from author.pwd / dist.pwd so they never appear in docs
# or repository files. The Tizen CLI still receives the password as an argument.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [ -z "${SIGNING_OUT:-}" ]; then
  if [ -f "$ROOT/out/author.p12" ]; then
    SIGNING_OUT="$ROOT/out"
  elif [ -f "$HOME/.local/share/wristboard-signing/out/author.p12" ]; then
    SIGNING_OUT="$HOME/.local/share/wristboard-signing/out"
  else
    SIGNING_OUT="$ROOT/out"
  fi
fi
OUT="${1:-$SIGNING_OUT}"
PROFILE="${TIZEN_PROFILE:-wristrix-tizen}"
TIZEN_SDK="${TIZEN_SDK:-$HOME/tools/tizen-sdk-full}"

if [ ! -x "$TIZEN_SDK/tools/ide/bin/tizen" ]; then
  for cand in "$HOME/tools/tizen-sdk-full" "$HOME/tools/tizen-sdk"; do
    if [ -x "$cand/tools/ide/bin/tizen" ]; then
      TIZEN_SDK="$cand"
      break
    fi
  done
fi
TIZEN_CLI="$TIZEN_SDK/tools/ide/bin/tizen"
if [ ! -x "$TIZEN_CLI" ]; then
  echo "error: Tizen CLI not found under $TIZEN_SDK; set TIZEN_SDK" >&2
  exit 1
fi

for f in author.p12 author.pwd dist.p12 dist.pwd; do
  if [ ! -s "$OUT/$f" ]; then
    echo "error: missing $OUT/$f (restore your signing backup or run tools/make_roots.sh)" >&2
    exit 1
  fi
done

AUTHOR_PASS="$(cat "$OUT/author.pwd")"
DIST_PASS="$(cat "$OUT/dist.pwd")"
trap 'unset AUTHOR_PASS DIST_PASS' EXIT

echo "==> Registering Tizen profile '$PROFILE' from $OUT"
"$TIZEN_CLI" security-profiles add -n "$PROFILE" -A -f \
  -a "$OUT/author.p12" -p "$AUTHOR_PASS" \
  -d "$OUT/dist.p12" -dp "$DIST_PASS"

echo "Registered profile '$PROFILE'. Verify with: $ROOT/tools/check_signing_material.sh"
