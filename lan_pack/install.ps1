# Blur "Reversed Maps" LAN pack: install / update / uninstall (reversible), update check.
# The pack folder goes inside the Blur folder (next to Blur.exe). Install backs up every game file it replaces into
# <Blur>\Blur_Reversed_Maps_backup (outside the pack folder: it survives replacing the pack folder by a newer version)
# and lists the files it adds (added.txt). Installing over an older version first puts the game back, then installs.
# No self-elevation (antivirus false positives on the music pack, 2026-11-13): the player runs as admin if needed.
param([switch]$Uninstall, [switch]$Check, [string]$Repo = "Ov3r-MAG1STR4L/blur-reversed-maps")
$ErrorActionPreference = "Stop"
$pack = $PSScriptRoot
$game = Split-Path $pack -Parent
$files = Join-Path $pack "files"
$backup = Join-Path $game "Blur_Reversed_Maps_backup"
$state = @("added.txt", "version.txt")                       # backup's own files, never copied into the game
$plugins = Join-Path $game "amax\plugins\plugins.lua"
$requires = @('require("ai19.ai19"),')
$version = (Get-Content (Join-Path $pack "VERSION.txt") -TotalCount 1).Trim()
$fr = (Get-UICulture).TwoLetterISOLanguageName -eq "fr"
function T($f, $e) { if ($fr) { $f } else { $e } }
function Stop-Pack($msg) { Write-Host ""; Write-Host $msg -ForegroundColor Red; exit 1 }
function Installed { if (Test-Path (Join-Path $backup "version.txt")) { (Get-Content (Join-Path $backup "version.txt") -TotalCount 1).Trim() } elseif (Test-Path $backup) { "1.0" } }

function Get-Latest {
    # notice only: nothing is downloaded; $null when offline or no release yet
    try {
        [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
        $r = Invoke-RestMethod "https://api.github.com/repos/$Repo/releases/latest" -TimeoutSec 5 -Headers @{ "User-Agent" = "BlurReversedMaps" }
        $r.tag_name.TrimStart("v")
    } catch { $null }
}
function Show-Update {
    $latest = Get-Latest
    if (-not $latest) { Write-Host (T "Impossible de vérifier les mises à jour (hors ligne ?)." "Could not check for updates (offline?)."); return }
    if ([version]$latest -gt [version]$version) {
        Write-Host ""
        Write-Host (T "Nouvelle version disponible : $latest (ce dossier : $version)." "New version available: $latest (this folder: $version).") -ForegroundColor Yellow
        Write-Host "https://github.com/$Repo/releases/latest"
        return $true
    }
    Write-Host (T "Ce dossier est la dernière version ($version)." "This folder is the latest version ($version).")
}

function Restore-Game {
    # put back every replaced file, remove every added file and the folders the pack created
    $added = @(Get-Content (Join-Path $backup "added.txt") -ErrorAction SilentlyContinue | Where-Object { $_ })
    foreach ($rel in $added) { $p = Join-Path $game $rel; if (Test-Path $p) { Remove-Item $p -Force } }
    Get-ChildItem $backup -Recurse -File | Where-Object { $state -notcontains $_.Name -or $_.DirectoryName -ne $backup } | ForEach-Object {
        $dst = Join-Path $game $_.FullName.Substring($backup.Length + 1)
        New-Item -ItemType Directory -Force (Split-Path $dst) | Out-Null
        if (Test-Path $dst) { Set-ItemProperty $dst -Name IsReadOnly -Value $false }
        Copy-Item $_.FullName $dst -Force
    }
    $added | ForEach-Object { $d = Split-Path (Join-Path $game $_); while ($d.Length -gt $game.Length) { $d; $d = Split-Path $d } } |
        Sort-Object -Unique | Sort-Object Length -Descending |
        Where-Object { (Test-Path $_) -and -not (Get-ChildItem $_ -Recurse -File) } | ForEach-Object { Remove-Item $_ -Recurse -Force }
    Remove-Item $backup -Recurse -Force
}

Write-Host "Blur - Reversed Maps $version"
Write-Host ""
if ($Check) {
    $i = Installed
    Write-Host $(if ($i) { T "Installé dans le jeu : version $i." "Installed in the game: version $i." } else { T "Pas installé dans le jeu." "Not installed in the game." })
    if (Show-Update) {
        if ((Read-Host (T "Ouvrir la page de téléchargement ? (O/N)" "Open the download page? (Y/N)")) -match "^[oOyY]") { Start-Process "https://github.com/$Repo/releases/latest" }
    }
    exit 0
}

if (-not (Test-Path (Join-Path $game "Blur.exe"))) {
    Stop-Pack (T "Blur.exe introuvable dans $game.`nCe dossier doit être DANS le dossier de Blur, à côté de Blur.exe (voir LISEZMOI.txt)." `
                 "Blur.exe not found in $game.`nThis folder must be INSIDE the Blur folder, next to Blur.exe (see README.txt).")
}
if (Get-Process -Name "Blur" -ErrorAction SilentlyContinue) { Stop-Pack (T "Blur est ouvert : ferme-le, puis relance." "Blur is running: close it, then run this again.") }
try { $probe = Join-Path $game ".write_test"; [IO.File]::WriteAllText($probe, ""); Remove-Item $probe -Force }
catch { Stop-Pack (T "Windows interdit d'écrire dans $game.`nClic droit sur ce fichier .bat > « Exécuter en tant qu'administrateur »." `
                     "Windows does not allow writing to $game.`nRight-click this .bat file > ""Run as administrator"".") }

# v1.0 test builds kept their backup inside their own folder (pack_backup): move it next to the game, where updates find it
if (-not (Test-Path $backup)) {
    $old = Get-ChildItem $game -Directory | ForEach-Object { Join-Path $_.FullName "pack_backup" } | Where-Object { Test-Path $_ } | Select-Object -First 1
    if ($old) { Move-Item $old $backup }
}

if ($Uninstall) {
    if (-not (Test-Path $backup)) { Stop-Pack (T "Le pack n'est pas installé : rien à faire." "The pack is not installed: nothing to do.") }
    Restore-Game
    Write-Host (T "Pack désinstallé : le jeu est revenu exactement comme avant." "Pack uninstalled: the game is back exactly as it was.") -ForegroundColor Green
    exit 0
}

if (-not (Test-Path $plugins)) { Stop-Pack (T "AMAX n'est pas installé (amax\plugins\plugins.lua absent) : le pack en a besoin." "AMAX is not installed (no amax\plugins\plugins.lua): the pack needs it.") }
$prev = Installed
if ($prev) {
    Write-Host (T "Version $prev déjà installée : remise du jeu d'origine, puis installation de la $version..." "Version $prev already installed: restoring the original game, then installing $version...")
    Restore-Game
}
New-Item -ItemType Directory -Force $backup | Out-Null
$addedList = Join-Path $backup "added.txt"
New-Item -ItemType File -Force $addedList | Out-Null        # written as we go: an interrupted install can still be undone
Set-Content (Join-Path $backup "version.txt") $version
Get-ChildItem $files -Recurse -File | ForEach-Object {
    $rel = $_.FullName.Substring($files.Length + 1)
    $dst = Join-Path $game $rel
    if (Test-Path $dst) {
        $b = Join-Path $backup $rel
        New-Item -ItemType Directory -Force (Split-Path $b) | Out-Null
        Copy-Item $dst $b -Force
        Set-ItemProperty $dst -Name IsReadOnly -Value $false
    } else { Add-Content $addedList $rel }
    New-Item -ItemType Directory -Force (Split-Path $dst) | Out-Null
    Copy-Item $_.FullName $dst -Force
}
# plugins.lua: the player's own list, plus our require lines (never replaced)
$b = Join-Path $backup "amax\plugins\plugins.lua"
New-Item -ItemType Directory -Force (Split-Path $b) | Out-Null
Copy-Item $plugins $b -Force
Set-ItemProperty $plugins -Name IsReadOnly -Value $false
$lua = Get-Content $plugins -Raw
foreach ($r in $requires) {
    if ($lua -notmatch [regex]::Escape($r.TrimEnd(','))) { $lua = $lua -replace '\}\s*$', "`t$r`n}`n" }
}
# UTF-8 WITHOUT BOM: Windows PowerShell 5 -Encoding UTF8 writes EF BB BF, which Lua 5.1 rejects (AMAX error
# "error loading module amax.plugins.plugins": no plugin loads at all, 2026-11-30, see drone_pack/install.ps1)
[IO.File]::WriteAllText($plugins, $lua.TrimStart([char]0xFEFF), (New-Object Text.UTF8Encoding $false))
$n = @(Get-Content $addedList).Count
Write-Host (T "Pack $version installé : $n fichiers ajoutés, $((Get-ChildItem $backup -Recurse -File).Count - 2) sauvegardés." `
              "Pack $version installed: $n files added, $((Get-ChildItem $backup -Recurse -File).Count - 2) backed up.") -ForegroundColor Green
Write-Host (T "IMPORTANT : désinstalle le pack avant de jouer en ligne." "IMPORTANT: uninstall the pack before playing online.") -ForegroundColor Yellow
Show-Update | Out-Null
