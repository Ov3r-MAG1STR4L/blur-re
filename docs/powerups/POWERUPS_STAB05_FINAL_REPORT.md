# POWERUPS-STAB-05 — Rapport final : consolidation des connaissances natives

- **Date** : 2026-11-30.
- **Mode** : lecture seule. Ni code, ni ressources, ni configurations n'ont été modifiés ; rien compilé, installé ou lancé ; aucun commit ; aucune suppression.
- **Fichiers créés** : seulement les trois documents demandés, dans `C:\Users\sanqu\Jeux_WII\rapports_powerups\`.
- **Travail graphique HUD** (fait à part) : non touché.

## 1. Documents historiques retrouvés

| Document | Emplacement | Date (dernier commit) | Périmètre | Validité |
|---|---|---|---|---|
| `POWERUPS.md` | `blur_tools\docs` | 19 nov. (5 commits) | référence générale des 11 types | **valide** ; §14 : « blanc titane » périmé |
| `POWERUPS_DONNEES.md` | `docs` | 17 nov. | valeurs brutes, générées | valide |
| `POWERUPS_HUD.md` | `docs` | 17 nov. (11 commits) | planches, index, `GetPerkInfo` 0xC55320 | valide |
| `ESSAI_HUD_SHIELD104.md`, `_DIAGNOSTIC`, `ESSAI_HUD_SHIELD_PICKUP.md`, `ESSAI_HUD_SUPPORT_ATLAS.md` | `docs` | 17 nov. | essais HUD dans les copies `Blur_test_hud*` | valides |
| `POWERUP_BEHAVIOUR_STUDY.md` v3 | `docs` | 19 nov. | interactions, mods, réserve, contradictions | valide |
| `POWERUP_ENVIRONMENT_INTERACTIONS.md` | `docs` | 19 nov. | bonus et décor | valide |
| `POWERUP_EXTENSION_ARCHITECTURE.md` | `docs` | 19 nov. | audit v7, extension | valide pour le moteur ; « 17 sites » périmé |
| `POWERUP_MULTI_MANAGER_DESIGN.md`, `POWERUP_RAILGUN_REFACTOR_PLAN.md` | `docs`, **non versionnés** | 19 nov. | conception | affirmations non implémentées (voir RECOVERY-01) |
| `SONS_INUTILISES.md` | `docs` | — | sons inutilisés | non revu |
| `CONNAISSANCES.md` (sections bonus et Railgun v2 à v8) | `docs` | — | journal | valide |
| Rapports RECOVERY-01, STAB-02, STAB-03, STAB-04 | `rapports_powerups` | 30 nov. | audits | valides |

**Outils associés :** `powerups_dump.py`, `perk_icons.py`, `hud_exe_probe.py`, `hud_support_atlas.py`, `shield_pickup_icon.py`, `railgun_fx.py`, `railgun_install.py`, `b2pickups.py`, `blurloc.py`.

## 2. Analyses réutilisées (non refaites)

- **Inventaire, données, chaîne d'exécution, audio, effets, IA, réseau, DoubleTap :** `POWERUPS.md`.
- **HUD complet**, y compris les adresses de l'exe : `POWERUPS_HUD.md` §8.
- **Interactions et contradictions :** `POWERUP_BEHAVIOUR_STUDY.md`.
- **Décor :** `POWERUP_ENVIRONMENT_INTERACTIONS.md`.
- **Adresses du Railgun :** `CONNAISSANCES.md` et l'audit RECOVERY-01, déjà recoupés octet par octet avec l'exe.

## 3. Vérifications complémentaires effectuées

1. **Tirage des emplacements**, relu dans la source privée (`PickupPositionActor.cpp` l. 140-175 et 975-1203) : conditions de tirage, exclusions, formule du poids.
2. **Remplissage des probabilités** (`CustomRace.cpp:103-118`, `GameModeMultiPlayer.cpp:97`, `LevelState.cpp:620-631`).
3. **`BaseProbability` et `DoNotRandomise`** des 11 types (`POWERUPS_DONNEES.md`).
4. **Noms des bonus**, décodés en lecture seule dans tous les `.loc` de `Blur_test` (`blurloc.parse_raw`).

## 4. Nouvelles découvertes

| # | Découverte | Preuve |
|---|---|---|
| N1 | **Le tirage ne concerne que les emplacements sans type fixe** (sauf `mOverrideNonRandomPickups`, `ConstantShuffle`, bonus aléatoires). Un emplacement à type fixe garde son type : le Railgun ne peut **jamais** y sortir | CONFIRMÉ CODE (source, l. 148-175, 1051, 1067) |
| N2 | **Le Railgun obtient son poids parce que le SuperShield est absent de `mPickupProbabilities`.** En course perso, la liste ne contient que les 8 bonus d'origine et le Fan, donc `fProb` vaut 1 pour le type 10. Le patch 0xB5B497 ne fait que lever l'exclusion en dur | CONFIRMÉ CODE (source) + cohérent avec 85 tirs en course perso |
| N3 | **Le compteur `draws` (« filtered spawn draw ») ne compte que les emplacements en `ConstantShuffle`.** Ses 0 répétés dans les journaux sont donc **normaux**, pas un signe d'échec | CONFIRMÉ CODE (source l. 1103-1107 + code du thunk) |
| N4 | **Cause la plus probable du « pas de Railgun en SOLO » :** les épreuves solo utilisent les listes `ActorLists` aux **types fixes**, sans bonus aléatoires. Le tirage n'y a jamais lieu, donc aucun patch de tirage ne peut agir | CORROBORÉ (N1 + listes solo et multi séparées) ; à mesurer dans les `actorpack` |
| N5 | **Deux noms par type :** `PickupType.LocString` et `ui.bin loc_id_name`. Pour le SuperShield, `LocString` = 21130432, **absente de tous les `.loc`** ; seul `loc_id_name` 1665195695 a été renommé en `RAILGUN` | CONFIRMÉ CODE (données) |
| N6 | **Les noms d'origine sont en MAJUSCULES** dans `common.loc` (`BOLT` / `ORBES`, `BARGE` / `IMPACT`…). `RAILGUN` est donc **conforme** à la convention | CONFIRMÉ CODE (données) |
| N7 | **Aucun lecteur C++ connu de `loc_id_name`.** Il n'est pas établi que le HUD affiche un nom de bonus pendant la course ; le menu de course perso, lui, l'affiche (Lua) | CONFIRMÉ CODE (source) / lecteur INCONNU |
| N8 | **Le rétroviseur coupe lumières et particules pour tous les bonus.** `mirror_particles` ne rendrait que les particules | CONFIRMÉ CODE (source) ; détail de l'instruction des lumières : HYPOTHÈSE |

## 5. Contradictions détectées

| # | Contradiction | Résolution |
|---|---|---|
| X1 | STAB-04 supposait que le « SOLO » échouait peut-être à cause d'une probabilité d'épreuve nulle | les probabilités d'épreuve ne sont pas utilisées (« NOT USED AT THE MOMENT ») ; la cause la plus probable est **N4** (types fixes) |
| X2 | STAB-04 jugeait douteux le compteur `draws` à 0 | normal (**N3**) |
| X3 | STAB-04 (§3.3) laissait ouverte la casse du nom | les noms d'origine sont en majuscules (**N6**) ; garder `RAILGUN` est cohérent |
| X4 | `POWERUPS.md` §14 : HUD « blanc titane » | périmé : `ui.bin` d'origine depuis le 28 nov. (STAB-04) |
| X5 | `railgun.txt` : `fire_range` « an AI's railgun shot is heard » | le code ne joue la charge et le tir que pour un humain (STAB-04) |
| X6 | Documents de conception : « dégâts résolus par UID », « plusieurs joueurs locaux », « réserve nettoyée » marqués CONFIRMÉ | non implémentés (RECOVERY-01) |

## 6. Points encore inconnus

- Lecteur de `loc_id_name` : le HUD affiche-t-il un nom ?
- Graphes audio `.baf` : son propre à chaque bonus, gestion de la pause dans le moteur.
- Instruction exacte qui coupe les lumières du rétroviseur.
- Types fixes réels des listes solo (mesure dans les `actorpack`).
- Contexte du test « LAN » du 30 nov. : un ou plusieurs PC.
- Règle de ciblage d'un « missile à cible noire ».
- Réserve après un wreck.
- Points de vie des classes.
- `Barge.AngleRange`.

## 7. Fichiers de référence créés

| Fichier | SHA-256 |
|---|---|
| `rapports_powerups\POWERUPS_NATIVE_REFERENCE.md` | `d0b0b9b24a28892d7a026be4b3fa2e72dbb27c961b95fc89afcd24bb6967bc55` |
| `rapports_powerups\POWERUPS_NATIVE_FEATURE_MATRIX.md` | `99c8aaf8c2c18b80070c1ef0b26bc8150b1563eeb54b5ed95b87dfac0bc52e4c` |
| `rapports_powerups\POWERUPS_STAB05_FINAL_REPORT.md` | (ce fichier) |

**Contrôles :**
- dépôt : toujours seulement `railgun.lua` et `railgun.txt` modifiés (depuis STAB-02) ;
- aucun fichier du dépôt, du jeu ou des sauvegardes n'a été touché ;
- **à faire plus tard, sur autorisation :** reporter ces découvertes dans `CONNAISSANCES.md`, avec un commit, comme le demande la règle du projet.

## 8. Recommandations pour STAB-06

1. **Diagnostic d'apparition (P0), d'abord par les données :** lire en lecture seule, dans les `actorpack`, la proportion d'emplacements à type fixe des listes solo et multi d'une carte. Cela confirme ou infirme N4 **sans toucher au jeu**.
2. **Décision sur l'apparition en SOLO :**
   - **(a) natif, recommandé :** activer `mOverrideNonRandomPickups` pour la course (le jeu rend alors aléatoires les emplacements fixes qui l'autorisent, `m_AllowRandomPickupOverride`) ;
   - **(b) données :** passer des emplacements en aléatoire dans l'`actorpack` de `Blur_test` ;
   - **(c) laisser tel quel :** le Railgun réservé aux courses perso.
3. **HUD, données seules :** réappliquer la couleur titane. Garder `RAILGUN`, conforme à la convention. Icône : case 104 redessinée, ou planche à 10 cases déjà validée.
4. **Son du tir des IA :** retirer la condition « humain » en se servant de `fire_range` (petit changement).
5. **Avant tout 2e bonus :** aiguilleurs communs (familles Bolt et Barge, `CreatePickup`, tirage, IA, audio, `GetPerkInfo`), comme décrit dans `POWERUPS_NATIVE_REFERENCE.md` §12.

## 9. Mécanismes natifs à réutiliser en priorité

1. **Le tirage natif des emplacements** (`SetRandomPickupType`, sa formule de poids, et `mOverrideNonRandomPickups` / bonus aléatoires) pour faire apparaître le Railgun partout où le jeu tire déjà au sort, au lieu de forcer des types.
2. **Le HUD par les données** : entrée `ui.bin` (couleurs, `texture_index`) et planches d'icônes, puis l'enveloppe de **`GetPerkInfo` 0xC55320** comme point unique d'extension pour plusieurs bonus.
3. **Les `SpecialFX` par niveau** (déjà utilisés), avec un **maillage** pour tout ce qui doit être visible au rétroviseur (règle du moteur).
4. **Les classes d'origine comme gabarits :** Bolt (projectiles : Railgun, Shurikens), Barge (zones : Onde de choc, Nuke), Mine (objets posés : Mortar, Icewall), Shunt (guidage), Shock et Nitro (effets d'état). Chaque famille passe par **un aiguilleur du Multi-Manager** branché sur le registre et le crochet `Delete` déjà validés.
5. **L'IA par un type parent 0-7 « armé »** (seul mécanisme léger), et **le son par les entités du type parent** quand c'est possible, plutôt qu'un mixeur hors moteur.

**En attente de ton autorisation avant toute modification technique.**
