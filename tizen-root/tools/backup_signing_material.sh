#!/usr/bin/env bash
# Archive the local signing material (keys, certs, p12s and .pwd files) into a
# mode-0600 tar.gz OUTSIDE the repository. Keep the backup private: it contains
# unencrypted private keys and passphrases.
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
OUT="$SIGNING_OUT"
DEST="${1:-}"
if [ -z "$DEST" ]; then
  echo "Usage: $0 /path/outside/repo/signing-backup-$(date +%F).tar.gz" >&2
  exit 2
fi

for f in author_root.pem dist_root.pem author.key dist.key author_root.key dist_root.key \
         author.p12 dist.p12 author.pwd dist.pwd; do
  [ -s "$OUT/$f" ] || { echo "error: missing $OUT/$f" >&2; exit 1; }
done

DEST_DIR="$(cd "$(dirname "$DEST")" && pwd)"
DEST="$DEST_DIR/$(basename "$DEST")"
if git -C "$DEST_DIR" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
  echo "error: refusing to write signing backup inside a git worktree: $DEST_DIR" >&2
  exit 1
fi

umask 077
tar -C "$(dirname "$OUT")" -czf "$DEST" "$(basename "$OUT")"
chmod 600 "$DEST"
echo "Wrote $DEST ($(stat -c '%s' "$DEST") bytes, mode 600)"
echo "SHA-256: $(sha256sum "$DEST" | cut -d' ' -f1)"
echo "Restore with: tar -xzf \"$DEST\" -C ~/.local/share/wristboard-signing/"
echo "Then run ./tools/check_signing_material.sh and ./tools/register_profile.sh."
