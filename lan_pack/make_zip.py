#!/usr/bin/env python3
"""Build the public release zip of the "Reversed Maps" LAN pack: <JEUX>\\Blur_Reversed_Maps_v<VERSION>.zip, one folder
"Blur_Reversed_Maps" (goes next to Blur.exe; same name for every version, so updating = replacing the folder).
Run lan_pack/make_pack.sh <validated build> first. Prints the SHA-256 for the release notes.
usage: python lan_pack/make_zip.py [OUT.zip]"""
import hashlib, os, sys, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = ["Install.bat", "Uninstall.bat", "Check for updates.bat", "install.ps1", "VERSION.txt", "README.txt", "LISEZMOI.txt"]
STAMP = (2026, 1, 1, 0, 0, 0)                     # fixed dates: the same pack gives the same zip (and SHA-256)


def main(out=None):
    version = open(os.path.join(HERE, "VERSION.txt")).read().strip()
    data = open(os.path.join(HERE, "files", "REVERSE_PACK_VERSION.txt")).read().strip()
    # the tile says "Reversed Maps v<data>": the release's major number must be that same data version
    assert version.split(".")[0] == data, f"VERSION.txt {version} vs files/REVERSE_PACK_VERSION.txt {data}"
    out = out or os.path.join(HERE, "..", "..", f"Blur_Reversed_Maps_v{version}.zip")
    entries = [(os.path.join(HERE, f), f) for f in ROOT]
    for d, _, fs in os.walk(os.path.join(HERE, "files")):
        entries += [(os.path.join(d, f), os.path.relpath(os.path.join(d, f), HERE).replace(os.sep, "/")) for f in fs]
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for src, name in sorted(entries, key=lambda e: e[1]):
            b = open(src, "rb").read()
            if name in ROOT:                      # CRLF: cmd misreads .bat with LF; Notepad-friendly .txt
                b = b.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
            z.writestr(zipfile.ZipInfo("Blur_Reversed_Maps/" + name, STAMP), b, zipfile.ZIP_DEFLATED)
    sha = hashlib.sha256(open(out, "rb").read()).hexdigest()
    print(f"{os.path.abspath(out)}  {os.path.getsize(out) // 1024} Ko  {len(entries)} fichiers")
    print("SHA-256", sha)
    return out, sha


if __name__ == "__main__":
    main(*sys.argv[1:2])
