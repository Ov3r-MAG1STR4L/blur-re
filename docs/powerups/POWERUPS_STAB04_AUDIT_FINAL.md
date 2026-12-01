# POWERUPS-STAB-04 — Audit HUD, visuels, SFX, apparition et intégration du Railgun

- **Date** : 2026-11-30.
- **Mode** : lecture seule stricte. Rien n'a été modifié, compilé, installé ni lancé, aucune configuration n'a changé, aucun commit.
  - Les seules opérations ont été des lectures, des empreintes, `cmp`, et le décodage en lecture de `common.loc` avec l'outil `blurloc.py` du dépôt.
- **Légende** :
  - **[CODE]** : constaté dans les sources ;
  - **[DONNÉES]** : constaté dans les fichiers du jeu installés ;
  - **[JOURNAL]** : constaté dans les journaux ;
  - **[OBSERVÉ]** : rapporté par l'utilisateur ;
  - **[DOC]** : étude antérieure, non revérifiée ici ;
  - **[HYPOTHÈSE]**.

---

## 1. État initial

| Élément | Valeur |
|---|---|
| Dépôt | `C:\Users\sanqu\Jeux_WII\blur_tools` (`blur-re`), `main` sur `0c65125`, **7 commits non poussés** |
| Non commité | `natif/railgun/railgun.lua`, `railgun.txt` (modifiés) ; tout le Multi-Manager (`blur_mods.c`, `common/`, `modules/`, `build.bat`) et les 2 documents de conception **non suivis** |
| DLL installée | `Blur_test\amax\dlls\railgun.dll` = `1cb7d4fc…`, 195 072 o (build STAB-02 B1), [VÉRIFIÉ] |
| Sources de ce build | `blur_mods.c` `36b1ef16…`, `railgun_module.c` `8e42f585…`, `.h` `a3bad96c…`, `custom_manager.*` inchangés : identiques au dépôt |
| Sauvegardes | `sauvegardes_stab03\` (DLL jouée `84d74d0c…`, configurations, journaux, build final) ; `natif\_backups_stab02_*` ; `natif\railgun\railgun.dll` (v8 `ee0f2ab5…`) ; `blur_extracted\mods\railgun_backup\` (fichiers du jeu d'origine avant l'installation du Railgun) |
| Blur | fermé au moment de l'audit |

**Versions du Railgun :**

| Version | Compilée | Installée | Réellement testée |
|---|---|---|---|
| v1 à v8 (`natif\railgun\railgun.c`, une seule DLL) | oui | v8 jusqu'au 20 nov. | oui : 1 307 tirs au journal (v8) |
| Multi-Manager du 20 nov. (`84d74d0c…`) | oui | 20-30 nov. | oui : 46 tirs le 29 nov. |
| STAB-02 B1 (`1cb7d4fc…`) | oui | depuis le 30 nov. 21:16 | oui : **session du 30 nov. 21:17-21:27** |

**Session du 30 nov. 21:17-21:27** (`blur_mods.log`) [JOURNAL] :
- démarrage complet : 20 patchs sur 21, crochet `Delete`, DLL épinglée, les 2 threads, les 6 sons ;
- **1 seule ligne `lan_on = 2`**, donc une seule course perso réglée par la Lua dans cette session ;
- **85 tirs, 85 destructions** (registre équilibré) ;
- 39 voitures touchées, 79 murs traversés, 4 boucliers cassés ;
- **0 « filtered spawn draw »** (voir §6) ;
- aucune ligne `CRITICAL` ou `DEGRADED`, aucun plantage signalé.

`aimods.log` et `photocam.log` ont été écrits pendant la même session ; leur cohabitation a fonctionné.

⚠ Le livrable D de STAB-03 (`POWERUPS_STAB03_FIRST_LAUNCH_REPORT.md`) **n'a pas été écrit** : la mission est passée à STAB-04. Les éléments ci-dessus en tiennent lieu.

---

## 2. Historique des tentatives

| Élément | Version / mission | Fichier | Modification | Résultat | Preuve | État actuel |
|---|---|---|---|---|---|---|
| Remplacer le SuperShield | v2 (`8fd5507`) | `railgun.c` → module | type 10 → objet Bolt « Railgun » (`CreatePickup` 0xBAB600) | succès | journaux, tirs | conservé |
| **Nom « RAILGUN »** | v2 (`railgun_install.py`, `NAME`) | `gamedata\xt\loc\common.loc`, clé 1665195695 | « SUPER SHIELD / SUPER BOUCLIER… » → `RAILGUN` dans **toutes les langues** | appliqué | [DONNÉES] décodé dans `Blur_test` : `RAILGUN` en, fr, de, it… ; l'original est dans `railgun_backup` | **conservé** |
| Couleur du HUD blanc titane | v2 (`railgun_install.py` `recolour`) | `gamedata\xt\ui.bin` (`UiXtConfig.superShield`) | rose `!255 153 153 255` → titane `!232 236 242 255` | appliqué le 17 nov. | — | **PERDU** : le `ui.bin` actuel de `Blur_test` (28 nov. 19:36) est **identique octet par octet** à l'original de `railgun_backup`. Une installation ultérieure (pack ou HUD) l'a écrasé. Le HUD du Railgun est donc revenu **rose** [DONNÉES] |
| Icône HUD (étoile 104) | études HUD (17 nov.) | `ui.bin` `texture_index` | étoile du SuperShield, case 104 de `perk_sheet_support` | essai « Shield 104 » **réussi en jeu** (`58b723f`) | [DOC] + commit | le Railgun utilise l'étoile, case 104, par défaut. **Pas d'icône propre au Railgun** |
| Planche d'icônes à 10 cases (100-109) | `576c83e`, `062d552` | `UI\data\ui_common.bpr` | planche agrandie | validée en jeu **dans `Blur_test_hud_atlas`** | commit | **pas dans `Blur_test`** (`ui_common.bpr` différent : `860ea480…` contre `3b702032…`) |
| Bonus posé sur la piste | `cf29191`, `fa6d0f1` | `shield_pickup_icon.py` | triangle 6 du Bouclier | affiché en jeu | commit | concerne le Bouclier, **pas le Railgun** |
| Effets propres | v2-v7 (`994a2fc`, `51079a4`, `railgun_fx.py`) | `pickups.bin`, `dynamiceffects.bin`, 8 × `animations\perks\railgun_*.cycle` | niveau propre accroché au SuperShield : charge Shunt et Nitro, traînée de lumière, néon, impact orbe et Shock, lumières blanches | installé | [DONNÉES] `pickups.bin` et `dynamiceffects.bin` ≠ originaux ; 8 `.cycle` présents | conservé, **pas revu en jeu depuis STAB-02** |
| Rayon (faisceau) | v3 → `ec8a01d` | `railgun.c` | « rayon retiré des tirs » | retiré | commit | **absent** : pas de maillage de faisceau |
| Tir arrière visible | v4, v5 | module (`pdi_hook`, `rear_speed 300`) | tir avant retourné, vitesse 300 m/s | horizontal confirmé (v7-v8) | [JOURNAL] v8 | conservé ; visibilité au rétroviseur **jamais confirmée** |
| Particules au rétroviseur | Multi-Manager du 19 nov. | patch 0x4294C5 | réactive `DynamicEffectRenderer` dans le rétroviseur | jamais évalué | — | STAB-02 : option `mirror_particles`, **à 0 par défaut** |
| Sons | v2 à v7 | 6 WAV + mixeur `waveOut` | voir §5 | « boueux, plusieurs fois » corrigé en v5 [DOC] | v5, v7 | conservé |
| Sons d'orbe d'origine coupés | v5 | patch 0x535770 | filtre les messages audio du sous-système 9 portant l'identifiant d'un Railgun | succès [DOC] | v5 | conservé |
| Apparition sur la piste | v2, `5aa55be`, v5, v8 | 0xB5B497, 0xB5B4AF, `GenerateNextPickupType` | autorise le type 10 au tirage | succès en course perso | journaux | conservé ; **SOLO : problème** (§6) |
| IA | v3 (`3b068b7`) | 0x47CC60 `pick`, 0xBAB5E4 `bolt_case` | une IA qui ramasse un Railgun reçoit un **Bolt** ; son prochain Bolt est tiré comme Railgun | succès [OBSERVÉ en LAN] | v3, utilisateur | conservé |
| Railgun seul | v5 → MM → STAB-02 | Lua + `setup_pickup_actor` | v8 (Bolt activé en coulisse) puis détection auto, retirée en STAB-02 | v8 en solo [DOC] ; STAB-02 **non testé** | — | demande explicite de l'hôte seulement |

---

## 3. Audit du HUD

### 3.1 Fonctionnement d'origine [DOC `POWERUPS_HUD.md`, adresses Confirmé]

- **Icône :**
  - `UIPerks2::Render` choisit l'entrée de `ui.bin` (`UiPerkDisplayParameters`) d'après le type du bonus en réserve. Pour le type 10, c'est l'entrée `superShield` (+0x2D0, aiguillage 0xC553CB).
  - Chaque entrée `UIPerkInfo` contient : `texture_index` (+0), `colour_fill` (+4), `colour_glow` (+8), `colour_text` (+0xC) et `loc_id_name`.
- **Planches d'icônes :**
  - `perk_sheet` et `perk_sheet_support` (plus leurs versions inversées) dans `ui_common.bpr`, découpées par les gadgets `hud_objects` de `ui.bin` ;
  - le SuperShield utilise la case **104**, une étoile.
- **Nom :** `loc_id_name` de l'entrée `superShield`, qui pointe vers la chaîne 1665195695 de `common.loc`.
- **Réserve :** 3 cases (`PickupStore`). Le HUD lit le type et le nombre de tirs de chaque case (`GetPerkInfo(type, nbTirs, modBolt)`).
  - Il n'existe **pas** d'identifiant propre à chaque case, en dehors de `mPickupGroupId`, qui est un compteur par voiture.
  - Le carrousel suit la voiture ou le HUD selon la caméra.
- **Animations et transitions :** pilotées par le rendu de `UIPerks2` (carrousel, case vide = `hud_main` texture 5).
  - Les déclencheurs précis de l'activation et de la consommation n'ont **pas été retrouvés** dans les études [NON RETROUVÉ].
- **Points d'accroche connus :** 0xC59293 (adresse de la case `&mPickupStore[i]`, `mPickupGroupId` à +0x10) et 0xC57F89 (icône au-dessus d'un adversaire). Ce sont des points identifiés, **pas utilisés** à ce jour.

### 3.2 Ce que montre le HUD du Railgun aujourd'hui

| Élément | État | Preuve |
|---|---|---|
| Icône | étoile du SuperShield (case 104) | [DOC] essai 104 ; `ui.bin` d'origine |
| Couleur | **rose**, celle d'origine du SuperShield : le titane a été perdu | [DONNÉES] `ui.bin` = original |
| Nom | `RAILGUN` (toutes les langues) | [DONNÉES] `common.loc` décodé |
| Réserve | celle du jeu (type 10, 1 tir) | [CODE] |
| Icône au-dessus des IA | une IA reçoit un **Bolt** au ramassage : on voit donc l'icône **Bolt** au-dessus d'elle, pas celle du Railgun | [CODE] `pick()` |
| Menu de course perso | ligne « Railgun » = texte `UIText.CMN_SUPER_SHIELD`, donc la même chaîne `RAILGUN`, et l'icône `perk_bolt` | [CODE] `railgun.lua` |

### 3.3 « RAILGUN » ou « Railgun » ?

- **Origine de la chaîne :** une **ressource**, la clé 1665195695 de `common.loc`, écrite par `railgun_install.py` (`NAME = "RAILGUN"`). Ce n'est pas du code natif. Côté Lua, elle n'apparaît que par `CMN_SUPER_SHIELD`.
- **Convention du jeu :**
  - le `common.loc` d'origine contient les **deux** formes pour les autres bonus (`NITRO` / `Nitro`, `MINE` / `Mine`, `BOUCLIER` / `Bouclier`, `SURCHARGE` / `Surcharge`, `ÉCLAIR` / `éclair`…), selon le contexte ;
  - le SuperShield n'avait **qu'une** chaîne, en majuscules (`SUPER SHIELD`).
- **Conclusion :** passer à `Railgun` est possible, mais [HYPOTHÈSE] le texte du HUD des bonus d'origine est probablement en majuscules. À trancher en comparant à l'écran avec le nom d'un bonus d'origine, avant de changer.

### 3.4 Intégration proposée (sans nouveau crochet)

1. **Icône propre :**
   - redessiner la case 104 (le SuperShield n'apparaît nulle part ailleurs, donc rien d'autre ne change) ;
   - **ou** installer dans `Blur_test` la planche à 10 cases déjà validée, et donner au Railgun une case 105 à 109 par `texture_index` (données seules).
2. **Couleurs :** réappliquer `recolour` (titane) sur le `ui.bin` actuel, en vérifiant qu'il ne contient rien d'autre.
3. **Nom :** décision de casse (§3.3) ; c'est une seule chaîne de `common.loc`.
4. **Réserve, activation, consommation :** elles sont déjà gérées par le jeu pour le type 10. Les vérifier en jeu avant d'y toucher.
5. **IA :** l'icône Bolt au-dessus des IA est une conséquence du mécanisme « IA = Bolt armé ». La corriger demanderait le crochet 0xC57F89, ou de laisser l'IA garder le type 10 : **profond**, à faire plus tard.

---

## 4. Audit visuel et caméras

### 4.1 Ce qui compose le Railgun à l'écran [CODE `railgun_fx.py`, DONNÉES]

| Partie | Nature (moteur) | Contenu |
|---|---|---|
| Projectile | maillage de la spirale du Bolt (`Blind_projectile_01`) **et** `LightSpecialFX` blanche | modèle d'orbe, lumière ×4 |
| Faisceau | — | **aucun** (rayon retiré en v3) |
| Traînée | `ParticleSpecialFX` (`RearLightTrail` cloné : traînée lumineuse lente et néon) | particules |
| Charge (avant / arrière) | maillages `ShuntBuild2` / `ShuntBuildRev` (`.cycle` recolorés) + lumière + effet d'écran (anneaux du Nitro) + secousse | Local, Internal, External |
| Flash de tir | `LightSpecialFX` | lumière ×2,8 |
| Impact voiture | coque de la Shock + étincelles (maillages) + lumières | External / Local |
| Impact orbe | maillages `blindfire_hit_01` + lumière | Global |
| Destruction de fin de course | rien de spécifique (fin de l'orbe) | — |
| Effets caméra | secousse `CameraSpecialFX` (tireur seulement) + effet d'écran | confirmé en v5 [DOC] |

### 4.2 Différences selon la vue

| Vue | Maillages | Particules (traînée) | Lumières | Source |
|---|---|---|---|---|
| Principale (avant) | ✅ | ✅ | ✅ | moteur |
| Caméra arrière (« regarder derrière ») | ✅ | ✅ | ✅ [HYPOTHÈSE : rendu normal] | non testé |
| **Rétroviseur** | ✅ (aucun effet n'a `ExcludeFromMirror`) | ❌ | ❌ | `Mirror.cpp:66-67` [DOC, Fort] : `DisableRenderNode(DynamicLight)` **et** `DisableRenderNode(DynamicEffectRenderer)` |
| Vue intérieure | rôle `Internal` | ✅ | ✅ | [DOC] |

**Pourquoi la lumière manque au rétroviseur :**
- c'est la **règle du moteur, pour tous les bonus** : le rétroviseur coupe les lumières dynamiques **et** les particules ;
- `mirror_particles 1` ne rétablit **que** les particules. Les octets d'origine en 0x4294C5 (`not ecx ; and [eax+0x28],ecx`) correspondent à la désactivation de `DynamicEffectRenderer` ;
- **les lumières restent coupées** : une seconde instruction juste après (`and dword ptr [eax+0x6F8], …`, lue en RECOVERY-01) est [HYPOTHÈSE] la désactivation de `DynamicLight`, **non patchée** ;
- dans le rétroviseur, on ne verra donc du Railgun que l'orbe (maillage), et pendant très peu d'images : à 300 m/s il traverse vite le champ.

**`mirror_particles 1` :**
- **ce qu'il apporterait :** les traînées, étincelles et fumées de **tous** les effets dans le rétroviseur, y compris celles des 8 bonus d'origine, des voitures et du décor si elles passent par le même renderer ;
- **ce qu'il n'apporterait pas :** les lumières ;
- **coût :** performance non mesurée.

Non activé, comme demandé.

**Corrections possibles :**
- (a) un **maillage de faisceau** (un « rayon » en modèle) : visible partout, rétroviseur compris, et c'est la règle recommandée par l'étude ;
- (b) un patch « lumières au rétroviseur » à part, pour **tous** les effets : à étudier, impact global ;
- (c) `mirror_particles 1` : impact global, à évaluer en jeu.

---

## 5. Audit audio

### 5.1 Les six sons [CODE, DONNÉES, JOURNAL]

**Format commun :** WAV PCM 44,1 kHz, 16 bits, stéréo, joués par le mixeur maison (thread audio, `waveOut`, blocs de 1 024 échantillons, 16 voix).

| Fichier | Durée | Événement | Déclencheur | Conditions | Spatialisation, volume |
|---|---|---|---|---|---|
| `railgun_fire.wav` | 3,9 s | charge et tir avant (charge de la durée de `delay`, 1 s) | `after_ctor` → `play_at` | **seulement si le tireur est le joueur humain** | position du tireur ; volume `0,7 × (1 − d/400)^0,6`, panoramique gauche / droite à ±70 % |
| `railgun_fire_rear.wav` | 4,1 s | charge et tir arrière (0,5 s) | idem | idem | idem |
| `railgun_hit_car.wav` | 2,7 s | voiture traversée | `trigger_hook` si le jeu a vraiment touché | tous les tireurs | position de la victime, portée 300 m |
| `railgun_hit_wall.wav` | 2,3 s | mur traversé | `wall_hit` (1 son par traversée, écart de 150 ms) | tous | point d'impact, 300 m |
| `railgun_loop.wav` | 4,3 s, en boucle | projectile avant en vol | `loops()` dans le thread audio | tant que l'objet est vivant | suit l'orbe, 400 m, gain recalculé à chaque bloc (~23 ms) |
| `railgun_loop_rear.wav` | 4,1 s, en boucle | projectile arrière en vol | idem | idem | idem |

**Autres comportements :**
- **Atténuation pendant la charge :** le volume baisse de 45 % puis remonte en 1 s, pour le **tireur humain** seulement. Elle passe par `waveOutSetVolume`. D'après le commentaire de la v8, [HYPOTHÈSE] ce réglage agit sur toute l'application, donc baisse aussi le son du jeu, comme le fait le Shunt.
- **Sons d'origine du Bolt :** filtrés (0x535770) pour tout projectile Railgun.

### 5.2 Lacunes et risques

1. **Tir d'une IA silencieux.** La charge et le tir ne sont joués que si le tireur est humain, et la clé `fire_range` (« an AI's railgun shot is heard up to 400 m ») n'est **jamais utilisée pour un tir d'IA**. On n'entend une IA que par la boucle de vol. C'est une **anomalie** : la documentation et le code divergent.
2. **Aucun son :**
   - au ramassage (inconnu : le jeu joue peut-être celui du SuperShield) [NON RETROUVÉ] ;
   - bouclier cassé ;
   - fin de vie du projectile (il s'arrête net) ;
   - destruction d'orbe, de Mine ou de Shunt par écrasement.
3. **Pause :** Blur se met en pause quand il perd le focus, mais notre thread audio continue. Les boucles des projectiles figés continuent donc de jouer [HYPOTHÈSE, à tester].
4. **Volumes du jeu :** notre mixeur est **indépendant** des réglages de volume du jeu (effets, musique). Ce n'est pas le cas des bonus d'origine.
5. **Tirs rapprochés :** les 16 voix sont partagées ; un son d'impact remplace la voix non bouclée la plus ancienne, et les boucles ne sont jamais remplacées. Au-delà de 16 sons simultanés, des sons sont perdus.
6. **Destruction d'une voiture :** pas de son propre au Railgun. Celui du jeu est intact.
7. **Synchronisation :** la file d'attente de 32 sons est lue à chaque bloc, soit environ 23 ms de latence, et la spatialisation est calculée **par rapport au joueur 1 seulement**.

**Comparaison avec les bonus d'origine :** ceux-ci passent par le moteur audio du jeu (`Audio::InterfaceController`, sous-système 9), avec ses bus, son mixage et ses effets (`finalperksubmix`). Le Railgun, lui, est **hors moteur**.

---

## 6. Apparition sur la piste et IA

### 6.1 Logique actuelle [CODE]

- **Tirage d'un emplacement** (`SetRandomPickupType` 0xB5B492). Le jeu exclut en dur le SuperShield (type 10). Le patch **0xB5B497** (`spawn_thunk`) laisse passer le type 10 si `spawn_roll()` l'accepte :
  - `lan_on ≥ 2` (On ou Seul) : **toujours accepté** ;
  - `lan_on = 1` (valeur par défaut, Lua non appelée) : **accepté à 35 %** (`spawn 0.35`) ;
  - `lan_on = 0` (Off) : jamais.
- **Filtre de l'emplacement** (0xB5B4AF, `shuffle_thunk`). Quand l'emplacement restreint les types (`ShuffleTypes`), le Railgun n'est permis que là où l'orbe (bit 3) l'est. En mode Seul, il est permis partout. Le compteur `draws` n'augmente que sur ce chemin.
- **Type suivant** (bonus aléatoires, `GenerateNextPickupType`) : forcé à 10 **uniquement en mode Seul**.
- **Le patch n'ajoute aucune probabilité.** Il ne fait que **lever l'exclusion**. Le type 10 doit donc déjà avoir un poids non nul dans le tirage :
  - en course perso, d'où vient ce poids ? [NON RETROUVÉ ; HYPOTHÈSE : `BaseProbability` du SuperShield dans `pickups.bin`] ;
  - **en carrière, `AmaxEvent.pickupProbabilities` à 0 « retire le type des emplacements »** (`PickupPositionActor.cpp:163`, [DOC]).

### 6.2 Pourquoi le SOLO diffère [HYPOTHÈSES classées]

Ce que contient le journal : **une seule course perso réglée** (`lan_on = 2`) et 85 tirs. Rien ne permet de rattacher ces tirs à l'une ou l'autre course de la session.

1. **(La plus probable)** Le « SOLO » était une épreuve de **carrière ou solo** :
   - le jeu y utilise les listes d'emplacements `ActorLists` (solo), différentes de `MultiplayerActorLists` [DOC] ;
   - ces listes ont des **types fixes** (`PickupType` non nul, donc aucun tirage) et/ou une probabilité du SuperShield **à 0** dans l'épreuve ;
   - le tirage n'atteint donc jamais le type 10. Nos patchs n'agissent que sur le **tirage**, pas sur les types fixes.
2. La Lua (`Amax.SetupRace`) n'est appelée que pour une course perso. En solo, `lan_on` reste à sa valeur par défaut (1, soit 35 %), ou à la dernière valeur réglée.
3. Si le « SOLO » était la course perso lancée seul en LAN (touche F1, plugin `solo`), le comportement devrait être celui du LAN. Le contexte reste **à établir** avec l'utilisateur.

### 6.3 Les bonus d'origine sont-ils conservés ?

- En mode On ou par défaut : oui. Le Railgun s'ajoute au tirage, rien n'est retiré [CODE].
- En mode Seul : volontairement, plus aucun bonus d'origine.

### 6.4 IA

**Mécanisme :**
- une IA qui ramasse un type 10 reçoit un **Bolt** à 1 tir, et un indicateur `armed` ;
- son **prochain tir de Bolt**, même d'un Bolt ramassé ailleurs, part en Railgun (`bolt_case`) ;
- l'IA « utilise » donc le Railgun avec sa logique du Bolt (portée, visée). C'est confirmé en jeu en LAN [OBSERVÉ], et l'était en v3 [DOC].

**Limites :**
- l'icône au-dessus de l'IA est celle du Bolt ;
- un Bolt d'origine ramassé après un Railgun peut partir en Railgun ;
- l'IA n'a pas de comportement « tir arrière » propre ;
- en solo, l'IA ne verra jamais de Railgun si les emplacements n'en produisent pas (§6.2).

### 6.5 Client et serveur

- Chaque machine tire ses emplacements ; en mode « positions fixes », c'est l'hôte. Le type tiré est envoyé aux autres (`Add_SetPowerupType`) [DOC].
- La Lua (`lan_on`) ne tourne **que chez l'hôte**. Un client a `lan_on = 1` : 35 % de Railgun s'il tire lui-même, et jamais le mode Seul.
- **Aucun essai à plusieurs machines n'a jamais été fait.** Le contexte LAN de l'observation (un seul PC avec des IA, ou plusieurs PC) **reste à établir**.

---

## 7. Compatibilité et régressions

### 7.1 Sites occupés par le Railgun (à ne pas repatcher par un 2e bonus) [CODE]

| Domaine | Adresses |
|---|---|
| Tirage et emplacements | 0xB5B497, 0xB5B4AF, 0xB52D5C, 0xB52D85, 0xB5B048 |
| Création | 0xBAB600 (case SuperShield), 0xBAB5E4 (case Bolt), 0xBAAF9F, 0xBAB083, 0xBEED50 (constructeurs du Bolt) |
| Vtables du Bolt | 0xEE15C0, 0xEE1620 (`Trigger`), 0xEE1580 (`PostDelayInitialise`) |
| Collisions et dégâts | 0xBECB2A (`KillPickup`), 0xBE654B (murs), 0xBA8CC0 (`GetDamageToApply`) |
| Effets | 0xBA8D00, 0x474170 (`GetRLSubTypeLevel`) |
| Audio, ramassage | 0x535770, 0x47CC60 (`GetNumShotsAwarded`) |
| Rendu (optionnel) | 0x4294C5 |
| Cycle de vie | 0xBA9D00 (`Delete`, commun à tous les modules) |

**Conséquence pour un 2e bonus :**
- les crochets du Bolt (constructeur, vtable, `Trigger`, `KillPickup`, murs, dégâts) **décident aujourd'hui « Railgun ou pas »** ;
- un 2e bonus basé sur le Bolt devra passer par un **aiguillage commun** (le registre sait déjà le `custom_id`), pas par de nouveaux patchs aux mêmes adresses ;
- un bonus basé sur la Barge (0xEE0D58, constructeur 0xBE9230) ne touche aucun de ces sites, sauf `Delete`, qui est déjà commun ;
- **il ne reste aucun type libre** : `CreatePickup` borne les types à 10, et le 10 est pris. Un 2e bonus devra être un **sous-type ou une variante d'un type existant**, suivi par le registre et la réserve.

### 7.2 Autres modules [JOURNAL, CODE]

- `aimods.dll`, `b2gravity.dll`, `photocam.dll` : aucune des 22 adresses n'apparaît dans leurs sources du dépôt.
- La session du 30 nov. s'est déroulée sans erreur, avec `photocam` installé (`9e006a96…`).
- **Point ouvert :** le `photocam.dll` installé n'est pas la version du dépôt, donc ses sources exactes ne sont pas vérifiables.

### 7.3 Dégâts

- Toujours écrits temporairement dans les données partagées du Bolt (`bal+0x1C`) pendant `Trigger`, puis restaurés.
- Cela suppose que tout se passe sur le thread du jeu, ce qui semble être le cas.
- Un Bolt d'origine tiré pendant la même image n'est pas affecté (restauration immédiate) [CODE].

---

## 8. Tableau des fonctionnalités

| Fonctionnalité | Statut |
|---|---|
| Chargement : 20 patchs + `Delete`, épinglage, threads | **VALIDÉ** (journal du 30 nov.) |
| Cycle de vie : créations = destructions | **VALIDÉ** (85 / 85) |
| Tir avant, traversée des voitures et murs, bouclier cassé | **VALIDÉ** techniquement (journal) ; visuel non revu |
| Tir arrière | OBSERVÉ MAIS INCOMPLET (v8 au journal ; STAB-02 non mesuré) |
| Apparition en course perso et LAN | OBSERVÉ MAIS INCOMPLET (contexte LAN inconnu) |
| Apparition en SOLO | **BLOQUÉ / défaut** (cause probable : listes solo ou probabilité d'épreuve, §6.2) |
| IA qui tire le Railgun | OBSERVÉ MAIS INCOMPLET (mécanisme Bolt armé ; icône Bolt) |
| Mode Railgun seul (STAB-02) | NON TESTÉ |
| Course sans bonus respectée | NON TESTÉ |
| Icône HUD propre | NON IMPLÉMENTÉ (étoile du SuperShield) |
| Couleur HUD titane | **perdue** : NON IMPLÉMENTÉ dans l'installation actuelle |
| Nom `Railgun` | NON IMPLÉMENTÉ (`RAILGUN` en majuscules) ; décision de casse à prendre |
| Faisceau | NON IMPLÉMENTÉ (retiré en v3) |
| Lumière et traînée au rétroviseur | BLOQUÉ par le moteur (règle commune) ; option particules NON TESTÉE |
| Caméra arrière | NON TESTÉ |
| Sons joueur (charge, tir, vol, impacts) | OBSERVÉ MAIS INCOMPLET (chargés ; écoute STAB-02 non documentée) |
| Son du tir d'une IA | NON IMPLÉMENTÉ (anomalie §5.2-1) |
| Sons ramassage, bouclier, fin de vie | NON IMPLÉMENTÉ |
| Sons et pause du jeu, réglages de volume du jeu | NON TESTÉ / non intégré |
| LAN multi-machines | NON TESTÉ |
| Plusieurs joueurs locaux | NON IMPLÉMENTÉ |

---

## 9. Plan de correction priorisé

| Prio | Défaut | Cause (connue / hypothèse) | Fichiers | Points d'accroche existants | Difficulté | Risques | Validation | Dépend de |
|---|---|---|---|---|---|---|---|---|
| **P0-1** | Pas de Railgun en SOLO | H1 : listes solo à types fixes ou probabilité d'épreuve à 0 | module (journal), puis `spawn_thunk` ou données | 0xB5B497 / 0xB5B4AF, `PickupPositionActor` 0xB5B492 | moyenne | modifier la carrière (ne toucher qu'en `Blur_test`) | **d'abord un diagnostic** : journal par tirage (type, poids, liste solo ou multi, mode de l'épreuve) ; puis correction | contexte « SOLO » précisé par l'utilisateur |
| P0-2 | Contexte LAN flou | — | aucun | — | faible | — | l'utilisateur précise : un PC avec IA ou plusieurs PC | — |
| P0-3 | Mode Seul, course sans bonus | non testés | aucun | — | faible | — | tests T3 à T7 de `STAB02_AUDIT_FINAL.md` | — |
| P0-4 | Tir d'IA silencieux | condition « humain » dans `after_ctor` | `railgun_module.c` | `play_at`, `fire_range` | faible | IA trop bruyantes : à régler avec `fire_range` | écoute avec 2 ou 3 IA | — |
| **P1-1** | Couleur HUD perdue | `ui.bin` écrasé le 28 nov. | `ui.bin` (via `railgun_install.recolour`) | entrée `superShield` | faible | écraser d'autres changements de `ui.bin` : diff avant | capture du HUD | identifier qui a écrit `ui.bin` le 28 nov. |
| P1-2 | Icône propre | aucune icône dédiée | `ui_common.bpr` (case 104) **ou** planche à 10 cases + `texture_index` | `perk_icons.py`, essais HUD validés | moyenne | autres HUD (Bouclier 104 non utilisé en jeu normal) | capture des 2 carrousels | P1-1 |
| P1-3 | Nom | `NAME = "RAILGUN"` | `common.loc` (1 clé) | `railgun_install.rename` | faible | casse non conforme au jeu | comparer à l'écran avec un bonus d'origine | décision utilisateur |
| P1-4 | Icône au-dessus des IA = Bolt | mécanisme IA = Bolt armé | — | 0xC57F89 | élevée | — | — | registre de réserve |
| **P2-1** | Pas de faisceau ; rien au rétroviseur | particules et lumières coupées par le moteur | `railgun_fx.py` (`pickups.bin`, `dynamiceffects.bin`) | `AnimatedMeshSpecialFX` | moyenne à élevée | performances, lisibilité | vues avant, arrière, rétroviseur | — |
| P2-2 | `mirror_particles` | effet global | `railgun.txt` | 0x4294C5 | faible (essai) | effets d'origine changés | essai A/B en jeu | — |
| P2-3 | Lumière au rétroviseur | `DisableRenderNode(DynamicLight)` | nouveau patch optionnel | près de 0x4294C5 [HYPOTHÈSE] | moyenne | global | essai A/B | P2-2 |
| P2-4 | Recoloration des modèles | jamais finie | `.cycle`, `railgun_fx.py` | `recolour_cycle` | moyenne | — | captures | — |
| **P3-1** | Sons absents (ramassage, bouclier, fin) | non prévus | WAV + `railgun_module.c` | `trigger_hook`, `Railgun_OnDestroy` | moyenne | surcharge sonore | écoute | P0-4 |
| P3-2 | Sons pendant la pause | thread indépendant | `railgun_module.c` | lire l'état de pause du jeu [À TROUVER] | moyenne | — | perte de focus pendant un tir | — |
| P3-3 | Hors moteur audio (volumes) | mixeur maison | — | sous-système 9 (0x535770) | élevée | gros chantier | — | — |
| **P4** | Validation | — | — | — | — | — | T1 à T15 de `STAB02_AUDIT_FINAL.md` + tests HUD, visuels, sons | P0 à P3 |

---

## 10. Preuves et références

- **Journal :** `Blur_test\amax\dlls\blur_mods.log` (30 nov. 21:27:25, 212 lignes, 18 445 o) ; sauvegarde des précédents dans `sauvegardes_stab03\journaux_avant_lancement_D\`.
- **Fichiers installés :**
  - `Blur_test\gamedata\xt\loc\common.loc` : clé 1665195695 = `RAILGUN` (décodé) ;
  - l'original dans `blur_extracted\mods\railgun_backup\common.loc` = `SUPER SHIELD`, etc.
- **`ui.bin` :** `Blur_test\gamedata\xt\ui.bin` (28 nov. 19:36) est identique (`cmp`) à `blur_extracted\mods\railgun_backup\ui.bin`.
- **Effets :** `pickups.bin` et `dynamiceffects.bin` de `Blur_test` ≠ originaux (`railgun_fx`) ; 8 `animations\perks\railgun_*.cycle`.
- **`ui_common.bpr` :** `Blur_test` `860ea480…` ; planche à 10 cases dans `Blur_test_hud_atlas` `3b702032…`.
- **Code :**
  - `natif\modules\railgun\railgun_module.c` : `spawn_roll`, `spawn_thunk`, `shuffle_thunk`, `pick`, `bolt_setup`, `after_ctor` (condition humain), `trigger_hook`, `wall_hit`, `loops`, `mix`, `duck_gain` ;
  - `natif\railgun\railgun.lua` (`UIText.CMN_SUPER_SHIELD`, `perk_bolt`) ;
  - `railgun_install.py` (`NAME`, `recolour`, `rename`) ;
  - `railgun_fx.py`.
- **Documents :**
  - `docs\POWERUPS.md` §7 (rétroviseur, `Mirror.cpp:66-67`), §9.2 (tirage), §10 (LAN) ;
  - `docs\POWERUPS_HUD.md` (entrées `ui.bin`, case 104, 0xC59293, 0xC57F89) ;
  - `docs\CONNAISSANCES.md` (v4-v5, rétroviseur l. 4557) ;
  - commits `58b723f`, `062d552`, `ec8a01d`, `51079a4`, `5aa55be`, `c3fd62e`.

---

## 11. Prochaine mission recommandée

**POWERUPS-STAB-05 — Diagnostic d'apparition SOLO et restauration du HUD**, en deux volets courts :

1. **Avant tout :** l'utilisateur précise les contextes « SOLO » (carrière ? course perso seul ?) et « LAN » (un PC avec IA ou plusieurs PC).
2. **Volet A, diagnostic P0-1 :**
   - instrumentation en lecture seule dans la DLL : une ligne de journal par tirage où le type 10 est candidat (poids, mode de l'épreuve, liste solo ou multi, type fixe ou non) ;
   - essai dans une épreuve solo, puis une course perso ;
   - correction seulement après ce diagnostic.
3. **Volet B, P1-1 + P1-3, données seules :**
   - réappliquer la couleur titane sur le `ui.bin` actuel, après diff ;
   - décider de la casse du nom.
4. **Ensuite :** P0-4 (son du tir d'une IA), puis l'icône propre (P1-2).

---

## Verdict global

**Base technique saine.** Démarrage, cycle de vie et équilibre des tirs sont validés en jeu (85 / 85).

**Intégration incomplète :**
- apparition en SOLO défaillante, cause probable identifiée mais à confirmer ;
- HUD revenu à la couleur rose du SuperShield, sans icône propre ;
- nom en majuscules ;
- pas de faisceau, et rien au rétroviseur à cause d'une règle du moteur ;
- tir des IA silencieux ;
- plusieurs événements sans son.

Aucun de ces points ne remet en cause le Multi-Manager. **En attente du retour de l'utilisateur avant toute implémentation.**
