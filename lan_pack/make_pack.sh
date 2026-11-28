#!/bin/sh
# lan_pack/files = a Reverse Studio build without the player-specific parts (music control, plugin list)
# usage: lan_pack/make_pack.sh ../blur_extracted/mods/reverse_studioN
set -e
cd "$(dirname "$0")"
rm -rf files && cp -r "$1" files
rm -rf files/amax/plugins/plugins.lua files/amax/plugins/musicctl files/amax/plugins/photoss files/audio   # photoss: drone / photo mode, not part of the reverse pack
# pack version (make_reverse.PACK_VERSION, also in the LAN tile's name): every LAN player needs the same one
(cd .. && python -c "import make_reverse; print(make_reverse.PACK_VERSION)") > files/REVERSE_PACK_VERSION.txt
# AI mods (natif/aimods, after Md's Blur Map Builder patch, MIT): the DLL and Md's licence
mkdir -p files/amax/dlls && cp ../natif/aimods/aimods.dll ../natif/aimods/LICENSE_aimods.txt files/amax/dlls/
cp ../natif/aimods/aimods.txt files/amax/dlls/
