# P0 — Rapport de validation en jeu (session du 2026-12-01)

- **Session** : `Blur_test`, un seul lancement (journal 14:52 → 15:53), fiche `P0_FICHE_TEST.md`, étapes 1 à 11 faites.
- **Installé** : `railgun.dll` `1cb7d4fc…`, `railgun.txt` `49266314…`, `railgun.lua` `67730e13…` (STAB-08).
- **Journaux sauvegardés** (hors dépôt) : `rapports_powerups\logs_P0_20261201_1556\` (`blur_mods.log`, `aimods.log`, `photocam.log`).
- **Verdict** : moteur du Railgun **solide** (225 tirs, 0 plantage, créations = destructions). En revanche, **le changement de mode n'atteint plus la DLL après la première course** : Railgun Off et Railgun seul **échouent**.

## 1. Ce que dit le journal

| Élément | Valeur |
|---|---|
| Démarrage | crochet `Delete` à 0xBA9D00, « All 20 wanted Railgun patches (of 21) », « skipped 0x4294C5 » (rétroviseur, option off), « dll pinned », « audio and reporter started », 6 sons chargés |
| Lignes `lan_on` | **7 lignes, toutes `lan_on = 2`, toutes avant la première course** (lignes 34-40, avant « railgun effects: own levels found ») |
| `lan_on = 0` / `lan_on = 3` | **aucune**, de toute la session |
| Compteurs finaux | 225 tirs, 92 voitures touchées, 267 murs traversés, 22 boucliers détruits |
| Destructions | 225 « railgun destroyed » = 225 tirs |
| « registry full », « railgun-only dropped » | aucune |

`Railgun_SetLanOn` écrit une ligne à **chaque** appel, même sans changement de valeur. Donc **aucun** appel `railgun_on/off/only` n'est arrivé à la DLL après le départ de la course de l'étape 2.

## 2. Résultats par étape

| # | Observé (utilisateur) | Tests | Verdict |
|---|---|---|---|
| 1 | le jeu se lance | T1 | **réussi** (journal conforme) |
| 2 | 8 cochés, aléatoire OFF : aucun Railgun | V2, T6 (STAB-07) | **réussi** (prévision STAB-06 confirmée) |
| 3 | Railguns et bonus d'origine ; tirs avant / arrière / murs / voitures / boucliers ; rétroviseur : projectile visible, **lumière du rayon absente** | T2, T9, T10, V3 | **réussi** ; rétroviseur : limite connue du moteur (fumées, lumières et phares n'y sont jamais rendus), voir §4 |
| 3 | tir d'une IA **inaudible** | T13, V8 | IA qui tirent : **réussi** ; son : **échec** (§4) |
| 4 | Railgun **Off** : des Railguns apparaissent et sont utilisables | T3, V5 | **échec** : `lan_on` resté à 2 |
| 5 | aucun bonus | T4 | **réussi** (le jeu coupe tout lui-même) |
| 6 | Railgun seul : **Railguns et Bolts** ; Bolt réactivé côté paramètres du jeu | L1, L3, T5, V6 | **échec** : la Lua a bien injecté « Bolt + aléatoire », mais la DLL n'a pas reçu `only` (pas de `lan_on = 3`), donc les Bolts n'ont pas été refusés |
| 7 | écran des bonus rouvert : Bolt et Aléatoire non cochés, Railgun coché | L2 | **réussi** (`restore_user` fonctionne) |
| 8 | Shunt + Railgun : les deux présents et utilisables | L4, L6, T6 | **réussi** côté piste (mais `lan_on` n'a de toute façon pas bougé) |
| 9 | 3 tours, 9 IA, ~200 tirs, eau, tir avant l'arrivée, Alt+Tab : pas de plantage, son et image fluides ; boucles de vol **peu audibles** | T8, T11, T14, NR-10/11/12 | **réussi** (225 tirs, équilibre parfait) ; boucles : à mixer (§4) ; comportement des boucles pendant l'Alt+Tab : non noté |
| 10 | carrière : aucun Railgun | L7, T7, V1, V7 | **réussi** (emplacements à type fixe, STAB-06) |
| 11 | sortie propre | — | **réussi** |

**Non couverts** : T12 (`mirror_particles 1`), T15 / V9 (LAN 2 machines), L5, L9, V4.

## 3. Cause probable du défaut des modes (HYPOTHÈSE, forte)

Faits :
- la Lua tourne encore après la première course : l'étape 6 a reçu l'injection « Bolt + aléatoire » (sinon le jeu, 8 bonus décochés, n'aurait rien posé, comme à l'étape 5) et l'étape 7 montre que `restore_user` a agi ;
- pourtant aucun `tell_dll` n'a laissé de ligne dans le journal de la DLL.

Le seul chemin qui concilie les deux : `package.loadlib(DLL, …)` **échoue** dans `tell_dll`, et l'erreur part dans `print_api` (console AMAX), pas dans `blur_mods.log`. Or `DLL = ".\\amax\\dlls\\railgun.dll"` est un **chemin relatif au dossier courant du processus**. Il a fonctionné 7 fois au menu, puis plus jamais une fois la première course chargée. Le dossier courant a donc vraisemblablement changé pendant le chargement de la course.

Réserve : aucun module (Blur.exe, les 4 DLL AMAX) n'importe `SetCurrentDirectory` en clair. Le changement viendrait d'un appel dynamique, par exemple d'une bibliothèque système chargée en course. Ce point n'est pas prouvé.

**Correctif proposé (STAB-10, Lua seule, à autoriser)** : résoudre les trois fonctions `railgun_on/off/only` **une seule fois**, au premier `tell_dll` (au menu, quand le chemin relatif marche), puis les garder en cache. La DLL est épinglée, donc les pointeurs restent valides. En plus, une ligne `print_api` à chaque échec de `loadlib`. Validation : refaire les étapes 2, 4, 6 et 8 de la fiche, en attendant `lan_on = 0` puis `3` dans le journal.

## 4. Retours audio et image (demandes de l'utilisateur)

1. **Son de tir à séparer en deux, sur le modèle du Shunt** : chez le Shunt, `ShuntCharge` n'est audible que par le tireur, tandis que `ShuntFire` est entendu par les adversaires. À faire pour `railgun_fire` et `railgun_fire_rear` : une **charge locale** (tireur seul) et un **tir** positionné, audible par les autres. Aujourd'hui, le tir d'une IA ne s'entend pas.
2. **Boucles `railgun_loop` / `railgun_loop_rear` trop faibles** : niveau et atténuation à revoir dans le mélangeur `waveOut` (lien avec la mesure de sonie des sons d'origine, proposée dans la feuille de route §6).
3. **Rétroviseur** : on y voit le projectile mais pas la lumière du rayon. C'est conforme à la limite déjà notée : le rétroviseur ne rend que des maillages. Il faut donc un faisceau en maillage (feuille de route §5) ; `mirror_particles 1` (T12) reste à essayer.

## 5. Suites

| Priorité | Action | Nature |
|---|---|---|
| 1 | STAB-10 : cache des fonctions de la DLL dans `railgun.lua` + trace des échecs | Lua seule, puis installation et nouvelle session courte (étapes 2, 4, 6, 8) |
| 2 | Son : charge locale + tir audible des autres (avant / arrière), niveau des boucles | DLL (mélangeur), puis sons |
| 3 | T12, puis faisceau en maillage pour le rétroviseur | option puis 3D |
| 4 | LAN 2 machines (T15 / V9) | plus tard |
