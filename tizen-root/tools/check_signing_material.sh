#!/usr/bin/env bash
# Verify the local signing material: files, permissions, p12 passphrases, root
# fingerprints, and whether the Tizen profile points at the same paths.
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

fail() { echo "error: $*" >&2; exit 1; }

for f in author_root.pem dist_root.pem author.p12 dist.p12 author.pwd dist.pwd; do
  [ -s "$OUT/$f" ] || fail "missing or empty $OUT/$f"
done

# Refuse group/world-readable directories or private files.
dir_mode="$(stat -c '%a' "$OUT")"
if [ "${dir_mode: -2}" != "00" ]; then
  echo "warning: directory $OUT is mode $dir_mode (tightening to 700)" >&2
  chmod 700 "$OUT"
fi
for f in author.key dist.key author_root.key dist_root.key author.p12 dist.p12 author.pwd dist.pwd; do
  [ -e "$OUT/$f" ] || continue
  mode="$(stat -c '%a' "$OUT/$f")"
  if [ "${mode: -2}" != "00" ]; then
    echo "warning: $OUT/$f is mode $mode (tightening to 600)" >&2
    chmod 600 "$OUT/$f"
  fi
done

for kind in author dist; do
  if openssl pkcs12 -legacy -in "$OUT/$kind.p12" \
       -passin "file:$OUT/$kind.pwd" -nokeys -noout >/dev/null 2>&1; then
    echo "  ok  $kind.p12 passphrase matches $kind.pwd"
  else
    fail "$kind.p12 cannot be opened with $kind.pwd"
  fi
done

echo "Root certificate SHA-1 fingerprints:"
echo "  author (tizen-developer): $(openssl x509 -in "$OUT/author_root.pem" -noout -fingerprint -sha1 | cut -d= -f2)"
echo "  dist   (tizen-public)   : $(openssl x509 -in "$OUT/dist_root.pem"   -noout -fingerprint -sha1 | cut -d= -f2)"

for cand in "$TIZEN_SDK/profile/profiles.xml" \
            "$HOME/.local/share/tizen-sdk-full/profile/profiles.xml" \
            "$HOME/.local/share/tizen-sdk/profile/profiles.xml"; do
  if [ -f "$cand" ] && grep -q "profile name=\"$PROFILE\"" "$cand"; then
    if grep -A4 "profile name=\"$PROFILE\"" "$cand" | grep -q "$OUT/author.p12"; then
      echo "  ok  profile '$PROFILE' in $cand points at $OUT"
    else
      echo "warning: profile '$PROFILE' in $cand does not point at $OUT" >&2
      echo "         run: $ROOT/tools/register_profile.sh \"$OUT\"" >&2
    fi
    exit 0
  fi
done
echo "warning: Tizen profile '$PROFILE' not found; run: $ROOT/tools/register_profile.sh \"$OUT\"" >&2
