#!/bin/sh
# drone_pack = the drone / photo camera for any Blur install, online included (photocam.dll + plugin photoss).
# Own reversible installer (install.ps1, tracked; backups in pack_backup\, plugins.lua: one line added). Split
# from lan_pack/install.ps1 on 2026-11-30: that one now reads VERSION.txt, backs up to <Blur>\Blur_Reversed_Maps_backup
# and checks the reversed-maps repo for updates, none of which fits the drone pack.
# usage: drone_pack/make_pack.sh   (after natif/photocam/build.bat)
set -e
cd "$(dirname "$0")"
rm -rf files && mkdir -p files/amax/dlls files/amax/plugins/photoss
cp ../natif/photocam/photocam.dll files/amax/dlls/
# online: no dev key combos (F10 would freeze the local game in a race that goes on)
sed 's/^DebugKeyCombos=1/DebugKeyCombos=0/' ../natif/photocam/photocam.txt > files/amax/dlls/photocam.txt
cp ../mod_static/amax/plugins/photoss/photoss.lua files/amax/plugins/photoss/
grep -q '^DebugKeyCombos=0' files/amax/dlls/photocam.txt
grep -q 'photoss.photoss' install.ps1
echo "drone_pack ready: $(find files -type f | wc -l) files"
