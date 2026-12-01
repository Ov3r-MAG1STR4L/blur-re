# P0 — Fiche de test combinée (STAB-08 L1-L9 + STAB-02 T1-T14 + STAB-06 V1-V8)

- **Où** : `C:\Users\sanqu\Jeux_WII\Blur_test` uniquement (jamais le jeu installé, ni AMAX en ligne).
- **Une seule session de jeu** : `amax\dlls\blur_mods.log` est **réécrit à chaque lancement**. Ne pas relancer le jeu entre deux étapes, sinon le journal des étapes précédentes est perdu (ou me prévenir pour que je le sauvegarde avant).
- **Ce qui est installé** (vérifié le 1er déc.) : `railgun.dll` `1cb7d4fc…`, `railgun.txt` `49266314…`, `railgun.lua` `67730e13…` (STAB-08), plugin `railgun` dans `plugins.lua`.
- **À noter pour chaque étape** : ce que tu vois (Railguns ? orbes / Bolts ? autres bonus ?), l'heure approximative, et toute anomalie (son, image, plantage). Une phrase suffit.
- **Durée** : environ 45 min (courses d'un tour, sauf l'étape 9).

## Déroulé

| # | Étape | Réglage | Attendu | Couvre |
|---|---|---|---|---|
| 1 | Lancer `Blur_test`, attendre le menu, ne rien jouer | — | rien de visible ; je lirai le journal à la fin | T1 |
| 2 | Course perso, Marina, 1 tour, 5 IA | **8 bonus cochés**, aléatoire **OFF**, Railgun **On** | **aucun Railgun** (prévision) | V2, T6 STAB-07 |
| 3 | Même course | 8 cochés, aléatoire **ON**, Railgun On | Railguns **et** bonus d'origine ; pendant cette course : tirer en avant, en arrière, à travers un mur, sur une voiture, sur un bouclier ; regarder le rétroviseur pendant un tir arrière ; écouter une IA qui tire | T2, T9, T10, T13, V3, V8 |
| 4 | Même course | Railgun **Off** (8 cochés, aléatoire ON) | aucun Railgun | T3, V5 |
| 5 | Même course | **aucun bonus**, Railgun Off | aucun bonus sur la piste | T4 |
| 6 | Écran des bonus : tout décocher, garder Railgun ; **puis revenir à l'écran principal**, aller dans l'écran avancé, revenir, et lancer la course | Railgun seul | **uniquement des Railguns** (c'était le défaut corrigé par STAB-08) | L1, L3, T5, V6 |
| 7 | Après la course 6, rouvrir l'écran des bonus **sans rien changer** | — | Bolt et Aléatoire **non cochés**, Railgun coché | L2 |
| 8 | Cocher un bonus d'origine (ex. Shunt), lancer | normal | bonus d'origine de retour + Railguns possibles | L4, L6, T6 |
| 9 | Railgun seul, **3 tours**, 9 IA : tirer dès que possible (viser ~200 tirs au total avec les IA), se faire couler dans l'eau avec un Railgun en réserve, tirer juste avant l'arrivée ; pendant un tir, **Alt+Tab** 3 s puis revenir | Railgun seul | pas de plantage ; son et image fluides ; noter si la boucle du tir **continue à jouer** pendant l'Alt+Tab | T8, T11, T14, NR-10/11/12, pause (A2) |
| 10 | Retour menu principal → une **épreuve de carrière** avec bonus | carrière | **aucun Railgun** | L7, T7, V1, V7 |
| 11 | Quitter le jeu normalement | — | — | fin du journal |

**Non couverts ici** : T12 (`mirror_particles 1`, il faut modifier `railgun.txt`), T15 / V9 (LAN à 2 machines), L5 (Railgun Off conservé à la relecture : vérifiable si tu repasses par un écran entre 4 et 5), L8 (= étapes 2-3), L9 (retour arrière, côté fichiers).

## Après la session

Tu me dis « session finie ». Je fais alors, en lecture seule :
1. copie horodatée de `blur_mods.log` (et `aimods.log`, `photocam.log`) ;
2. lecture des lignes `lan_on`, des compteurs de tirs, de destructions, de murs, de voitures et de boucliers ;
3. rapport `docs/powerups/P0_VALIDATION_REPORT.md` : chaque test → réussi / échoué / non fait, avec l'extrait du journal ;
4. report dans `CONNAISSANCES.md` et le cahier des charges, puis commit.

## Retour arrière (si un test casse la partie)

- Lua d'avant STAB-08 : `sauvegardes_stab09\amax\plugins\railgun\railgun.lua` (`c6827a52…`).
- DLL et configuration d'avant STAB-02 : `sauvegardes_stab03\amax\…` (voir son `SHA256SUMS.txt`).
