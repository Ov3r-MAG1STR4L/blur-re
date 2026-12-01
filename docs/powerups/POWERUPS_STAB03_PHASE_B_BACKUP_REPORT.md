# POWERUPS-STAB-03 — Phase B : sauvegarde avant installation

- **Date** : 2026-11-30
- **Autorisation** : phase B uniquement.
- **Non fait** : aucune installation, aucune modification de `Blur_test`, de `plugins.lua` ou de `photocam.dll`, aucune compilation, aucun lancement, aucun commit, aucune suppression.

## 1. Actions effectuées

1. **Empreinte du build final contrôlée avant copie :** `1cb7d4fc152d8382dcc6ab900a0d542d285a78680ca9a0e8e1ddffd5f75a0d38`, identique à la valeur attendue.
2. **Création de `C:\Users\sanqu\Jeux_WII\sauvegardes_stab03\`.** Le dossier n'existait pas avant ; le script refusait de continuer s'il avait existé.
3. **Copie avec `cp -p`** (dates conservées). Les originaux n'ont été ni déplacés ni modifiés.
4. **Contrôle de chaque copie :** taille, SHA-256, et comparaison octet par octet avec `cmp`.
5. **Liste des empreintes :** `sauvegardes_stab03\SHA256SUMS.txt` (SHA-256 du fichier lui-même : `5fe47405…`).

**Précaution AMAX :** les deux copies de DLL portent l'extension `.sauvegarde`, et le dossier se trouve hors de `Blur_test`. Aucune copie ne peut être chargée par `d3d9.dll`. Contrôle : aucun fichier `*sauvegarde*` dans `Blur_test\amax\dlls`.

## 2. Manifeste

| # | Original | Sauvegarde (dans `sauvegardes_stab03\`) | Taille | SHA-256 | Résultat |
|---|---|---|---|---|---|
| 1 | `Blur_test\amax\dlls\railgun.dll` | `amax\dlls\railgun.dll.sauvegarde` | 194 560 | `84d74d0cda5c2ebfef1fdfefe677ce89e7aa1c980cec1c5b7113be97402386bf` | IDENTIQUE |
| 2 | `Blur_test\amax\dlls\railgun.txt` | `amax\dlls\railgun.txt` | 1 541 | `5cf024280c6ba622e19c86e79a5d8821c9ca7665ff81f1f0c50e2645cde7c469` | IDENTIQUE |
| 3 | `Blur_test\amax\plugins\railgun\railgun.lua` | `amax\plugins\railgun\railgun.lua` | 3 807 | `043fa167e3d8dbdc818d13e27843eb22e8b5149292d38590cf011b83c1a155af` | IDENTIQUE |
| 4 | `Blur_test\amax\plugins\plugins.lua` | `amax\plugins\plugins.lua` | 303 | `3a41e4230c25b35a7894a321a1b91de506c1b18ef130982fa1dcd6f23a7f5699` | IDENTIQUE |
| 5 | `Blur_test\amax\dlls\blur_mods.log` (présent) | `amax\dlls\blur_mods.log` | 10 970 | `3a2026d746c677eafd26078c60b540146344432a8e946039860eb9c00302b8af` | IDENTIQUE |
| 6 | `Blur_test\amax\dlls\railgun.log` (présent) | `amax\dlls\railgun.log` | 144 151 | `888aefb1ecde6fa859e671a7918a38558f7f170f784bff09b89bd2397a3fd71a` | IDENTIQUE |
| 7 | `scratchpad\stab02_b1_build\blur_mods.dll` (build final) | `build_final\blur_mods_stab02_final.dll.sauvegarde` | 195 072 | `1cb7d4fc152d8382dcc6ab900a0d542d285a78680ca9a0e8e1ddffd5f75a0d38` | IDENTIQUE |

- Les deux journaux attendus étaient présents ; aucun n'a été inventé.
- Chemin complet du scratchpad : `C:\Users\sanqu\AppData\Local\Temp\claude\49938f2b6223e363\3a526648-39a7-4a01-94d9-c46a6172485d\scratchpad\`. Il n'a pas été nettoyé.

## 3. Vérifications complémentaires

- **Les originaux de `Blur_test` n'ont pas changé.** Leurs empreintes, recalculées après la copie, sont les mêmes qu'en phase A.
- **`railgun.dll.bak` (v8)** est toujours en place : `ee0f2ab5…`.
- **Sauvegardes antérieures intactes :** `natif\_backups_stab02_avant` et `natif\_backups_stab02_b1_avant` passent `sha256sum -c`. Les autres dossiers `_backups_*` n'ont pas été touchés.

## 4. Anomalies et risques restants

- **Aucune anomalie.**
- **Le build final existe maintenant à deux endroits** : le scratchpad et `sauvegardes_stab03\build_final\`. En phase C, il faudra installer depuis la copie durable, après avoir recontrôlé son empreinte, puis la renommer en `railgun.dll` dans `Blur_test`.
- **Disque C: toujours plein à 99 %.**

## 5. Verdict

**CONFORME**

## 6. Prochaine action proposée (phase C, sur autorisation distincte)

1. Recontrôler les empreintes : sauvegardes, DLL finale, Lua et TXT prévus.
2. Copier :
   - `build_final\…sauvegarde` vers `Blur_test\amax\dlls\railgun.dll` ;
   - `natif\railgun\railgun.lua` (`c6827a52…`) vers `Blur_test\amax\plugins\railgun\railgun.lua` ;
   - `natif\railgun\railgun.txt` (`49266314…`) vers `Blur_test\amax\dlls\railgun.txt`.
3. Ajouter `require("railgun.railgun"),` dans `plugins.lua`, sans BOM, en fins de ligne LF, sans toucher aux autres lignes.
4. Recalculer toutes les empreintes et écrire le rapport d'installation. Ne pas lancer Blur.
