# POWERUPS-STAB-11 — Railgun d'IA vidé à chaque course

- **Date** : 2026-12-01.
- **Périmètre** : `natif\modules\railgun\railgun_module.c`, fonction `Railgun_SetLanOn` uniquement.
- **Installé** (sur autorisation) : `Blur_test\amax\dlls\railgun.dll`.
- **Statut** : **non validé en jeu**.

## 1. Défaut

Session de validation STAB-10 : en carrière, une IA a tiré un Railgun (1 tir au journal).

La cause est confirmée à la lecture du code :
- une IA qui ramasse un Railgun reçoit un Bolt, et `armed[véhicule] = 1` ;
- son prochain Bolt tiré devient un Railgun ;
- `armed[]` n'était **jamais** remis à zéro, donc un Railgun non tiré passait à la course suivante, carrière comprise.

## 2. Correction

`Railgun_SetLanOn` est appelée par la Lua avant chaque course : écrans de course perso, et `PrepLoading` en carrière (vu au journal : `lan_on = 2` avant l'épreuve de carrière). Elle vide maintenant `armed[]` et écrit `lan_on = N (race setup: AI railguns cleared)`.

Les appels faits en quittant un écran de menu vident aussi un tableau déjà vide : sans effet.

## 3. Fichiers

| Élément | Valeur |
|---|---|
| Source avant | sauvegarde `natif\_backups_stab11_avant\railgun_module.c` (+ `SHA256SUMS.txt`) |
| Diff | 8 lignes ajoutées, 1 supprimée (fonction `Railgun_SetLanOn`) |
| Build | `build.bat` (`cl /O2 /W3 /LD /MT`), **0 avertissement**, 195 072 o |
| DLL installée | `F3F25A3EFAD382083AE0B945F5D38A92CE33BBB68B892371B093A982E0339910` (non reproductible octet pour octet : chaque build a sa propre empreinte) |
| DLL d'avant | `1cb7d4fc152d8382dcc6ab900a0d542d285a78680ca9a0e8e1ddffd5f75a0d38`, sauvegardée dans `sauvegardes_stab11\amax\dlls\railgun.dll` (+ `SHA256SUMS.txt`) |
| Exports | `railgun_on`, `railgun_off`, `railgun_only` présents |

## 4. Limite

Un « Recommencer » depuis le menu pause ne passe peut-être pas par `SetupRace`. Un Railgun d'IA non tiré pourrait alors rester, mais dans le même mode de course.

## 5. Validation (session courte, un seul lancement)

| # | Réglage | Attendu |
|---|---|---|
| 1 | Railgun seul, 9 IA, 1 tour | Railguns ; journal : `lan_on = 3 (race setup…)` |
| 2 | juste après : une épreuve de carrière | **aucun Railgun**, ni ramassé ni tiré par une IA ; journal : `lan_on = 2 (race setup…)` puis **aucune** ligne « railgun destroyed » |
| 3 | (facultatif) refaire 1 puis 2 une fois de plus | idem |

**Retour arrière** : recopier `sauvegardes_stab11\amax\dlls\railgun.dll` dans `Blur_test\amax\dlls\`.
