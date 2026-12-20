#!/usr/bin/env python3
"""Bake YOUR two signing roots into a copy of the Gear S3 rootfs image.

Replaces the author/distributor root certificates in the Tizen trust store and
registers their SHA-1 fingerprints in the correct domains of
fingerprint_list.xml, so cert-svc will trust apps you signed.

Usage:
    python patch_rootfs.py rootfs.img author_root.pem dist_root.pem
Then:
    e2fsck -fn rootfs.img          # must be clean
    (repackage rootfs.img into an Odin AP tar.md5 with make_odin_tar.sh)

What it changes (all inside the image, offline):
  /usr/share/ca-certificates/tizen/tizen-developers-root.pem            <- author_root.pem
  /usr/share/ca-certificates/tizen/tizen-distributor-root-ca-public.pem <- dist_root.pem
  /usr/share/ca-certificates/fingerprint/fingerprint_list.xml
        tizen-developer domain  += author root SHA-1
        tizen-public    domain  += dist   root SHA-1

Requires:  pip install ext4   and   openssl on PATH
"""
import sys
import subprocess
import ext4_inplace as E

DEV = "/usr/share/ca-certificates/tizen/tizen-developers-root.pem"
DIS = "/usr/share/ca-certificates/tizen/tizen-distributor-root-ca-public.pem"
FPL = "/usr/share/ca-certificates/fingerprint/fingerprint_list.xml"


def sha1(pem_path):
    out = subprocess.check_output(["openssl", "x509", "-in", pem_path,
                                   "-noout", "-fingerprint", "-sha1"], text=True)
    # "SHA1 Fingerprint=AA:BB:..."
    return out.strip().split("=", 1)[1].strip().upper()


def add_fp(xml, domain, fp, comment):
    key = 'name="%s"' % domain
    if key not in xml:
        raise ValueError("domain %s not found in fingerprint_list.xml" % domain)
    s = xml.index(key)
    end = xml.index("</CertificateDomain>", s)
    if fp in xml[s:end]:
        return xml  # already present
    ins = '        <FingerprintSHA1>%s</FingerprintSHA1><!-- %s -->\n    ' % (fp, comment)
    close = xml.index(">", s) + 1   # just after the opening <CertificateDomain ...>
    return xml[:close] + "\n" + ins + xml[close:]


def main():
    if len(sys.argv) != 4:
        print(__doc__)
        sys.exit(2)
    img, author, dist = sys.argv[1], sys.argv[2], sys.argv[3]

    a_pem = open(author, "rb").read()
    d_pem = open(dist, "rb").read()
    a_fp = sha1(author)
    d_fp = sha1(dist)
    print("author root SHA-1 :", a_fp)
    print("dist   root SHA-1 :", d_fp)

    E.write_file(img, DEV, a_pem)
    print("replaced", DEV)
    E.write_file(img, DIS, d_pem)
    print("replaced", DIS)

    xml = E.read_file(img, FPL).decode("latin1")
    xml = add_fp(xml, "tizen-developer", a_fp, "author root")
    xml = add_fp(xml, "tizen-public", d_fp, "distributor root")
    E.write_file(img, FPL, xml.encode("latin1"))
    print("updated", FPL)
    print("\nDone. Now run: e2fsck -fn", img)


if __name__ == "__main__":
    main()
