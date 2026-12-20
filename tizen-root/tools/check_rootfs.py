#!/usr/bin/env python3
"""Verify offline that a Gear S3 rootfs image trusts the given signing roots.

Usage:
    python check_rootfs.py rootfs.img author_root.pem dist_root.pem

Checks that the trust-store certs match the supplied roots byte-for-byte (as
PEM) and that both SHA-1 fingerprints are present in the correct domains of
fingerprint_list.xml. Run `e2fsck -fn rootfs.img` as well before flashing.

Requires: pip install ext4, openssl on PATH.
"""
import sys
import subprocess
import ext4_inplace as E

DEV = "/usr/share/ca-certificates/tizen/tizen-developers-root.pem"
DIS = "/usr/share/ca-certificates/tizen/tizen-distributor-root-ca-public.pem"
FPL = "/usr/share/ca-certificates/fingerprint/fingerprint_list.xml"


def sha1(path):
    out = subprocess.check_output(
        ["openssl", "x509", "-in", path, "-noout", "-fingerprint", "-sha1"],
        text=True,
    )
    return out.strip().split("=", 1)[1].strip().upper()


def domain_fps(xml, domain):
    key = 'name="%s"' % domain
    start = xml.index(key)
    end = xml.index("</CertificateDomain>", start)
    return xml[start:end]


def main():
    if len(sys.argv) != 4:
        print(__doc__)
        sys.exit(2)
    img, author, dist = sys.argv[1], sys.argv[2], sys.argv[3]
    a_pem = open(author, "rb").read()
    d_pem = open(dist, "rb").read()
    a_fp = sha1(author)
    d_fp = sha1(dist)
    ok = True

    got_dev = E.read_file(img, DEV)
    got_dis = E.read_file(img, DIS)
    if got_dev != a_pem:
        print("MISMATCH:", DEV)
        ok = False
    else:
        print("ok:", DEV)
    if got_dis != d_pem:
        print("MISMATCH:", DIS)
        ok = False
    else:
        print("ok:", DIS)

    xml = E.read_file(img, FPL).decode("latin1")
    if a_fp in domain_fps(xml, "tizen-developer"):
        print("ok: author SHA-1 in tizen-developer:", a_fp)
    else:
        print("MISSING author SHA-1 in tizen-developer:", a_fp)
        ok = False
    if d_fp in domain_fps(xml, "tizen-public"):
        print("ok: distributor SHA-1 in tizen-public:", d_fp)
    else:
        print("MISSING distributor SHA-1 in tizen-public:", d_fp)
        ok = False

    print("\nRESULT:", "OK" if ok else "FAILED")
    print("Also run: e2fsck -fn", img)
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
