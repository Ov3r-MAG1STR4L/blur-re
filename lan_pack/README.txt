BLUR - REVERSED MAPS (LAN pack)
===============================
(Français : LISEZMOI.txt)

Full guide, with updates: https://github.com/Ov3r-MAG1STR4L/blur-reversed-maps
Download the pack ONLY from that page ("Releases").


WHAT THE PACK ADDS
------------------
  - 23 reversed tracks: name, thumbnail, minimaps, AI taking the shortcuts (except the LA River
    jump and the Russian Hill car park). They are in the custom race track list.
  - A "Reversed Maps v1" tile in the LAN multiplayer menu: one race per reversed track, power-ups on.
  - Custom races (LAN and split screen): up to 19 AI (20 cars), difficulty one step higher
    (Normal / Hard / Hardcore), AI with mods when the Mods option is on.
  - Career too: AI weave less, and Shannon (final boss) is tougher.


REQUIREMENTS
------------
  - Blur for PC with AMAX installed ("amax" folder next to Blur.exe).
  - About 150 MB of free disk space.
  - To play together on LAN: EVERY player with the same pack version.


INSTALL (step by step, beginners)
---------------------------------
  1. Close Blur.
  2. Before unzipping: right-click the downloaded zip > Properties > tick "Unblock" (bottom) > OK.
     Otherwise Windows shows "Windows protected your PC" when you run the pack
     (then: "More info" > "Run anyway").
  3. Find the Blur folder: right-click your Blur shortcut > "Open file location".
     Usually: C:\Program Files (x86)\Activision\Blur(TM)
  4. Unzip the "Blur_Reversed_Maps" folder INTO that folder, next to Blur.exe:
       C:\Program Files (x86)\Activision\Blur(TM)\Blur_Reversed_Maps\Install.bat
  5. Double-click Install.bat.
     If the window says Windows does not allow writing: right-click Install.bat >
     "Run as administrator".
  6. Wait for the green line "Pack 1.0 installed", then press a key.
  7. Start Blur as usual (with AMAX).


PLAY
----
  - Multiplayer > LAN: "Reversed Maps v1" tile.
  - Custom race: the reversed tracks are in the track list.
  - On LAN, every player needs the same version (the "v1" in the tile's name). Otherwise some
    players miss tracks: likely crash.


ONLINE (AMAX): UNINSTALL FIRST
------------------------------
  The pack changes files the game also uses online. Before playing online: Uninstall.bat.
  Afterwards: Install.bat to get the reversed tracks back.


UPDATE
------
  1. Double-click "Check for updates.bat": it tells which version is installed and whether a newer
     one exists (it downloads nothing, it only offers to open the page).
  2. Download the new zip from the page, close Blur.
  3. Delete the old Blur_Reversed_Maps folder, unzip the new one in the same place.
  4. Install.bat: it puts the original game back, then installs the new version, on its own.
  Never delete the "Blur_Reversed_Maps_backup" folder (next to Blur.exe) while the pack is
  installed: it holds your original files.


UNINSTALL
---------
  Uninstall.bat (as administrator if needed): every replaced file is put back, every added file is
  removed, the game is back exactly as it was. Then the Blur_Reversed_Maps folder can be deleted.


TROUBLESHOOTING
---------------
  - The window closes at once: you have an old test version; get the one from the page.
  - "Blur.exe not found": the folder is in the wrong place (see step 4).
  - "AMAX is not installed": install AMAX first (https://amax-emu.com).
  - Antivirus: a new zip holding scripts can be flagged by mistake (a "!ml" verdict = automatic
    guess). The .bat files and install.ps1 are plain text you can read before running them;
    amax\dlls\aimods.dll is the only compiled part (see "Advanced").
  - Crash in a custom race: open amax\dlls\aimods.txt (in the Blur folder), set Preset=off
    (AI without mods). Every player of the game the same.


ADVANCED
--------
  - Files changed: gamedata\xt (multiplayer.bin, amax.bin, air.bin, finalracebook.bin,
    loc\*.loc), gamedata\events\*.csv, gamedata\levels\<city>\ (actorpack.xt + the reversed
    tracks' .aid files), ui\data (ui_frontend.bpr, .ipf minimaps), amax\plugins\ai19,
    amax\dlls\aimods.*. One line require("ai19.ai19") is added to amax\plugins\plugins.lua
    (your plugin list is kept).
  - Backup: Blur_Reversed_Maps_backup\ = the original files it replaced (same folders),
    added.txt = files it added, version.txt = installed version.
  - Other mods (Blur Map Builder...) changing the same files: uninstall this pack BEFORE using
    them, then install it again afterwards. Otherwise uninstalling would put old files back over
    the other mod's.
  - AI mods (amax\dlls\aimods.txt): Preset=player (default), md (Md's picks) or off.
    aimods.dll applies Md's "AI with mods" patch in memory: Blur.exe is not modified.
  - Check the zip: in PowerShell, Get-FileHash .\Blur_Reversed_Maps_v1.0.zip
    and compare with the SHA-256 in the release notes.


CREDITS
-------
  - "AI with mods" patch: Md (MDPRO, Blur Map Builder), MIT licence, see
    files\amax\dlls\LICENSE_aimods.txt.
  - Thanks to the AMAX team for keeping Blur alive online.
  Fan-made, not affiliated with Activision or Bizarre Creations. Blur is a trademark of its owners.
