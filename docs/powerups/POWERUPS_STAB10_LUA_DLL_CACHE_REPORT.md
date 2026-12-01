# POWERUPS-STAB-10 — La Lua garde les commutateurs de la DLL

- **Date** : 2026-12-01.
- **Périmètre** : `natif\railgun\railgun.lua` uniquement.
- **Installé** (même jour, sur autorisation) : `Blur_test\amax\plugins\railgun\railgun.lua` = `013c5790…` ; ancienne version sauvegardée dans `sauvegardes_stab10\amax\plugins\railgun\` (`67730e13…`, `SHA256SUMS.txt`). DLL inchangée, rien lancé.
- **Statut** : **validé en jeu** le 2026-12-01 (§7), avec un défaut distinct découvert en carrière (STAB-11).

## 1. Défaut traité

Il vient de la session P0 (`P0_VALIDATION_REPORT.md` §3).
- **Constat** : 7 lignes `lan_on = 2` au menu, puis plus aucune après le départ de la première course.
- **Conséquences** : Railgun Off est ignoré, et « Railgun seul » donne des Railguns et des Bolts.
- **Cause probable** : `package.loadlib(".\\amax\\dlls\\railgun.dll", …)` utilise un chemin relatif au dossier courant, et ce chemin ne résout plus une fois la course chargée.

## 2. Correction

| Élément | Rôle |
|---|---|
| `load_dll()` | résout **ensemble** `railgun_on`, `railgun_off` et `railgun_only`, une seule fois, puis les garde dans `fns`. Si l'une manque, rien n'est gardé, `print_api` reçoit l'erreur et la fonction renvoie `false` (nouvel essai au prochain appel) |
| `wrap()` | appelle `load_dll()` au premier écran où l'enveloppe s'installe, c'est-à-dire au menu, quand le chemin relatif fonctionne |
| `tell_dll(mode)` | appelle la fonction gardée. Si la DLL n'a jamais été atteinte : `print_api` « mode … not sent » |
| `version` | 0.2 → 0.3 |

La DLL est épinglée (résidente jusqu'à la fin du processus), donc les pointeurs gardés restent valides. Le reste du fichier (STAB-08 : `user`, `capture`, `restore_user`, `hook_bank`, injection « Bolt + aléatoire ») est inchangé.

## 3. Fichiers

| Fichier | SHA-256 |
|---|---|
| `natif\railgun\railgun.lua` avant | `67730e134de02bb188ad7636648deeb736871cc665928168e3983f0cbdce6677` (172 lignes) |
| `natif\railgun\railgun.lua` après | `013c5790381efe7e409a660952b4c4aef57c585b7d1d470919a3e4395f90701f` (198 lignes, 8 094 o) |
| Sauvegarde | `natif\_backups_stab10_avant\railgun.lua` + `SHA256SUMS.txt` |
| Diff | `rapports_powerups\STAB10_RAILGUN_LUA.diff` |

## 4. Contrôles statiques

Il n'y a pas d'interpréteur Lua sur la machine.

| Contrôle | Résultat |
|---|---|
| BOM | absent |
| Fins de ligne | 198 CRLF, aucun LF seul |
| Blocs `function` / `do` / `if` ↔ `end` | 36 / 36, profondeur jamais négative, finale 0 |
| Parenthèses, accolades | équilibrées |
| Lua 5.1 | `ipairs`, `package.loadlib`, tables : rien de plus récent |

## 5. Limite

Si l'hypothèse est fausse (par exemple, `loadlib` réussit mais l'appel est perdu ailleurs), ce correctif ne change rien. Les nouveaux messages `print_api` ne s'affichent que dans la console AMAX, pas dans `blur_mods.log`. Le test le tranchera : si `lan_on` reste muet après la première course, l'hypothèse tombe.

## 6. Validation (session courte, ~15 min, un seul lancement)

| # | Réglage | Attendu (piste) | Attendu (journal) |
|---|---|---|---|
| 1 | course perso, 8 cochés, aléatoire ON, Railgun On | Railguns + bonus d'origine | `lan_on = 2` |
| 2 | même course, Railgun **Off** | aucun Railgun | `lan_on = 0` **après** la 1re course |
| 3 | Railgun seul, retour à l'écran principal, puis course | **uniquement des Railguns** | `lan_on = 3` jusqu'au départ |
| 4 | Shunt + Railgun | Shunts + Railguns | `lan_on = 2` |
| 5 | une épreuve de carrière | aucun Railgun | `lan_on = 2` |

**Retour arrière** : recopier `_backups_stab10_avant\railgun.lua` (ou, en jeu, `67730e13…`).

## 7. Résultat de la session de validation (2026-12-01, journal 17:13)

Journaux sauvegardés (hors dépôt) : `rapports_powerups\logs_STAB10_20261201_1733\`.

| # | Observé (utilisateur) | Journal | Verdict |
|---|---|---|---|
| 1 | Railguns | `lan_on = 2` | **réussi** |
| 2 | Railgun Off : aucun Railgun | `lan_on = 0` (7 lignes) | **réussi** |
| 3 | Railgun seul : uniquement des Railguns | `lan_on = 3` **après** une course (ligne 75, après 12 destructions), 65 tirs dans cette course | **réussi** (défaut P0 corrigé) |
| 4 | Shunt + Railgun : les deux | `lan_on = 2` après la course « seul » (ligne 192) | **réussi** |
| 5 | carrière : **une IA a tiré un Railgun** | `lan_on = 2` (ligne 215), puis 1 destruction | **échec**, cause ci-dessous |

Total : 90 tirs, 33 voitures, 83 murs, 2 boucliers, 90 destructions. Aucun plantage.

Le journal ne marque pas le départ des courses : le découpage course par course est déduit de l'ordre des lignes et des destructions.

**Preuve du correctif** : des changements de mode (`3`, puis `2`) arrivent à la DLL **après** une course, ce qui n'arrivait jamais en P0. L'hypothèse du chemin relatif est donc confirmée par l'effet.

### Railgun d'IA en carrière : cause (CODE, CONFIRMÉ par lecture)

- Une IA qui ramasse un Railgun (type 10) reçoit à la place un Bolt, et `armed[véhicule] = 1` (`pick`, crochet 0x47CC60).
- Son prochain Bolt tiré devient un Railgun (`bolt_setup` : `armed[f]` → `super_setup`), puis `armed[f] = 0`.
- **`armed[]` n'est jamais remis à zéro entre deux courses.** Une IA qui finit la course 4 avec un Railgun non tiré garde `armed = 1`. En carrière, le même numéro de véhicule tire un **Bolt d'origine**, et celui-ci devient un Railgun.
- Les emplacements de la carrière ne créent toujours pas de Railgun (STAB-06). C'est une **fuite d'état**, pas un tirage.

**Correctif proposé (STAB-11, DLL, à autoriser)** :
- vider `armed[]` dans `Railgun_SetLanOn`, appelé par la Lua avant **chaque** course (perso et carrière, `PrepLoading`) ;
- ajouter une ligne de journal « race setup » pour délimiter les courses.

Il faut recompiler `blur_mods.dll` et la réinstaller. Limite : un « Recommencer » depuis le menu pause ne repasse peut-être pas par `SetupRace`. Une fuite resterait alors possible, mais dans le même mode de course.
