# POWERUPS-RECOVERY-01 — Rapport final de récupération et d'audit

- **Date** : 2026-11-30
- **Mode** : lecture seule stricte. Aucun fichier du projet ni du jeu n'a été modifié. Rien n'a été compilé, lancé ou commité.
- **Emplacement du rapport** : `C:\Users\sanqu\Jeux_WII\rapports_powerups\`. Ce dossier est hors du dépôt `blur-re` et hors des dossiers du jeu.
- **Méthode** :
  - lecture des sources et des documents ;
  - historique git ;
  - empreintes SHA-256 ;
  - comparaison octet par octet des 22 sites de patch avec le `Blur.exe` installé (lecture du fichier, sans exécution) ;
  - lecture des journaux `.log` laissés dans `Blur_test`.

Légende utilisée partout :

| Marque | Sens |
|---|---|
| **[VÉRIFIÉ]** | constaté pendant cet audit (fichier, octets, code, journal) |
| **[HISTORIQUE]** | affirmé par un document ou un commit, non revérifié ici |
| **[HYPOTHÈSE]** | déduction plausible, à confirmer |
| **[NON RETROUVÉ]** | cherché, absent |

---

## A. État général

### Emplacements

| Élément | Chemin | État |
|---|---|---|
| Dépôt | `C:\Users\sanqu\Jeux_WII\blur_tools` → `github.com/Ov3r-MAG1STR4L/blur-re`, branche `main`, HEAD `0c65125` | [VÉRIFIÉ] |
| Railgun v8 (autonome) | `natif/railgun/` (`railgun.c`, `railgun.txt`, `railgun.lua`, `build.bat` suivis ; `railgun.dll` non suivie) | [VÉRIFIÉ] |
| Multi-Manager | `natif/blur_mods.c`, `natif/common/custom_manager.{c,h}`, `natif/modules/railgun/railgun_module.{c,h}`, `natif/build.bat` | [VÉRIFIÉ] **aucun de ces fichiers n'est suivi par git** |
| Documents de conception | `docs/POWERUP_MULTI_MANAGER_DESIGN.md`, `docs/POWERUP_RAILGUN_REFACTOR_PLAN.md` | [VÉRIFIÉ] **non suivis par git** |
| Études (suivies) | `docs/POWERUPS.md`, `POWERUPS_DONNEES.md`, `POWERUPS_HUD.md`, `POWERUP_BEHAVIOUR_STUDY.md`, `POWERUP_ENVIRONMENT_INTERACTIONS.md`, `POWERUP_EXTENSION_ARCHITECTURE.md` | [VÉRIFIÉ] |
| Copie de test | `C:\Users\sanqu\Jeux_WII\Blur_test` (et `Blur_test_hud`, `_hud_atlas`, `_hud_pickup` pour les essais HUD) | [VÉRIFIÉ] |
| Dépôts associés | aucun autre dépôt power-ups | [NON RETROUVÉ] |

### Résumé en une phrase

Le Railgun **tourne déjà sur le Multi-Manager** dans `Blur_test`. Le `railgun.dll` installé là-bas est en réalité `blur_mods.dll`, à l'octet près, depuis le 20 nov. Son dernier journal montre une course jouée le 29 nov. avec 46 tirs et 46 destructions. Mais tout ce code n'est pas versionné. Plusieurs promesses des documents ne sont pas dans le code. Et le « framework » n'est aujourd'hui qu'un registre générique plus un module Railgun encore spécifique au Bolt.

---

## B. Historique

### Chronologie (git, journal du cahier des charges, horodatages des fichiers)

| Date | Étape | Source |
|---|---|---|
| 16 nov. | Projet M : prototype « Bolt qui traverse » (`1ee6744`), puis **Railgun v2** à la place du SuperShield (`8fd5507`) | [VÉRIFIÉ] git |
| 16-17 nov. | Sons maison, effets propres (`994a2fc`), mode test, son en vol | [VÉRIFIÉ] git |
| 17 nov. | v3 (IA armées, mixeur waveOut, `3b068b7`) ; v4 (option LAN par plugin AMAX, `a575503`) ; v5 (Railgun seul, `c3fd62e`) ; v7 (`a58d7b4`) | [VÉRIFIÉ] git |
| 17 nov. | Études : `POWERUPS.md`, HUD (essai Shield 104 **réussi en jeu**, `58b723f`), comportement v1 à v3 | [VÉRIFIÉ] git |
| 18 nov. | Dégâts fixes 150 (`d78c3a1`) ; **Railgun v8** (`561dbe3`, « plus d'orbes en mode Railgun seul ») | [VÉRIFIÉ] git |
| 18-19 nov. | Audit v7, interactions avec le décor, 3 inconnues moteur résolues (`8af27c1`, `d9b93eb`) | [VÉRIFIÉ] git |
| 19 nov., 18h53 | `POWERUP_MULTI_MANAGER_DESIGN.md` | [VÉRIFIÉ] horodatage |
| 19 nov., 20h50 | 1er build `blur_mods.dll` (189 440 o, gardé en `.bak`) | [VÉRIFIÉ] horodatage |
| 19 nov., 21h15-23h41 | Corrections d'audit, « miroir LAN », « phase 2 » (dossiers `_backups_*`) | [VÉRIFIÉ] horodatages |
| 19 nov., 21h58 | Dernier `railgun.log` de la v8 dans `Blur_test` (1 307 tirs cumulés) | [VÉRIFIÉ] |
| 20 nov., 10h18 | Build final `blur_mods.dll` (194 560 o), copié dans `Blur_test\amax\dlls\railgun.dll` | [VÉRIFIÉ] même SHA-256 |
| 23 nov. | Commit `7b7011f` « docs: chemin corrigé » qui **modifie aussi `natif/railgun/railgun.lua`** (voir I-B2) | [VÉRIFIÉ] git |
| 29 nov., 04h15 | Dernière session de jeu avec le Multi-Manager chargé (`blur_mods.log`) | [VÉRIFIÉ] |

### Missions

- [NON RETROUVÉ] Le dépôt ne contient **aucune numérotation de missions power-ups**. Les seules « missions » numérotées (44 à 56) concernent la photocam et le drone.
- Les documents du 17 au 19 nov. ont visiblement été produits par une autre IA (style « mission / audit », mélange anglais-français dans le code). Leur auteur n'est pas identifiable dans le dépôt.
- Les rapports NR-10, NR-12 et NR-15 **n'existent pas comme rapports**. Ce sont des lignes de la matrice de tests du plan de refonte (§6), toutes marquées « EN ATTENTE UTILISATEUR » ou « NON EXÉCUTÉ ». [VÉRIFIÉ]

---

## C. Railgun

### Versions réellement disponibles

| Version | Fichier | SHA-256 | Où |
|---|---|---|---|
| v8 autonome | `natif/railgun/railgun.dll` (188 928 o, 18 nov. 21h03) | `ee0f2ab564a46019c5b64794bf70e40848e62c4898689daf5e69c30d2a208471` | dépôt (non suivie) **et** `Blur_test\amax\dlls\railgun.dll.bak` (même empreinte) |
| Multi-Manager | `natif/blur_mods.dll` (194 560 o, 20 nov. 10h18) | `84d74d0cda5c2ebfef1fdfefe677ce89e7aa1c980cec1c5b7113be97402386bf` | dépôt (non suivie) **et** `Blur_test\amax\dlls\railgun.dll` (installée) |
| 1er build Multi-Manager | `natif/blur_mods.dll.bak` (189 440 o, 19 nov. 20h50) | `3adca501e62eedd4d02cdb32d13ed91b37eb91004e1f47514920ca3540fe1a6c` | dépôt (non suivie) |

**Dernière version réellement disponible** : le Multi-Manager du 20 nov., déjà installé et déjà joué. La v8 reste restaurable depuis `railgun.dll.bak`.

[HYPOTHÈSE forte] Le build installé vient des sources actuelles : les `.obj` portent le même horodatage que la DLL (20 nov. 10h18:24), et `railgun_module.c` a été modifié 11 s avant. Je ne peux pas le prouver sans recompiler, ce qui était interdit.

### État des fonctionnalités

| Fonctionnalité | Code v8 | Code Multi-Manager | Preuve en jeu |
|---|---|---|---|
| Remplace le SuperShield (type 10, `CreatePickup` 0xBAB600) | oui | oui | [VÉRIFIÉ] journaux (tirs) |
| Tir avant 600 m/s, traverse voitures et murs | oui | oui | [VÉRIFIÉ] journaux : v8 623 voitures et 907 murs ; Multi-Manager 12 voitures et 38 murs |
| Tir arrière 300 m/s, à l'horizontale | oui | oui | [VÉRIFIÉ] v8 (`moved 75 -12 -65 m in 328 ms`) ; Multi-Manager [NON RETROUVÉ] (mesure retirée du code) |
| Casse le bouclier | oui | oui | [VÉRIFIÉ] Multi-Manager : 1 bouclier ; v7 : 23 [HISTORIQUE] |
| Dégâts 150 fixes | via `railgun.txt` | via `railgun.txt` | [VÉRIFIÉ] ligne `settings` des deux journaux. ⚠ Sans `railgun.txt`, les valeurs par défaut du code sont **50 × 1,5 / 1 / 0,5** |
| Écrase orbes, Mines, Shunts sur sa ligne (`crush 9999`) | oui | oui | [NON RETROUVÉ] aucune trace dédiée |
| Sons (6 WAV, mixeur waveOut, atténuation pendant la charge) | oui | oui | [VÉRIFIÉ] chargés (`sound … s`). Écoute réelle : [NON RETROUVÉ] |
| Effets propres (niveau accroché au SuperShield) | oui | oui | [VÉRIFIÉ] « own levels found ». Rendu visuel : non confirmé |
| IA armées (Bolt d'une IA tiré en Railgun) | oui | oui | [HISTORIQUE] v3 |
| Option On / Off et « Railgun seul » en course perso LAN | oui (plugin) | oui (mêmes exports) | ⚠ [VÉRIFIÉ] le plugin `railgun` **n'est plus dans `plugins.lua` de `Blur_test`** (retiré à l'étape « avant_lan13 ») : l'option est actuellement **inactive** |
| Railgun seul côté client LAN (`setup_pickup_actor`) | non | **nouveau** | [NON RETROUVÉ] jamais essayé sur deux machines |
| Particules dans le rétroviseur (patch `MirrorView` 0x4294C5) | non | **nouveau** | [NON RETROUVÉ] aucun essai |
| Recoloration des modèles | à faire | à faire | travail restant [HISTORIQUE], confirmé non fait |

---

## D. Multi-Manager

### Architecture réelle (lue dans le code)

```
blur_mods.c (DllMain)
 ├─ CM_Init()                 → registre de 128 CustomInstance + 64 liaisons de réserve + CRITICAL_SECTION
 ├─ CM_Apply_DeleteHook()     → 0xBA9D00 (7 octets : JMP + 2 NOP), trampoline qui retourne en 0xBA9D07
 ├─ Railgun_Init()            → railgun.txt, fil audio, 21 patchs « transactionnels », fil reporter
 └─ exports Lua : railgun_on / railgun_only / railgun_off (mêmes noms que la v8)
```

- **Cycle de vie** : `after_ctor` enregistre l'instance (`Register`) avec un `RailState` pris dans une réserve statique de 128. `Delete` (0xBA9D00) appelle `Release`, puis `Railgun_OnDestroy` : la boucle sonore s'arrête et le `RailState` est rendu. `before_ctor` libère aussi en filet de sécurité.
- **Thread audio** : `loops()` et `mix()` prennent le verrou du registre. `Release` appelle le rappel sous ce même verrou.
- **Sites patchés** : 21 dans le module, plus le crochet `Delete`, soit **22 sites**. Les 22 octets d'origine correspondent **22 sur 22** au `Blur.exe` installé (SHA-256 `dba0264b…`). [VÉRIFIÉ] La copie `Blur_test\Blur.exe` (`9528e197…`, avec le drapeau LAA) a aussi tout accepté d'après son journal.
- **Dépendances** : `kernel32`, `winmm`, CRT statique (`/MT`), MSVC x86 (`vcvars32`, VS 18 ou 2022).

### Écart entre les documents et le code [VÉRIFIÉ]

| Annonce (documents) | Code réel |
|---|---|
| « 20 patchs » (§9.4), « 19 sites » (§8.1), « 17 patches » (en-tête du module) | **21 patchs + 1 crochet** ; le journal dit « All 21 » |
| DLL de 189 440 o, puis 194 048 o | 189 440 o = 1er build (`.bak`) ; **aucun fichier de 194 048 o** ; la DLL installée fait **194 560 o** |
| Registre de réserve nettoyé à la mort (NR-12) | `ReserveRegistry_*` **n'est appelé nulle part** |
| Dégâts résolus par UID, plus d'écriture dans `bal+0x1C` (§7.1-3 « CONFIRMÉ — CODE ») | `trigger_hook` **écrit toujours `bal+0x1C`** (données partagées du Bolt) puis restaure |
| Plusieurs joueurs locaux via `mHuman` (§7.1-4) | `CM_IsHumanVehicle` compare toujours au **seul** joueur 1 (`+0x2EC`) |
| Crochet HUD 0xC59293 (icône par case) | **absent** |
| Rappels `OnHitVehicle` / `OnHitWall` | déclarés mais **vides** (traitement toujours en ligne dans le module) |
| Module « indépendant » | crochets toujours propres au Bolt (constructeur, vtable `Trigger`, `KillPickup`, murs, dégâts, niveaux). Un 2e module devrait patcher les **mêmes sites** : il n'y a pas d'aiguillage commun |

---

## E. Audit de stabilité

### Les trois corrections historiques

| Point | Statut | Détail |
|---|---|---|
| 1. Crochet `Delete` à 7 octets avec trampoline | **CORRIGÉ** [VÉRIFIÉ] | Octets attendus `8B 44 24 04 8B 50 04` contrôlés avant écriture, puis `83 FA 13` en 0xBA9D07 (fin d'instruction propre). Le thunk garde `ecx` et lit `pPickup` à `[esp+8]` après `push ecx`. Il écrase `eax` et `edx`, que le trampoline réécrit aussitôt. Correct. En pratique : **46 tirs, 46 destructions** dans le dernier journal, donc le registre revient à l'équilibre |
| 2. `RailState` et thread audio (use-after-free) | **CORRIGÉ pour l'essentiel** [VÉRIFIÉ] | Désinscription sous verrou et avant que le pool libère l'objet. `loops()` lit l'objet sous ce même verrou. Les `RailState` sont statiques, sans `malloc`. Reste le risque de contention (I-I2) |
| 3. Installation transactionnelle | **PARTIEL, ET LE CHEMIN D'ÉCHEC EST DANGEREUX** | Contrôle préalable des 21 sites, puis écriture et retour arrière en cascade : correct. **Mais** voir C-1 ci-dessous |

### Problèmes nouveaux ou restants

- **C-1, chemin d'échec mortel.** `Railgun_Init` crée le thread audio **avant** d'appliquer les patchs.
  - Si un contrôle préalable échoue, `Railgun_Shutdown` ne l'arrête pas : `g_audio_running` vaut encore 0, car le thread ne peut pas démarrer pendant que le verrou du chargeur est tenu.
  - `DllMain` renvoie alors `FALSE`, et Windows décharge la DLL.
  - Le thread démarre ensuite dans du code déchargé, ce qui fait planter le jeu. [HYPOTHÈSE forte, d'après le code et le fonctionnement connu du chargeur Windows]
  - Cas réaliste : `railgun.dll` v8 et `blur_mods.dll` présentes ensemble dans `amax\dlls`, que `d3d9.dll` charge **en totalité**, ou un autre `Blur.exe`.
- **Déchargement** (`FreeLibrary`) : `Railgun_Shutdown` attend 200 ms un thread qui ne peut pas sortir sous le verrou du chargeur, et le fil `reporter` n'est jamais arrêté. Plantage probable si la DLL est déchargée. [HYPOTHÈSE] Aujourd'hui elle ne l'est jamais : AMAX et `package.loadlib` la gardent.
- **Pointeurs** : les lectures de mémoire du jeu passent par `VirtualQuery` (`rd`). En revanche, `setup_pickup_actor` lit `prob_data[count]` sans borne ni contrôle, et **écrit** dans `LevelState` (`+0xC6`) et dans l'acteur (`+0xE6`, `+0x1C0`, `+0x1C4`). Les décalages viennent de la source privée [HISTORIQUE], ils ne sont pas revérifiés dans l'exe.
- **Thunk `init_actor_thunk`** (0xB5B048) : il recharge `ecx = [esi+0x1C0]` avant de rendre la main. [VÉRIFIÉ] C'est correct : l'instruction précédente (0xB5B042) chargeait déjà cette valeur, et la suivante (0xB5B04E) écrit `[esi+0x1C4] = ecx`. Ce rechargement propage donc volontairement le type 10.
- **Mémoire** : aucune allocation dynamique hors des WAV, chargés une seule fois. Les tables sont statiques. Pas de fuite visible.
- **Écriture des patchs en direct** : elle se fait sans suspendre les autres threads du jeu, comme pour la v8. Le risque est faible au chargement. [INFORMATION]

---

## F. Qualité d'intégration (six domaines)

| Domaine | Évaluation | Base |
|---|---|---|
| Visuel | Effets propres chargés, tir arrière tourné. Modèles pas recolorés. Patch rétroviseur global non essayé. **Non validé** (NR-15 jamais fait) | code et journaux |
| SFX | 6 sons chargés, spatialisation gauche / droite par distance, atténuation pendant la charge, sons d'orbe du jeu filtrés par UID. Écoute en jeu de cette version **non documentée** | code et journaux |
| Fonctionnel | Création, tir, traversée, dégâts et destruction **fonctionnent** (journal du 29 nov.) | [VÉRIFIÉ] journal |
| Compatibilité | Joueur 1 seulement. IA OK [HISTORIQUE]. LAN : option inactive dans `Blur_test`, client jamais essayé. HUD : icône étoile du SuperShield (essai 104 réussi). Écran partagé, respawn, Shannon : non essayés | code et `plugins.lua` |
| Stabilité | Nominale : une course entière sans anomalie dans le journal (ce qui ne prouve pas l'absence de plantage). Chemin d'échec : C-1 | code et journaux |
| Cohérence avec le jeu | Bonne pour le son (remix du Shunt) et les effets (blanc titane) [HISTORIQUE]. Le Railgun apparaît à 35 % **dans toutes les courses** quand la DLL est là (`lan_on = 1` par défaut) | code |

---

## G. Tests

| Test | Effectué ? | Résultat | Source |
|---|---|---|---|
| v7 : murs, voitures, boucliers, tir arrière horizontal | oui | réussi (220 tirs, 106 voitures, 211 murs, 23 boucliers) | [HISTORIQUE] `CONNAISSANCES.md` |
| v8 : course(s) avec Railgun | oui | 1 307 tirs, 623 voitures, 907 murs, 0 bouclier | [VÉRIFIÉ] `railgun.log` |
| Multi-Manager : chargement, 22 sites, sons, effets | oui | réussi | [VÉRIFIÉ] `blur_mods.log` |
| Multi-Manager : course avec 46 tirs | oui | 46 créations = 46 destructions ; 12 voitures, 38 murs, 1 bouclier | [VÉRIFIÉ] `blur_mods.log` (le fichier est réécrit à chaque lancement : seule la **dernière** session est connue) |
| HUD Shield 104 (étoile dans les carrousels et sur les IA) | oui | réussi | [VÉRIFIÉ] commit `58b723f` |
| NR-1 à NR-4 sur le Multi-Manager | non | — | plan §6 |
| NR-5 (50 tirs) et NR-10 (200 tirs ou plus) | non formellement | le journal couvre 46 tirs | — |
| NR-6, NR-7, NR-8, NR-9, NR-11, NR-12, NR-13, NR-14 | non | — | plan §6 |
| NR-15 (validation visuelle) | non | — | plan §6b |
| Railgun seul en LAN (hôte et client) | non | — | — |
| Échec de patch provoqué (retour arrière) | non | **ne pas l'essayer avant de corriger C-1** | — |

---

## H. Sauvegardes et réversibilité

### Dossiers de sauvegarde [VÉRIFIÉ]

| Dossier | Contenu | Constat |
|---|---|---|
| `natif/_backups_audit_fix/` | `blur_mods.c`, `custom_manager.{c,h}`, `railgun_module.{c,h}` et `railgun.lua` (17 nov.), `railgun_fx.py` | `blur_mods.c` et `custom_manager.*` **identiques aux sources actuelles**. `railgun_module.c.bak` = état de 21h15 (36 753 o) |
| `natif/_backups_lan_mirror_fix/` | même jeu de fichiers | **identique octet par octet** à `_backups_audit_fix` : sauvegarde redondante, ce n'est pas un « avant / après » |
| `natif/_backups_phase2/` | `railgun.lua.bak` (= ancienne Lua), `railgun_deployed.lua.bak`, `railgun_module.c.bak` (38 832 o, 23h41) | trois états de `railgun_module.c` : 36 753 → 38 832 → **39 642** (actuel) |

Conséquence : le code du crochet à 7 octets et du verrou était **déjà** dans la sauvegarde « audit_fix ». Les corrections d'audit se trouvent donc dans `railgun_module.c`, pas dans `custom_manager.c`. [HYPOTHÈSE]

### Empreintes SHA-256 [VÉRIFIÉ]

| Fichier | Taille | SHA-256 |
|---|---|---|
| `natif/blur_mods.dll` | 194 560 | `84d74d0cda5c2ebfef1fdfefe677ce89e7aa1c980cec1c5b7113be97402386bf` |
| `natif/blur_mods.dll.bak` | 189 440 | `3adca501e62eedd4d02cdb32d13ed91b37eb91004e1f47514920ca3540fe1a6c` |
| `natif/railgun/railgun.dll` (v8) | 188 928 | `ee0f2ab564a46019c5b64794bf70e40848e62c4898689daf5e69c30d2a208471` |
| `natif/blur_mods.c` | 3 419 | `ddf5d9385330e58b96aeb3e3334cf71ffa655d42422bc4d17c05ee6c5da3d1c0` |
| `natif/common/custom_manager.c` | 16 046 | `083388b98ef63219d2537ad960ab59e95fb8ae6d2e49a4e06080d0f3f26833a9` |
| `natif/common/custom_manager.h` | 3 279 | `247193a6cc22676d0ebe3fcdf5f691d9d3b7b84763de9e3544b0afe78db58e8d` |
| `natif/modules/railgun/railgun_module.c` | 39 642 | `af7ff47541a1712575cfc015ae652640d908251a8b553e3b4e9023dbd4b735ef` |
| `natif/modules/railgun/railgun_module.h` | 2 969 | `dd9bb1f175a1b739ff09e0863eff566c044c11a1632cf9b195b16b34fbc50921` |
| `natif/railgun/railgun.c` (v8) | 40 460 | `da61af201a152eaf40ab6ae3064cf831ac76f63320320879b8636e02e30eae68` |
| `natif/railgun/railgun.lua` | 3 807 | `043fa167e3d8dbdc818d13e27843eb22e8b5149292d38590cf011b83c1a155af` |
| `natif/railgun/railgun.txt` | 1 541 | `5cf024280c6ba622e19c86e79a5d8821c9ca7665ff81f1f0c50e2645cde7c469` |
| `Blur.exe` installé (AMAX) | — | `dba0264b7808a5e38d99c8c162ecd71ab06a48fbc424feb1b9a3bc1bff2fbf3f` |
| `Blur_test\Blur.exe` (LAA) | — | `9528e19711df9ff56bfffcfc40e002a0840501294b7590c5b7ebcd7c491d4c6b` |

### Réversibilité

- Retour à la v8 dans `Blur_test` : remettre `railgun.dll.bak` à la place de `railgun.dll`. **Mais** la Lua actuelle (`bolt = false`) ne convient plus au mode « Railgun seul » de la v8 (I-B2). Il faudrait donc aussi reprendre la Lua de `_backups_phase2/railgun.lua.bak` ou celle de `561dbe3`.
- Le jeu installé (`Program Files`) n'est touché par aucun de ces fichiers. [VÉRIFIÉ] Ses octets aux 22 sites sont ceux d'origine.

---

## I. Problèmes restants

### CRITIQUE
- **C-1** Chemin d'échec de `DllMain` / `Railgun_Init` : thread audio orphelin dans une DLL déchargée, donc plantage (détail en E). Il annule la promesse « retour arrière sans danger ».

### BLOQUANT (avant tout 2e power-up et toute validation officielle)
- **B-1** Rien n'est versionné : sources du Multi-Manager, documents de conception, DLL. La DLL jouée dans `Blur_test` ne peut pas être reconstruite à coup sûr depuis git.
- **B-2** Le commit `7b7011f` (« docs: chemin corrigé ») a changé **en douce** le comportement de `railgun.lua` (`s.powerups.bolt = false`). Cela ne marche qu'avec le Multi-Manager (`init_actor_thunk`). Avec la v8, le mode « Railgun seul » retombe probablement sur « aucun bonus » [HYPOTHÈSE, d'après l'ancien commentaire de la Lua].
- **B-3** Le framework annoncé n'existe pas encore : réserve inutilisée, pas de crochet HUD, dégâts toujours dans `bal+0x1C`, un seul joueur local, aucun aiguillage commun des crochets. Un 2e bonus (Barge ou onde de choc) entrerait en conflit sur les mêmes sites.

### IMPORTANT
- **I-1** Détection automatique du « Railgun seul » (`setup_pickup_actor`) : elle s'active dès que les 8 probabilités d'origine sont nulles, même sans demande de l'hôte. Elle risque donc de **forcer des Railguns dans une course réglée sans bonus**. [HYPOTHÈSE, à essayer] Elle écrit aussi dans l'état de course côté client.
- **I-2** Contention : le thread audio, en priorité `TIME_CRITICAL`, tient le verrou pendant `loops()` et `mix()`. Or les crochets « chauds » du jeu (`GetRLSubTypeLevel` de **chaque** bonus, collisions, dégâts) le prennent aussi. Risque d'à-coups, non mesuré.
- **I-3** Patch `MirrorView` (0x4294C5) : il change le rendu du rétroviseur pour **tous** les effets, même avec le Railgun désactivé. Hors du périmètre du module et non essayé.
- **I-4** Option LAN inactive dans `Blur_test` (plugin retiré de `plugins.lua`). `lan_on = 1` par défaut, donc Railgun à 35 % partout, carrière comprise.
- **I-5** Documents inexacts ou trop affirmatifs : nombre de patchs, tailles de DLL, « CONFIRMÉ — CODE » pour des fonctions absentes du code. `CONNAISSANCES.md` et le journal ne mentionnent pas le Multi-Manager.
- **I-6** Déchargement de la DLL non sûr (fil `reporter` jamais arrêté, attente sous le verrou du chargeur).

### MINEUR
- **M-1** `railgun destroyed: N pierced, 0 walls` : le « 0 » est écrit en dur (aucun compteur de murs par instance).
- **M-2** `pierced` compte aussi les murs, donc la dégressivité des dégâts dépend des murs (sans effet avec `falloff 1 1 1`).
- **M-3** Si le registre est plein après `super_setup`, un tir arrière devient un Bolt avant ordinaire avec le délai du Railgun.
- **M-4** `cm_log` est défini dans le module Railgun, si bien que `custom_manager.c` dépend du module. Commentaires obsolètes dans `blur_mods.c`. `g_registry_ref` est redondant.
- **M-5** Le hachage de `Register` ne sert à rien : `FindByPtr` parcourt les 128 cases.
- **M-6** Artefacts de build (`.obj`, `.lib`, `.exp`) et deux dossiers de sauvegarde identiques non suivis dans `natif/`.

### INFORMATION
- 22 sites sur 22 conformes au `Blur.exe` installé.
- Module Barge (0xEE0D58) : étudié, **pas commencé**.
- Recoloration des modèles : pas faite.
- Réplication réseau des tirs traversants : jamais essayée.

---

## J. Prochaine étape proposée : mission POWERUPS-STAB-02

**Objectif** : faire du Multi-Manager actuel une **base Railgun versionnée, sûre en cas d'échec et validée en jeu**, sans ajouter de fonction ni de nouveau bonus.

**Fichiers concernés** :
- `natif/blur_mods.c`
- `natif/common/custom_manager.{c,h}`
- `natif/modules/railgun/railgun_module.c`
- `natif/railgun/railgun.lua`
- `natif/build.bat`
- un `.gitignore` pour les `.obj`, `.lib` et `.exp`
- `docs/POWERUP_RAILGUN_REFACTOR_PLAN.md`, `CONNAISSANCES.md`, `CAHIER_DES_CHARGES.md`

**Modifications minimales** :
1. **C-1** : créer les fils audio et `reporter` **après** la réussite des patchs, ou ne jamais renvoyer `FALSE` après leur création (on reste chargé avec les patchs retirés). Arrêter proprement le `reporter`.
2. **I-1** : n'appliquer la détection « Railgun seul » que si l'hôte l'a demandée (`lan_on == 3`), ou si un drapeau réseau sûr est identifié. Sinon, ne rien forcer.
3. **I-3** : sortir le patch `MirrorView` du lot, ou le rendre optionnel dans `railgun.txt` (désactivé par défaut).
4. **M-1** : compteur de murs par instance. Rien d'autre.
5. Commiter les sources dans l'état **avant** correction (pour figer ce qui a été joué), puis les corrections dans un second commit. Corriger le message du commit `7b7011f` par une note dans le journal (pas de réécriture d'historique).
6. Remettre le plugin `railgun` dans `Blur_test\amax\plugins\plugins.lua` (copie de test seulement).

**Risques** :
- régression du « Railgun seul » côté client (à cause de I-1) ;
- retrait du rétroviseur à particules, que l'utilisateur appréciait peut-être.

**Conditions préalables** :
- jeu fermé pendant l'installation ;
- `Blur_test` seulement ;
- sauvegarde horodatée de la DLL installée ;
- aucune autre DLL Railgun dans `amax\dlls`.

**Critères de réussite** :
- build sans erreur ni avertissement en `/W3` ;
- 22 sites signalés dans le journal ;
- échec de patch provoqué volontairement **dans une copie** sans plantage (le jeu démarre en vanilla) ;
- NR-1 à NR-5, NR-8, NR-9, NR-11, NR-12 et NR-15 réussis ;
- course sans bonus = aucun Railgun ;
- autant de créations que de destructions dans le journal.

**Protocole de validation** :
1. Session 1, contrôle : lancement, lecture de `blur_mods.log` (22 sites, sons, effets).
2. Session 2, NR-1 à NR-4, NR-8, NR-9 et NR-15 en solo sur Marina, avec captures vues A, B et C.
3. Session 3 : course longue de 200 tirs ou plus (NR-10), mort dans l'eau avec Railgun en réserve (NR-12), tir 0,5 s avant l'arrivée (NR-11).
4. Session 4 : course perso Off / On / Seul / sans bonus. Si possible, client LAN sur une 2e machine.
5. Chaque résultat est noté dans le plan §6, avec date et extrait du journal.

**Ensuite seulement**, mission 03 : l'aiguillage générique. Elle couvrirait une table de crochets par classe, le crochet HUD 0xC59293, le registre de réserve branché, des dégâts sans données partagées et plusieurs joueurs locaux. Elle préparerait le module Barge.

---

## K. Verdict final

### **FRAMEWORK À CORRIGER AVANT VALIDATION**

Le cœur du système est sain et a déjà tourné une course entière dans `Blur_test` : crochet `Delete`, registre équilibré, verrou partagé, 22 sites conformes. Mais quatre points empêchent de le valider en l'état :
- un chemin d'échec plantant (C-1) ;
- l'absence totale de versionnement (B-1, B-2) ;
- une détection automatique qui peut forcer des Railguns là où ils n'ont rien à faire (I-1) ;
- l'écart entre les documents et le code.

Une reprise architecturale n'est pas nécessaire. En revanche, l'appeler « framework multi-bonus » reste prématuré tant que la mission 03 (aiguillage commun) n'est pas faite.
