#!/usr/bin/env bash
# Generate the TWO self-signed signing roots Tizen requires + a leaf for each,
# exported as PKCS#12 with LEGACY encryption (the Tizen 4.0 CLI's old Java
# cannot read AES-encrypted .p12). Nothing here is device- or person-specific:
# replace the subject fields with your own.
#
# Output (in ./out, mode 0700; private files mode 0600):
#   author_root.pem / author_root.key      -> goes in the tizen-developer domain
#   dist_root.pem   / dist_root.key        -> goes in the tizen-public    domain
#   author.p12  (CN=You)                   -> author signature
#   dist.p12    (CN=You Distributor)       -> distributor signature
#   author.pwd / dist.pwd                  -> p12 passphrases (back these up!)
#
# If no passphrase is given, a random one is generated and written only to the
# .pwd files. You can also pass it via SIGNING_PASSPHRASE or as the first arg.
set -euo pipefail

umask 077
PASS="${SIGNING_PASSPHRASE:-${1:-$(openssl rand -hex 24)}}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
D="$ROOT/out"; mkdir -p "$D"; chmod 700 "$D"

mk_root () { # name  CN
  openssl genrsa -out "$D/$1.key" 2048
  openssl req -new -x509 -key "$D/$1.key" -out "$D/$1.pem" -days 7300 -sha256 \
    -subj "/CN=$2/O=Homebrew" \
    -addext "basicConstraints=critical,CA:TRUE" \
    -addext "keyUsage=critical,keyCertSign,cRLSign"
}
mk_leaf () { # name  CN  caname
  openssl genrsa -out "$D/$1.key" 2048
  openssl req -new -key "$D/$1.key" -out "$D/$1.csr" -subj "/CN=$2"
  printf "basicConstraints=CA:FALSE\nkeyUsage=digitalSignature,nonRepudiation,keyEncipherment\n" > "$D/$1.ext"
  openssl x509 -req -in "$D/$1.csr" -CA "$D/$3.pem" -CAkey "$D/$3.key" -CAcreateserial \
    -out "$D/$1.crt" -days 3650 -sha256 -extfile "$D/$1.ext"
}
mk_p12 () { # name  leafname  caname
  openssl pkcs12 -export -out "$D/$1.p12" -inkey "$D/$2.key" -in "$D/$2.crt" \
    -certfile "$D/$3.pem" -passout "pass:$PASS" -name "$2" \
    -legacy -keypbe PBE-SHA1-3DES -certpbe PBE-SHA1-3DES -macalg sha1
}

mk_root author_root "My Author Root"
mk_root dist_root   "My Dist Root"
mk_leaf author  "You"             author_root
mk_leaf dist    "You Distributor" dist_root
mk_p12  author  author  author_root
mk_p12  dist    dist    dist_root

printf '%s' "$PASS" > "$D/author.pwd"
printf '%s' "$PASS" > "$D/dist.pwd"
chmod 600 "$D"/*.key "$D"/*.p12 "$D"/*.pwd

echo
echo "SHA-1 fingerprints (go into fingerprint_list.xml):"
echo "  author root (tizen-developer): $(openssl x509 -in "$D/author_root.pem" -noout -fingerprint -sha1 | cut -d= -f2)"
echo "  dist   root (tizen-public)   : $(openssl x509 -in "$D/dist_root.pem"   -noout -fingerprint -sha1 | cut -d= -f2)"
echo
echo "Passphrases were written to $D/author.pwd and $D/dist.pwd (mode 0600)."
echo "Next steps:"
echo "  1. ./tools/check_signing_material.sh"
echo "  2. ./tools/register_profile.sh"
echo "  3. Back up ./out OUTSIDE the repository, e.g.:"
echo "       ./tools/backup_signing_material.sh /path/outside/repo/wristboard-signing-\$(date +%F).tar.gz"
echo "  4. Bake $D/author_root.pem + $D/dist_root.pem into the watch rootfs with:"
echo "       python3 ./tools/patch_rootfs.py rootfs.img $D/author_root.pem $D/dist_root.pem"
echo "     (and reflash rootfs.img in Odin/NetOdin; see the repository signing doc)"
