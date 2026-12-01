# POWERUPS-STAB-03 — Phase C : rapport d'installation

- **Date** : 2026-11-30
- **Cible** : `C:\Users\sanqu\Jeux_WII\Blur_test` uniquement.
- **Non fait** : Blur n'a pas été lancé, rien n'a été recompilé, ni les sources ni `photocam.dll` n'ont été touchés, l'installation d'origine et `Blur_Online_Test` sont intacts, aucune suppression, aucun commit.

## 1. Contrôles avant installation (tous OK)

- **Les 7 sauvegardes de la phase B** passent `sha256sum -c`.
- **Build final** `sauvegardes_stab03\build_final\blur_mods_stab02_final.dll.sauvegarde` : `1cb7d4fc…`.
- **Sources** : `natif\railgun\railgun.lua` = `c6827a52…`, `natif\railgun\railgun.txt` = `49266314…`.
- **Fichiers installés** : identiques au manifeste de la phase B (`84d74d0c…`, `5cf02428…`, `043fa167…`, `3a41e423…`).
- **Fichiers témoins** : `railgun.dll.bak` = `ee0f2ab5…` et `photocam.dll` = `9e006a96…`, inchangés.
- **Blur n'était pas en cours d'exécution.**

## 2. Installation

| Destination dans `Blur_test` | Provenance | Avant (taille, SHA-256) | Après (taille, SHA-256) |
|---|---|---|---|
| `amax\dlls\railgun.dll` | `sauvegardes_stab03\build_final\…` | 194 560, `84d74d0c…` | **195 072, `1cb7d4fc152d8382dcc6ab900a0d542d285a78680ca9a0e8e1ddffd5f75a0d38`** |
| `amax\dlls\railgun.txt` | `blur_tools\natif\railgun\railgun.txt` | 1 541, `5cf02428…` | **1 699, `4926631474645691d78abdcae73865448ccbaffc469ac603252cfa65530ef291`** |
| `amax\plugins\railgun\railgun.lua` | `blur_tools\natif\railgun\railgun.lua` | 3 807, `043fa167…` | **3 988, `c6827a52ac2d1abc693518cba9236917f5773b0143621a44ee95a80807588f20`** |
| `amax\plugins\plugins.lua` | modifié sur place | 303, `3a41e423…` | **332, `b77b2606c6ed45dd7defd42a96da2eaad811e5b120e6aac60d552f00bf2097e8`** |

**Modification de `plugins.lua`**, faite au niveau des octets avec contrôles préalables :
- refus prévu en cas de BOM, de fins de ligne CR ou de ligne déjà présente ;
- une seule ligne ajoutée, `\trequire("railgun.railgun"),`, juste après `require("photoss.photoss"),` (avant l'accolade fermante).

## 3. Preuves de cohérence

- **Identité octet par octet (`cmp`) :**
  - DLL installée = build final ;
  - TXT installé = source ;
  - Lua installée = source.
- **`plugins.lua` :**
  - `diff` avec la sauvegarde : **une seule ligne ajoutée** (ligne 13), aucune autre ligne modifiée ;
  - `railgun.railgun` apparaît exactement 1 fois ;
  - pas de BOM (le fichier commence par `ret`), aucun caractère CR (fins de ligne LF).
- **Autres plugins inchangés** : `resprays`, `laps`, `block_popups`, `solo`, `fps`, `revs`, `musicctl`, `ai19`, `photoss`. `hello` et `foo` restent en commentaire.
- **Une seule DLL Railgun** dans `amax\dlls`. Les DLL chargées sont `aimods`, `b2gravity`, `photocam` et `railgun`.
- **Sauvegardes de la phase B** toujours intactes (`sha256sum -c`).
- **Fichiers témoins** : `railgun.dll.bak` (`ee0f2ab5…`) et `photocam.dll` (`9e006a96…`) inchangés.
- **Cohérence des quatre éléments :**
  - la Lua appelle `.\amax\dlls\railgun.dll`, qui est bien la DLL installée, et en utilise les exports `railgun_on`, `railgun_off`, `railgun_only` ;
  - le TXT se trouve dans le dossier de la DLL, où celle-ci le lit, avec `mirror_particles 0` ;
  - la Lua est en mode v8 (`bolt = true`), comme le suppose la DLL STAB-02.

## 4. Retour arrière

Il suffit de recopier les 4 fichiers de `sauvegardes_stab03\amax\…` à leur place, en renommant `railgun.dll.sauvegarde` en `railgun.dll`, puis de vérifier leurs empreintes avec `SHA256SUMS.txt`.

## 5. Anomalies et points de vigilance

- **Aucune anomalie d'installation.**
- **Au premier lancement, `blur_mods.log` sera écrasé.** L'ancien journal est sauvegardé dans `sauvegardes_stab03`.
- **Ce que le premier journal devrait contenir :**
  - « skipped 0x4294C5 … (option off) » ;
  - « All 20 wanted Railgun patches (of 21) », soit 20 patchs du module, auxquels s'ajoute le crochet `Delete` : **21 sites au total** ;
  - « dll pinned » ;
  - « audio and reporter started » ;
  - les 6 sons chargés ;
  - « lan_on = … » au moment de régler une course perso.
- **`photocam.dll`** : il n'a jamais tourné avec le Multi-Manager, c'est un suspect à garder en tête en cas d'anomalie.
- **Disque C: plein à 99 %.**

## 6. Verdict

**CONFORME** : installation faite, cohérente et vérifiée. Blur n'a **pas** été lancé.

## 7. Prochaine action proposée (phase D, sur autorisation)

Premier lancement **solo**, depuis `Blur_test`, puis lecture des journaux :
- `blur_mods.log` ;
- le journal de chargement des plugins AMAX, s'il existe ;
- `photocam.log` et `aimods.log`, pour leur cohabitation.
