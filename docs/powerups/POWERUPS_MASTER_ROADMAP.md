# POWERUPS — Feuille de route maîtresse

- **Date** : 2026-12-01.
- **Statut** : document de référence stratégique du projet « Blur Custom Power-Ups ». Il remplace les « prochaines étapes » éparses des rapports STAB.
- **Mode de préparation** : lecture seule. Rien n'a été modifié, compilé, installé ni lancé ; aucun commit.
- **Sources lues** : `POWERUPS_NATIVE_REFERENCE.md`, `POWERUPS_NATIVE_FEATURE_MATRIX.md`, RECOVERY-01, STAB-02 à STAB-08 (`rapports_powerups\`), `docs\POWERUPS.md`, `POWERUPS_HUD.md`, `POWERUP_EXTENSION_ARCHITECTURE.md`, `POWERUP_BEHAVIOUR_STUDY.md`, `POWERUP_ENVIRONMENT_INTERACTIONS.md`, `CONNAISSANCES.md` (règles, formats, audio), état réel de `Blur_test` (fichiers, empreintes, journal du 1er déc.), planche d'icônes `gemini-svg.svg`.
- **Niveaux de preuve** (repris des rapports) : **C** = confirmé code (exe, données ou source) ; **J** = confirmé en jeu ; **H** = hypothèse ; **?** = inconnu.

---

## 0. Résumé en dix lignes

1. Le Railgun **fonctionne techniquement** (création, tir, traversée, dégâts, destruction : 85 / 85 au journal) sur le Multi-Manager STAB-02 installé dans `Blur_test`.
2. Il **n'est pas fini** : HUD rose sans icône propre, pas de faisceau, rien au rétroviseur, tir d'IA muet, sons hors moteur (pause et volumes ignorés), mode « Railgun seul » corrigé (STAB-08) mais **non validé**, LAN multi-machines **jamais essayé**.
3. **Rien du Multi-Manager n'est versionné** (B-1). C'est le premier verrou : on ne bâtit pas un framework sur du code qu'on ne peut pas reconstruire.
4. Le « framework » actuel n'est qu'un **registre + un crochet `Delete`**. Les crochets restent propres au Railgun. Un 2e bonus de la famille Bolt entrerait en conflit direct.
5. **Il ne reste aucun type libre** (le 10 est pris). Les 8 nouveaux bonus devront partager des identités : c'est **la** contrainte d'architecture (§7).
6. Proposition centrale : faire du **type 10 un « porteur » de bonus personnalisés**. L'identité exacte est choisie au ramassage, gardée par le registre de réserve, affichée par une enveloppe de `GetPerkInfo`, et exécutée par des **aiguilleurs par famille** (Bolt, Barge, Mine, effet direct). À valider par deux essais ciblés avant tout développement (§7.3).
7. Le HUD peut accueillir de nouvelles icônes **par les données seules** (case 105 validée en jeu). Mais la planche support n'a que **6 cases libres** (104-109) pour 9 bonus : il faudra l'agrandir (§4.4).
8. Audio : le mixeur `waveOut` reste la voie réaliste. Il lui manque **pause, volumes du jeu et tirs d'IA**, à régler une fois, en commun, pour tous les bonus.
9. 3D : les outils existent (`blurmodel_write.py`, `blurtex.py`, `railgun_fx.py`, Blender MCP), mais **aucun modèle d'effet neuf n'a encore été vu en jeu**. Un premier essai (le faisceau du Railgun) ouvre le pipeline.
10. Ordre conseillé : **consolider → finir le Railgun → noyau du framework → un bonus par famille, du moins risqué au plus risqué** (§10).

---

## 1. Vision finale

**Objectif produit :** un pack de bonus supplémentaires qui semblent avoir été livrés avec Blur. Un joueur ne doit pas pouvoir dire, à l'écran ou à l'oreille, lequel est d'origine.

**Ce que cela implique concrètement :**

| Domaine | Exigence « comme l'original » | Mécanisme du jeu à respecter |
|---|---|---|
| HUD | icône dans les 3 affichages (carrousel extérieur, pare-chocs, au-dessus des IA), couleurs propres, nom en MAJUSCULES | `ui.bin` (`colour_fill`, `colour_glow`), planches `perk_sheet*`, icônes grises teintées par le jeu (`IntensityAsAlpha`) |
| Piste | objet ramassable lisible | `PickupType.PickupSpecialFX` (modèle + `.cycle`) |
| Effets | charge, tir, vol, impact, fin, dans toutes les vues | `SpecialFX` par niveau ; **maillages** pour le rétroviseur |
| Son | charge, tir, vol, impacts, fin ; spatialisé ; suit pause et volumes | moteur audio (sous-système 9) ou mixeur commun qui l'imite |
| IA | ramasse, utilise, esquive de façon crédible | AIR (types 0-7) : type parent « armé » |
| Réseau | même résultat sur toutes les machines qui ont le pack | événements natifs, type / sous-type < 16, délai ≤ 2,55 s |
| Équilibre | ni bonus inutile ni bonus roi | poids de tirage, dégâts, durées réglables dans un `.txt` |
| Cohabitation | les 8 bonus d'origine **inchangés** quand les bonus maison sont désactivés | aucun patch actif hors des identités maison |

**Ce qui n'est pas dans la vision (pour l'instant) :** le jeu en ligne AMAX (le pack reste hors ligne et LAN), un vrai nouveau type par recompilation, plus d'un joueur local (écran partagé) — à rouvrir seulement sur demande.

---

## 2. État réel du Railgun (au 1er déc. 2026)

### 2.1 Ce qui est installé dans `Blur_test`

| Élément | Empreinte | Origine |
|---|---|---|
| `amax\dlls\railgun.dll` (= Multi-Manager) | `1cb7d4fc…`, 195 072 o | build STAB-02 B1, installé STAB-03 |
| `amax\dlls\railgun.txt` | `49266314…` | STAB-02 (`mirror_particles 0`) |
| `amax\plugins\railgun\railgun.lua` | `67730e13…` | **STAB-08**, installée en STAB-09 (sauvegarde de l'ancienne dans `sauvegardes_stab09\`) |
| Plugin `railgun` dans `plugins.lua` | présent (ligne 13) | STAB-03 |
| Données : `common.loc` (`RAILGUN`), `pickups.bin`, `dynamiceffects.bin`, 8 `railgun_*.cycle` | modifiées | `railgun_install.py`, `railgun_fx.py` |
| `ui.bin` | **d'origine** (rose) | écrasé le 28 nov. |
| `ui_common.bpr` | **d'origine** (pas la planche à 10 cases) | — |

**Journal du 1er déc. 14:15** : chargement complet (20 patchs + `Delete`, épinglage, threads, 6 sons), une ligne `lan_on = 2`, **aucun tir**. La validation L1-L9 de STAB-08 n'est **pas documentée**. Aucun rapport STAB-09 n'a été écrit.

### 2.2 Tableau de validation

| Fonctionnalité | Statut | Preuve |
|---|---|---|
| Chargement transactionnel, épinglage, chemin d'échec sûr (C-1 corrigé) | **VALIDÉ** | journal + audit STAB-02 |
| Cycle de vie (créations = destructions) | **VALIDÉ** | 85 / 85 (30 nov.) |
| Tir avant, traversée voitures et murs, bouclier cassé, dégâts 150 | **VALIDÉ** (technique) | journal ; rendu visuel non revu depuis STAB-02 |
| Tir arrière horizontal | validé en v8, **non remesuré** sur le Multi-Manager | journal v8 |
| Apparition en course perso | **VALIDÉ** quand le jeu retire au sort | STAB-06 |
| Apparition en carrière | **IMPOSSIBLE par conception** (100 % d'emplacements à type fixe) | STAB-06 (C + données) |
| Mode « Railgun seul » | corrigé dans la Lua (STAB-08), **NON VALIDÉ** | — |
| IA qui tire le Railgun (Bolt armé) | observé, **icône Bolt** au-dessus de l'IA | STAB-04 |
| Icône HUD propre | **NON FAIT** (étoile 104 du SuperShield) | — |
| Couleur HUD | **PERDUE** (rose) | STAB-04 |
| Nom `RAILGUN` | **CONFORME** (convention MAJUSCULES) | STAB-05 N6 |
| Faisceau | **ABSENT** (retiré en v3) | — |
| Rétroviseur | orbe seule ; lumières et particules coupées par le moteur | C |
| Caméra arrière | **NON TESTÉ** | — |
| Sons joueur (charge, tir, vol, impacts) | chargés ; écoute non documentée | journal |
| Son du tir d'une IA | **ABSENT** (condition « humain ») | C |
| Sons ramassage, bouclier cassé, fin de vie, écrasement | **ABSENTS** | — |
| Pause et volumes du jeu | **NON GÉRÉS** (mixeur indépendant) | C ; effet en jeu H |
| LAN 2 machines | **JAMAIS ESSAYÉ** ; le client reçoit « Bolt + aléatoire » en mode Seul | STAB-07/08 |
| Versionnement | **AUCUN** (Multi-Manager, DLL, docs de conception) | git |

### 2.3 Dettes techniques connues (à ne pas oublier)

- Dégâts écrits temporairement dans les données partagées du Bolt (`bal+0x1C`).
- Un seul joueur local (`+0x2EC`).
- `ReserveRegistry`, `OnHitVehicle`, `OnHitWall`, `OnCreate` : code mort.
- Contention du verrou entre le thread audio `TIME_CRITICAL` et les crochets « chauds » (I-2) : non mesurée.
- Décalages `LevelState` +0xC6 / +0xC8 / +0xD0 et acteur +0xE6 : **non vérifiés dans l'exe** ; utilisés par la garde du mode Seul.
- `lan_on = 1` par défaut (35 %) quand la Lua n'a pas parlé : comportement implicite à rendre explicite.

---

## 3. Ressources disponibles

### 3.1 Techniques (déjà acquises, à réutiliser — ne pas refaire)

| Ressource | Où | Usage |
|---|---|---|
| Multi-Manager (registre 128, crochet `Delete`, installation transactionnelle, épinglage) | `natif\blur_mods.c`, `common\`, `modules\railgun\` | socle de tous les modules |
| Carte des sites natifs (22 sites + points libres) | `POWERUPS_NATIVE_REFERENCE.md` §10 | réservation des sites par aiguilleur |
| Classes gabarits (Bolt, Barge, Mine, Shunt, Shock, Nitro, Shield) | `POWERUPS.md` §14-15 | point de départ de chaque nouveau bonus |
| Enveloppe Lua de la course perso (`AddTableRow`, `SetupRace`, `Mp_ReadCustomRaceSettings`) | `railgun.lua` STAB-08 | menu des bonus maison |
| Tirage des emplacements (poids, retirage forcé en multi) | STAB-06 | apparition |
| Désassembleur de bytecode Lua | `luadis.py` | étude des menus et du HUD Lua |

### 3.2 Graphiques

| Ressource | Outil | État |
|---|---|---|
| Planches d'icônes `perk_sheet*` (`ui_common.bpr`) | `blurbpr.py`, `perk_icons.py`, `hud_support_atlas.py` | lecture et écriture prouvées ; case 105 **J** |
| Entrées HUD `ui.bin` | `blurxt.py --set`, `railgun_install.recolour` | prouvé |
| Effets (`pickups.bin`, `dynamiceffects.bin`, `.cycle`) | `railgun_fx.py` | prouvé (clonage, recoloration, traînées) |
| Modèles `.model` | `blurmodel.py` (lecture), `blurmodel_write.py` (écriture **prouvée pour le décor**) | jamais utilisé pour un effet de bonus |
| Textures DDS DXT1/5 | `blurtex.py` (extraction, `inject`) | aller-retour hors jeu ; **jamais vu en jeu** |
| Blender | MCP Blender + scripts `*_blender.py` (réduction, rendu, bake) | disponible |
| Concepts d'icônes | `Downloads\gemini-svg.svg` (9 glyphes) | **esquisse**, voir §4.4 |
| Références HUD de l'utilisateur | — | **à recevoir** ; direction graphique non figée avant |

### 3.3 Audio

| Ressource | Outil | État |
|---|---|---|
| Banques `.baf` du jeu (décodage WAV) | `blurbaf.py` | **C**, propre |
| Remplacement d'un son dans une banque | `blurbaf.replace_wave` (reconstruit la banque) | prouvé pour l'interface et la musique |
| Graphes audio `.dat` (JBOA) | `jboadump.py` (lecture) | **pas d'écrivain** ; `pickups.baf` / graphes des bonus non décodés |
| Sons inutilisés du jeu (78) | `SONS_INUTILISES.md`, `unused_sounds.py` | matière première possible |
| 6 WAV du Railgun (44,1 kHz, 16 bits, stéréo) | `amax\dlls\` | installés |
| Mixeur `waveOut` (16 voix, spatialisation distance + panoramique) | `railgun_module.c` | fonctionne ; propre au Railgun |
| Normalisation de sonie | `make_music.py` (LUFS, limiteur) | méthode réutilisable |

---

## 4. Chantier HUD

### 4.1 Ce qui est acquis

- Le HUD lit une entrée `ui.bin` par **type** (16 entrées fixes de 0x48 o). Type 10 → entrée `superShield`, case 104. **C**
- Les icônes sont des **glyphes gris sur fond noir** ; le jeu les teinte avec `colour_fill` et ajoute le halo `colour_glow`. **C** (+ **J** case 105)
- L'index n'est pas borné : agrandir `perk_sheet_support` suffit. Cases 100-109 sur une planche de 128 × 1024. **C**, case 105 **J**.
- Point d'extension par DLL : enveloppe de `GetPerkInfo` 0xC55320, qui peut rendre son propre bloc de 0x48 o. **C** (non implémenté).

### 4.2 Travaux Railgun (données seules)

| # | Travail | Dépend de |
|---|---|---|
| H1 | Réappliquer les couleurs (après diff du `ui.bin` actuel) | références HUD de l'utilisateur |
| H2 | Icône propre : case 104 redessinée **ou** case 105+ (planche agrandie) | H1, planche définitive (§4.4) |
| H3 | Vérifier à l'écran : 2 carrousels, icône au-dessus des IA, menu de course perso (icône `perk_bolt` aujourd'hui) | H2 |
| H4 | Icône au-dessus d'une IA qui tient un Railgun (aujourd'hui Bolt) | registre de réserve (§7) — **reporté** |

### 4.3 Travaux framework

- **Enveloppe `GetPerkInfo`** : rend le bloc d'un bonus maison selon la case de réserve (`mPickupGroupId`, 0xC59293). Sans elle, **tous** les bonus portés par le type 10 auraient l'étoile 104. C'est un livrable du noyau (§7, MM-03).
- **Menu de course perso** : une ligne par bonus maison (ou une ligne « Bonus maison » + sous-écran). Icônes du menu : source **vectorielle distincte** des planches (`POWERUPS_HUD.md` §1.3) — à étudier.

### 4.4 Planche d'icônes : capacité et esquisses reçues

**Capacité :** cases 100-103 = Bolts supplémentaires, 104 = SuperShield. Restent **104 à 109 = 6 cases** pour 9 bonus (Railgun + 8). **Il en manque 3.**
- Option A : planche support de 128 × 2048 (cases 100-119). Rien ne borne l'index, mais une texture de 2048 px n'a jamais été essayée dans ce HUD (**H**). Essai court à faire (une case 115).
- Option B : 2 bonus partagent une icône (mauvais pour la lisibilité) — déconseillé.

**Esquisses `gemini-svg.svg` :** 9 glyphes (Railgun, Nuke, Mortar Mines, Icewall, Black Target, Shurikens, Jammer, Cruise Control, Poison) au trait blanc arrondi, avec halos colorés par filtre SVG.
- **Utilisables comme croquis de forme seulement.** Dans Blur, la couleur et le halo viennent de `ui.bin` : il faut livrer le **glyphe seul, en niveaux de gris, sur noir**, plus sa version inversée (DXT5).
- Les halos et couleurs du SVG servent au mieux à proposer `colour_fill` / `colour_glow` par bonus.
- Aucun choix définitif avant l'examen des références HUD de l'utilisateur (consigne).
- Points à comparer aux icônes d'origine : épaisseur de trait, remplissage plein ou contour, taille dans la case (~128 × 96 px, **H** d'après `size.v`), lisibilité à la taille du carrousel au-dessus des IA.

### 4.5 Critères de validation HUD

Capture des 3 affichages × vue normale et inversée, à côté d'un bonus d'origine ; icône reconnaissable au-dessus d'une IA à 50 m ; couleurs distinctes des 8 originaux et entre bonus maison ; aucune régression sur les 8 icônes d'origine.

---

## 5. Chantier 3D et effets

### 5.1 Règles du moteur (à respecter, déjà prouvées)

| Règle | Conséquence | Preuve |
|---|---|---|
| Rétroviseur : **maillages seuls** (ni lumières ni particules) | tout ce qui doit se voir dans le rétroviseur est un **maillage** | C (`Mirror.cpp:66-67`) |
| Maillages d'effets : shaders `MeshEffect*` additifs, non éclairés | pas de lumière à cuire ; couleur par la piste `Colour` du `.cycle` ; noir = transparent | C, J (Railgun) |
| Pas d'échelle dans `AnimatedMeshSpecialFX` | taille = taille du maillage ; grossir = copier le modèle | Fort |
| 4 rôles par effet (`Local`, `External`, `Internal`, `Global`) | prévoir chaque effet pour tireur, autres, vue intérieure | C |
| Bonus sur la piste = effet du **type** | tous les bonus portés par le type 10 partageront le même objet au sol (§7.4) | C |

### 5.2 Pipeline à construire (livrable P3D)

1. **Mesurer les originaux** (lecture seule) : polygones, nœuds, matériaux, taille des maillages de `Blind_projectile_01`, `ShuntBuild2`, Mine, dômes de Shock, bulle du Bouclier, objets au sol. Donne les **budgets** (aujourd'hui inconnus).
2. **Modéliser dans Blender** (MCP) à ces budgets ; export vers `.model` par `blurmodel_write.py` (étendu aux matériaux `MeshEffect*` si nécessaire).
3. **Textures** : `blurtex.py inject` (DXT1 opaque / DXT5 alpha), mips identiques aux originaux.
4. **Animation et couleur** : cloner un `.cycle` (`railgun_fx.py`), recolorer.
5. **Branchement** : nouveau `SpecialFX` cloné, niveau pointé vers lui (`railgun_fx.py` généralisé en `perk_fx.py` paramétré par bonus).
6. **Contrôle** : relecture `blurxt.py --json` (une seule différence attendue), puis captures en jeu (§11).

**Premier cas d'essai : le faisceau du Railgun** (un cylindre étiré additif, `WorldPosition`, durée courte). Il prouve le pipeline **et** règle le problème du rétroviseur.

### 5.3 Inconnues 3D à lever

- Budgets et nombre d'os / nœuds tolérés (mesure §5.2-1).
- Collisions : seuls les corps natifs (Mine) existent ; **pas d'obstacle solide** natif (Icewall).
- Lightmaps : sans objet pour les effets (non éclairés) ; à vérifier pour un objet posé longtemps (Icewall, Mortar).
- Transparence : `MeshEffectRefract` (déformation) existe — utile pour Icewall et Jammer.
- Caméra arrière (« regarder derrière ») : rendu supposé normal, **à tester**.

---

## 6. Chantier audio

### 6.1 Décision d'architecture

| Voie | Pour | Contre | Verdict |
|---|---|---|---|
| A. Entités natives (`audioentities.bin` + graphes) | pause, volumes, occlusion, `IsFocusCar` gratuits | pas d'écrivain de graphes, banques des bonus non décodées, nom d'entité codé en dur par type | **long terme**, étude seulement |
| B. Réutiliser l'entité du type parent (sons Bolt, Barge…) | natif | le bonus maison sonne comme le parent | acceptable pour certains impacts |
| C. **Mixeur commun hors moteur** (l'actuel, généralisé) | prouvé, contrôle total | pause, volumes, occlusion à refaire | **retenu pour la V1** |

### 6.2 Travaux du mixeur commun (une fois pour tous les bonus)

| # | Travail | Inconnue à lever |
|---|---|---|
| A1 | Sortir le mixeur du module Railgun vers `common\` (API : `play_at`, `loop_attach`, `stop`) | — |
| A2 | **Pause** : couper le mixage quand le jeu est en pause ou sans focus | adresse ou fonction de l'état de pause (**?**) |
| A3 | **Volumes** : appliquer le volume « effets » du jeu | où lire le réglage (**?**) ; `waveOutSetVolume` agit sur toute l'application (**H**) |
| A4 | Tirs d'IA audibles (`fire_range`), sans saturer | — |
| A5 | Priorités des 16 voix (boucles proches > lointaines), plafond par bonus | — |
| A6 | Spatialisation par la **caméra** et non le joueur 1 (comme le moteur) | adresse de la caméra active (**?**) |
| A7 | Atténuation de la musique pendant la charge : imiter `finalperksubmix` sans baisser tout le jeu | **H** sur l'effet actuel |

### 6.3 Pipeline de remix (livrable PAUDIO)

1. **Source** : extraire le son d'origine le plus proche (`blurbaf.py`), ex. Shunt / Bolt pour le Railgun.
2. **Référence de sonie** : mesurer les sons d'origine des bonus (LUFS, crête) ; cible = même plage (méthode `make_music.py`).
3. **Édition** (DAW ou IA) : remix, boucles **sans clic** (passage par zéro, fondu croisé), durées cibles par catégorie (charge = `Delay` du niveau ; boucle 2-5 s ; impact < 3 s).
4. **Export** : WAV PCM 44,1 kHz, 16 bits, stéréo (format du mixeur).
5. **Fiche par son** : nom, événement, déclencheur, portée, boucle oui / non, gain.
6. **Écoute A/B en jeu** à côté du bonus d'origine équivalent.

**Railgun :** remix de `railgun_loop`, `railgun_loop_rear`, `railgun_hit_car`, `railgun_hit_wall` ; nouveaux : ramassage, bouclier cassé, fin de vie, écrasement d'un projectile, version IA de la charge.

---

## 7. Architecture du framework

### 7.1 Contrainte fondatrice

- **Un seul type libre (10)**, déjà pris. Le numéro de type indexe la réserve, le HUD, l'IA (0-7), l'audio, le réseau (4 bits). **C**
- Donc les 8 nouveaux bonus **ne peuvent pas** avoir chacun un type. Il faut une **identité maison** portée par un type existant.

### 7.2 Proposition : type 10 « porteur » + identité dans le registre

```
Piste : emplacement type 10 (tirage natif, poids réglé par module)
   └─ ramassage → DLL choisit l'identité maison (Railgun, Nuke, …) selon les poids actifs
        └─ registre de réserve : (véhicule, mPickupGroupId) → custom_id
             ├─ HUD : enveloppe GetPerkInfo → bloc 0x48 du custom_id (icône, couleurs, nom)
             ├─ tir : StartPerk → sous-type = custom_id → CreatePickup case 10 → aiguilleur
             │      └─ aiguilleur de famille (Bolt / Barge / Mine / Effet direct)
             │            └─ classe native du parent + callbacks du module
             ├─ réseau : PickupFired transmet (type 10, sous-type) → même module chez le client
             ├─ IA : reçoit le type parent « armé » + custom_id mémorisé
             └─ Delete → registre → OnDestroy du module (déjà en place)
```

**Pourquoi ce choix :**
- un seul type à piloter pour l'apparition (déjà fait pour le Railgun) ;
- les 8 bonus d'origine ne sont jamais touchés ;
- le sous-type (4 bits, 10 valeurs connues) **passe déjà par le réseau** : il peut porter l'identité (**H** à vérifier) ;
- tout ce qui existe pour le Railgun (tirage, HUD 104, case 10 de `CreatePickup`) devient générique.

**Alternative (repli) :** identité par sous-type libre de chaque famille (ex. sous-type `MINI` de la Barge pour la Nuke). Plus de sites patchés, identité visible au sol comme le parent. À garder si §7.3 échoue.

### 7.3 Deux essais bloquants avant le noyau (lecture seule puis essai court)

| # | Question | Méthode | Si non |
|---|---|---|---|
| G1 | Peut-on forcer le sous-type au tir (`StartPerk`) et le retrouver dans `CreatePickup` case 10 **et** chez le client (`PickupFired`) ? | désassemblage `StartPerk` / `Add_PickupFired` ; puis essai : Railgun tiré avec sous-type 5, journal chez l'hôte | repli §7.2 alternative |
| G2 | La réserve garde-t-elle un `mPickupGroupId` stable pour le type 10 (aujourd'hui non transmis à la création) ? | désassemblage 0xC59293 et du ramassage ; essai journalisé | clé de réserve = (véhicule, case) |

### 7.4 Limites assumées

- **Objet au sol commun** à tous les bonus portés par le type 10 (une seule `PickupSpecialFX` par type). Le joueur découvre l'identité au ramassage. C'est une **différence avec Blur** (où l'objet au sol dit le bonus) ; à trancher : objet « mystère » unique, ou étude d'un changement d'effet par emplacement (**?**).
- **IA** : utilise le comportement du parent. Pas de nouvel évaluateur (types 0-7 codés en dur).
- **Carrière** : rien n'apparaît sans retirage (STAB-06). Options : bonus maison = mode multijoueur / course perso seulement (défaut), **ou** génération sélective dans la DLL (STAB-06 solution D), **ou** emplacements fixes en type 10 dans les actorpacks de la copie de test (variante données). **Décision utilisateur.**

### 7.5 Composants du noyau (mission MM-03)

| Composant | Remplace | Sites |
|---|---|---|
| Table de modules (custom_id, famille, poids, réglages `.txt`, callbacks) | `Railgun_Init` en dur | — |
| Aiguilleur `CreatePickup` | case 10 propre au Railgun | 0xBAB600 (+ 0xBAB5E4) |
| Aiguilleur famille Bolt | crochets du Railgun | 0xBAAF9F, 0xBAB083, 0xBEED50, 0xEE15C0, 0xEE1620, 0xEE1580, 0xBECB2A, 0xBE654B, 0xBA8CC0 |
| Aiguilleur famille Barge | — | 0xBE9230 / 0xEE0D58 / 0xBE8360 (libres) |
| Aiguilleur famille Mine | — | à cartographier |
| Effet direct (Nitro, Shield, états) | — | `RegisterHitByPickup` sur soi (à cartographier) |
| Niveaux d'effets par custom_id | `GetRLSubTypeLevel` du Railgun | 0xBA8D00, 0x474170 |
| Tirage commun (poids par module) | `spawn_roll` | 0xB5B497, 0xB5B4AF, 0xB52D5C/85, 0xB5B048 |
| Registre de réserve **branché** | `ReserveRegistry` mort | 0xC59293 + ramassage |
| HUD : enveloppe `GetPerkInfo` | entrée `superShield` unique | 0xC55320 |
| Ramassage IA commun | `pick()` | 0x47CC60 |
| Filtre audio commun + mixeur commun | filtre et mixeur du Railgun | 0x535770 |
| Dégâts par instance (fin de `bal+0x1C`) | écriture partagée | `Trigger` |
| Menu Lua générique (une table de bonus) | `railgun.lua` | — |
| Option réseau : bit libre de `m_Pickups` (8 libres) | `lan_on` local | rustine `CustomRace` |

**Règle :** aucun module ne patche un site lui-même. Il **déclare** ses besoins ; le noyau possède les sites.

---

## 8. Catalogue des nouveaux bonus (propositions de spécification)

Les mécaniques sont des **propositions** à valider par l'utilisateur. Chaque fiche dit la famille native, l'effet proposé, les risques et les questions ouvertes.

| Bonus | Famille (gabarit) | Effet proposé | Réseau (décide) | IA | Nouveau natif requis | Risque |
|---|---|---|---|---|---|---|
| **Cruise Control** | Effet direct (Nitro / SuperShield) | vitesse maintenue à un plancher (ex. 90 % de la vitesse max) pendant 6 s, direction assistée (`SteeringBoost`) ; annulé par un coup | local | Nitro armé | minuterie DLL | **faible** |
| **Mortar Mines** | Mine (Mine Reversed lancée + Mastermine) | 3 mines lancées en cloche, retombent 60-120 m devant ; armées à l'atterrissage | tireur (lancée) | Mine armée ; esquive native | trajectoire balistique (prolonger la Mine lancée) | moyen |
| **Bouncing Shurikens** | Bolt (+ fusil à plombs, `ReboundAngle`) | 3 projectiles en éventail, rebondissent sur les murs (2-3 rebonds), dégâts moyens | tireur | Bolt armé | rebond à tout angle (le natif ne rebondit qu'en rasant) → **site 0xBE654B partagé avec le Railgun** | moyen (dépend de l'aiguilleur Bolt) |
| **Nuke** | Barge (zone) + `LargeExplosion` + `PostSpecialFX` | charge 1,5 s, onde large (rayon ×2 de la Barge), dégâts forts dégressifs, flash écran pour tous | tireur | Barge armée | rayon / dégâts dégressifs dans l'ellipse | moyen (équilibre, effets globaux) |
| **Jammer** | état Scrambler + ECM | brouille le HUD et bloque les bonus des adversaires proches (rayon, 4 s) | **?** (victime ou tireur) | Shock armée ? | message à la victime (**?**) | élevé (inconnu réseau) |
| **Poison** | Shock (freinage) + effet `TargetCar` long | touche → dégâts dans le temps (ex. 20 / s pendant 5 s) + traînée toxique visible | **?** | Shunt / Bolt armé | dégâts périodiques par la DLL (pas de natif) | élevé |
| **Icewall** | Mine (Mastermine en ligne), prototype Blur 2 | ligne de 5 corps posés en travers de la route, 15 s ; touche = coup + glissade | victime | Mine armée ; esquive native | maillage dédié ; **pas d'obstacle solide** natif | élevé (3D + collision) |
| **Black Target Missile** | Shunt (guidage `.aid`, ECM) | missile à tête chercheuse vers une cible désignée par une **règle à définir** (meneur ? joueur « marqué » ?) | victime | Shunt armé | choix de cible ; variables du Shunt codées en dur | élevé (règle inconnue) |

**Questions à l'utilisateur (bloquent la spec définitive, pas le noyau) :**
1. Black Target : quelle règle de cible ?
2. Jammer : brouillage du HUD seulement, ou blocage des bonus ?
3. Poison : dégâts dans le temps, ralentissement, ou les deux ?
4. Icewall : obstacle qui **arrête** (impossible en natif, gros chantier) ou zone qui **touche et fait glisser** (faisable) ?
5. Cruise Control : bonus pour soi (vitesse) ou attaque (bloquer la vitesse d'un adversaire) ?

---

## 9. Dépendances entre chantiers

```mermaid
flowchart TD
  V[P0 Versionnement + validation STAB-08] --> R1[P1 Finition Railgun : données + audio commun]
  V --> G[P2a Essais G1 / G2]
  HUDref[Références HUD utilisateur] --> H[HUD : couleurs, icônes, planche]
  G --> MM[P2b Noyau MM-03]
  R1 --> MM
  P3D[P3 Pipeline 3D] --> BEAM[Faisceau Railgun]
  PAUD[P3 Pipeline audio] --> SND[Remix Railgun]
  MM --> B1[Cruise Control]
  MM --> B2[Mortar Mines]
  MM --> B3[Shurikens]
  MM --> B4[Nuke]
  B1 & B2 & B3 & B4 --> B5[Jammer, Poison]
  P3D --> B6[Icewall]
  MM --> B6
  MM --> B7[Black Target]
  H --> MM
  LAN[Essai LAN 2 machines] --> REL[Version publiable]
  B5 & B6 & B7 --> REL
```

**Chantiers indépendants (parallélisables) :** pipeline 3D, pipeline audio, planche d'icônes, spécifications des bonus. Ils ne touchent ni la DLL ni les hooks.

---

## 10. Ordre de développement

| Étape | Contenu | Livrables | Autorisations requises |
|---|---|---|---|
| **P0 — Consolider** | commit des sources du Multi-Manager **tel que joué**, puis STAB-02/08 ; `.gitignore` des artefacts ; rapports STAB rapatriés dans `docs` ; report dans `CONNAISSANCES.md` ; validation **L1-L9** (STAB-08) et **T1-T14** (STAB-02) en solo | dépôt reconstructible ; rapport de validation | Git ; lancement du jeu |
| **P1 — Railgun jouable proprement** | H1 (couleurs) ; A4 (son IA) ; sons manquants ; vérification des décalages `LevelState` dans l'exe (lecture) ; décision carrière (§7.4) | Railgun « V1 » | DLL ; données de `Blur_test` ; lancement |
| **P2a — Essais G1 / G2** | lecture de `StartPerk`, `Add_PickupFired`, réserve ; un essai journalisé | décision d'architecture (porteur ou repli) | DLL (essai) ; lancement |
| **P2b — Noyau MM-03** | §7.5 ; le Railgun migré comme **premier module** sans changement de comportement (régression nulle) | noyau + Railgun sur aiguilleurs | DLL et hooks |
| **P3 — Pipelines** (en parallèle de P1-P2) | mesures 3D, faisceau du Railgun ; pipeline audio, remix des 4 sons ; planche d'icônes (après références HUD) | `perk_fx.py`, fiches de sons, planche | données de `Blur_test` ; lancement pour captures |
| **P4 — Railgun final** | icône, faisceau, rétroviseur, remix, pause / volumes (A2-A3), validation solo + LAN 1 PC | Railgun « 1.0 » | lancement |
| **P5 — Bonus par famille** | 1. Cruise Control (valide effet direct + porteur + HUD) ; 2. Mortar Mines (famille Mine) ; 3. Shurikens (2e module Bolt : preuve que l'aiguilleur évite le conflit) ; 4. Nuke (famille Barge) | 4 bonus | DLL ; lancement |
| **P6 — Bonus à inconnues** | Jammer, Poison (après étude des messages réseau), Icewall (après pipeline 3D), Black Target (après règle) | 4 bonus | idem |
| **P7 — Publication** | essai LAN 2 machines (option réseau, identités, sons) ; paquet d'installation (modèle `lan_pack`) ; désinstallation propre | pack | lancement ; Git |

**Règle de passage :** une étape ne démarre que si les critères de validation de la précédente sont atteints (§11) et notés avec date et extrait de journal.

---

## 11. Critères de qualité et plan de validation

### 11.1 Critères de qualité (par bonus)

| Domaine | Critère |
|---|---|
| Stabilité | 0 plantage sur 3 courses de 200 tirs ; créations = destructions ; aucun `CRITICAL` / `DEGRADED` |
| Régression | bonus maison désactivés → partie identique au vanilla (8 bonus, tirage, HUD, sons) |
| HUD | §4.5 |
| Visuel | charge, tir, vol, impact, fin visibles en vue extérieure, pare-chocs, intérieure, caméra arrière ; présence au rétroviseur par maillage |
| Son | chaque événement a un son ; sonie dans la plage des originaux ; se tait en pause ; suit le volume « effets » ; IA audibles à portée |
| IA | les IA ramassent et utilisent le bonus ; aucun comportement absurde (tir dans le vide répété) |
| Réseau | même résultat chez l'hôte et le client (essai 2 machines) |
| Données | une seule différence attendue par fichier modifié (`blurxt.py --json`) ; empreintes notées |
| Retour arrière | une commande remet `Blur_test` à l'état d'avant (sauvegarde + `SHA256SUMS.txt`) |

### 11.2 Niveaux de validation

| Niveau | Où | Qui |
|---|---|---|
| V0 statique | relecture, build `/W3` sans avertissement, contrôle des octets d'origine | Claude |
| V1 chargement | `Blur_test`, menu seulement, lecture du journal | utilisateur lance, Claude lit |
| V2 solo | course perso F1, Marina, scénarios du bonus | utilisateur, captures |
| V3 IA | 5 IA, 3 courses | utilisateur |
| V4 charge | 200 tirs, mort dans l'eau, tir avant l'arrivée | utilisateur |
| V5 LAN 1 PC / 2 PC | hôte + client | utilisateur |
| V6 non-régression vanilla | DLL présente, bonus maison Off | utilisateur |

Le jeu installé (`Program Files`) n'est **jamais** utilisé pour ces essais (règle du projet, jeu en ligne AMAX).

---

## 12. Risques

| # | Risque | Probabilité | Impact | Parade |
|---|---|---|---|---|
| R1 | Perte du code joué (non versionné) | moyenne | **critique** | P0 en premier |
| R2 | Le sous-type ne peut pas porter l'identité (G1) | moyenne | élevé | repli par famille (§7.2) |
| R3 | Conflit de sites entre modules | élevée sans noyau | élevé | règle « le noyau possède les sites » |
| R4 | Objet au sol commun jugé non conforme à Blur | élevée | moyen | décision utilisateur ; étude par emplacement |
| R5 | Carrière sans bonus maison | certaine (sans action) | moyen | décision §7.4 |
| R6 | Désaccord hôte / client en LAN | moyenne | élevé | bit libre `m_Pickups` ; essai 2 PC avant publication |
| R7 | Contention du verrou audio (à-coups) | faible à moyenne | moyen | mesure en V4 ; verrou plus fin si besoin |
| R8 | Pause / volume introuvables | moyenne | moyen | détection du focus (Blur se met en pause sans focus) en repli |
| R9 | Planche 2048 refusée | faible | moyen | essai court ; repli 6 cases + choix |
| R10 | Budgets 3D inconnus → chutes d'images | moyenne | moyen | mesures §5.2-1 avant modélisation |
| R11 | Décalages `LevelState` faux | moyenne | élevé (bonus de toutes les courses) | vérification exe avant toute écriture |
| R12 | Disque C: plein à 99 % (STAB-03) | **actuelle** | élevé (builds, sauvegardes) | libérer de la place avant P0 |
| R13 | Divergence documents / code (déjà vécue) | moyenne | moyen | un seul document de vérité par sujet ; « CONFIRMÉ » seulement après lecture du code ou essai |

---

## 13. Décisions attendues de l'utilisateur

| # | Décision | Bloque |
|---|---|---|
| D1 | Autoriser P0 (commits git, rapatriement des rapports) | tout |
| D2 | Transmettre les références HUD | H1, H2, planche |
| D3 | Bonus maison en carrière : non / génération DLL / emplacements fixes | P1, P5 |
| D4 | LAN multi-machines dans le périmètre de la V1 ? | P7, bit réseau |
| D5 | Réponses aux 5 questions de spécification (§8) | P5-P6 (pas le noyau) |
| D6 | Objet au sol commun accepté pour la V1 ? | P2b |

---

## 14. Prochaine mission proposée

**POWERUPS-P0 — Consolidation**, groupée et autonome, sur autorisation (Git + lancement) :
1. vérifier l'espace disque ;
2. commit n° 1 : sources du Multi-Manager dans l'état joué au 20 nov. (depuis `_backups_stab02_avant`) ; commit n° 2 : état STAB-02 + Lua STAB-08 ; `.gitignore` ; rapports STAB et cette feuille de route copiés dans `docs\powerups\` ;
3. report des découvertes STAB-05 à STAB-08 dans `CONNAISSANCES.md` et le journal du cahier des charges ;
4. préparer la fiche de test combinée L1-L9 + T1-T14 (une seule session de jeu, ordre optimisé) ;
5. après la session de l'utilisateur : lecture du journal et rapport de validation.

En parallèle, sans autorisation particulière (lecture seule) : mesures 3D des originaux (§5.2-1), extraction et mesure de sonie des sons de bonus d'origine (§6.3-2), désassemblage pour G1 / G2 (§7.3).
