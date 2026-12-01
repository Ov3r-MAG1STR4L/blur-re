# POWERUPS-STAB-03 — Phase A : audit préalable (lecture seule)

- **Date** : 2026-11-30
- **Ce qui a été fait** : lectures, `sha256sum`, `stat`, `find`, `tasklist`, `df`.
- **Ce qui n'a pas été fait** : aucun fichier du projet ni de `Blur_test` n'a été modifié ; rien installé, rien lancé. Le seul fichier écrit est ce rapport.

## 1. Rapports existants

| Fichier | Taille | SHA-256 |
|---|---|---|
| `rapports_powerups\POWERUPS_RECOVERY_01_FINAL_REPORT.md` | 26 413 | `e34ee064fdab41c9f94c3e3a9dd9250d3398939a85436d998db0db330ed37503` (même empreinte qu'à sa création) |
| `rapports_powerups\STAB02_AUDIT_FINAL.md` | 14 763 | `80b126eae052f57a5d487133f8c5b25dd6150284385ba68fad36f51369e47051` |
| `rapports_powerups\STAB02_PHASE_B.diff` | 21 416 | `ff928a3a…` |
| `rapports_powerups\STAB02_B1_RESIDENCE.diff` | 14 366 | `b9cd9a7c…` |

Les deux rapports sont présents et lisibles. C'est la première fois que l'empreinte de `STAB02_AUDIT_FINAL.md` est relevée : elle sert de référence à partir d'ici.

## 2. Build STAB-02 final

| Élément | Valeur |
|---|---|
| Chemin | `C:\Users\sanqu\AppData\Local\Temp\claude\49938f2b6223e363\3a526648-39a7-4a01-94d9-c46a6172485d\scratchpad\stab02_b1_build\blur_mods.dll` |
| Taille | 195 072 octets |
| SHA-256 | `1cb7d4fc152d8382dcc6ab900a0d542d285a78680ca9a0e8e1ddffd5f75a0d38` ✅ = valeur attendue |
| Date | 2026-11-30 20:32:49 |
| Architecture | x86 (machine 14C, vérifiée par `dumpbin` à la compilation) |

**Ne pas confondre avec le build intermédiaire**, dans `scratchpad\stab02_build\blur_mods.dll` : même taille (195 072 octets) mais SHA-256 `3e4f1edc…`, compilé à 17:14 avant la correction B1. Il **ne doit pas** être installé. Les deux fichiers ayant la même taille, seule l'empreinte permet de les distinguer.

**Sources du build :** les 6 fichiers copiés dans `stab02_b1_build` sont identiques à ceux du dépôt.

| Fichier | SHA-256 |
|---|---|
| `natif\blur_mods.c` | `36b1ef16…` |
| `natif\build.bat` | `063736de…` |
| `natif\common\custom_manager.c` | `083388b9…` |
| `natif\common\custom_manager.h` | `247193a6…` |
| `natif\modules\railgun\railgun_module.c` | `8e42f585…` |
| `natif\modules\railgun\railgun_module.h` | `a3bad96c…` |

## 3. Fichiers prévus pour l'installation

| Rôle | Source | Taille | SHA-256 | Contrôle |
|---|---|---|---|---|
| DLL | build final ci-dessus | 195 072 | `1cb7d4fc…` | ✅ |
| Lua | `blur_tools\natif\railgun\railgun.lua` | 3 988 | `c6827a52ac2d1abc693518cba9236917f5773b0143621a44ee95a80807588f20` | ligne 84 : `s.powerups.bolt, s.random_powerups = true, 1` ✅ |
| TXT | `blur_tools\natif\railgun\railgun.txt` | 1 699 | `4926631474645691d78abdcae73865448ccbaffc469ac603252cfa65530ef291` | ligne 21 : `mirror_particles 0` ✅ ; `damage 150`, `falloff 1 1 1` conservés |
| `plugins.lua` | à **modifier sur place** : ajouter une ligne `require("railgun.railgun"),` | — | — | voir §4 |

Destinations :
- `Blur_test\amax\dlls\railgun.dll` : nom attendu par la Lua (`.\amax\dlls\railgun.dll`) ;
- `Blur_test\amax\plugins\railgun\railgun.lua` ;
- `Blur_test\amax\dlls\railgun.txt` : lu dans le dossier de la DLL.

## 4. État actuel de `Blur_test`

| Fichier | Taille | Date | SHA-256 |
|---|---|---|---|
| `amax\dlls\railgun.dll` (= Multi-Manager joué le 29 nov.) | 194 560 | 2026-11-20 10:18 | `84d74d0cda5c2ebfef1fdfefe677ce89e7aa1c980cec1c5b7113be97402386bf` |
| `amax\dlls\railgun.dll.bak` (= v8) | 188 928 | 2026-11-18 21:03 | `ee0f2ab564a46019c5b64794bf70e40848e62c4898689daf5e69c30d2a208471` |
| `amax\dlls\railgun.txt` | 1 541 | 2026-11-18 20:55 | `5cf024280c6ba622e19c86e79a5d8821c9ca7665ff81f1f0c50e2645cde7c469` |
| `amax\plugins\railgun\railgun.lua` (`bolt = false`) | 3 807 | 2026-11-20 10:10 | `043fa167e3d8dbdc818d13e27843eb22e8b5149292d38590cf011b83c1a155af` |
| `amax\plugins\plugins.lua` | 303 | 2026-11-28 15:11 | `3a41e4230c25b35a7894a321a1b91de506c1b18ef130982fa1dcd6f23a7f5699` |
| `amax\dlls\blur_mods.log` (dernière session) | 10 970 | 2026-11-29 04:15 | à préserver, sera écrasé au lancement |
| `amax\dlls\railgun.log` (journal de la v8) | 144 151 | 2026-11-19 21:58 | à préserver |
| 6 × `amax\dlls\railgun_*.wav` | — | 2026-11-17 | inchangés, nécessaires |
| `Blur.exe` (copie de test, drapeau LAA) | — | — | `9528e197…` |
| `d3d9.dll` (proxy AMAX) | — | — | `50e0dbfd…` |
| `amax\dlls\lua_hooks.asi` | — | — | `9b1d87a4…` |

**`plugins.lua`** :
- 11 plugins actifs : `resprays`, `laps`, `block_popups`, `solo`, `fps`, `revs`, `musicctl`, `ai19`, `photoss`, plus `hello` et `foo` en commentaire.
- Fins de ligne LF, **pas de BOM** (le fichier commence directement par `ret`). C'est important : un BOM UTF-8 fait planter le chargement des plugins par AMAX (erreur déjà rencontrée).
- La ligne `require("railgun.railgun"),` existait dans `plugins.lua.avant_lan13`. Elle a été retirée depuis.

## 5. Chemins, casse, doublons, dépendances

- **Une seule DLL Railgun active**, `amax\dlls\railgun.dll`. Aucun `blur_mods.dll` dans `amax\dlls`, donc aucun risque de double chargement.
- **Le `.bak` n'est pas chargé :** `d3d9.dll` charge les modules de `amax\dlls`, et `railgun.dll.bak` n'a pas l'extension `.dll`.
- **Casse :** tout est en minuscules, comme les chemins de la Lua.
- **Fichiers `railgun_*.cycle` dans `animations\perks`** : ce sont les effets du Railgun, inchangés et non concernés.
- **Autres modules chargés en même temps :** `aimods.dll`, `b2gravity.dll`, `photocam.dll`, `lua_hooks.asi`.
  - Aucun de leurs sources (dépôt) ne cite l'une des 22 adresses du Railgun.
  - **Mais** le `photocam.dll` installé (`9e006a96…`, 29 nov. 18:15) n'est pas celui du dépôt (`23c86f62…`), et il est **plus récent que la dernière session** où le Multi-Manager a tourné (29 nov. 04:15). Leur cohabitation n'a donc jamais été vue avec cette version de photocam. Le contrôle des octets avant patch détecterait un conflit, avec un refus de chargement propre.
- **Dépendances de la DLL :** `kernel32` et `winmm` seulement (bibliothèque C intégrée).

## 6. `Blur_test` a-t-il changé depuis le dernier audit ?

**Non.** Les quatre fichiers concernés (DLL, `.bak`, `railgun.txt`, `railgun.lua`) et `blur_mods.log` ont les mêmes empreintes et les mêmes dates qu'à RECOVERY-01 et STAB-02. Aucun processus Blur n'est en cours (`tasklist`).

## 7. Sauvegarde et espace disque

- **Le dossier de sauvegarde n'existe pas encore**, c'est normal : il est prévu pour la phase B.
- **Proposition** : `C:\Users\sanqu\Jeux_WII\sauvegardes_stab03\`, **hors** de `amax\dlls`, pour qu'aucune copie de DLL ne soit jamais chargée par `d3d9.dll`.
- **Espace :** il reste **8,9 Go libres sur C:**, disque plein à 99 %. C'est largement suffisant pour une sauvegarde d'environ 0,4 Mo, mais le disque est presque plein (point de vigilance pour les journaux, `b2gravity.log` fait déjà 6 Mo).

## Anomalies et risques

1. **Le build final n'existe que dans le dossier temporaire** (scratchpad). Un nettoyage de Windows ou de Claude pourrait l'effacer. → En phase B, le copier aussi dans un endroit durable, `sauvegardes_stab03\build_final\`, et vérifier son empreinte avant de l'installer.
2. **Build intermédiaire de même taille** (`3e4f1edc…`) : l'installation doit se faire **par empreinte**, jamais par nom ou par taille.
3. **`photocam.dll` installé, différent du dépôt et jamais lancé avec le Multi-Manager.** Le risque est faible et un conflit serait détecté, mais en cas de comportement anormal au premier lancement, c'est un suspect à noter.
4. **Le premier lancement écrasera `blur_mods.log`** (ouvert en écriture) : il faut le sauvegarder en phase B.
5. **Disque plein à 99 %.**
6. **`railgun.lua` modifié dans git mais pas commité.** Ce n'est pas bloquant pour l'installation, puisque le contenu est vérifié par son empreinte.

## Verdict

**CONFORME.** Tous les éléments sont identifiés et cohérents, et `Blur_test` n'a pas changé. Aucune anomalie bloquante, à condition de traiter le point 1 en phase B.

## Prochaine action proposée (phase B, sur autorisation)

1. Créer `C:\Users\sanqu\Jeux_WII\sauvegardes_stab03\`.
2. Y copier :
   - les fichiers installés : `railgun.dll`, `railgun.txt`, `railgun.lua`, `plugins.lua`, `blur_mods.log`, `railgun.log` ;
   - la DLL finale `1cb7d4fc…` (dans `build_final\`).
3. Vérifier les empreintes des originaux et des copies, puis écrire un manifeste.
