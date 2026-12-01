# Power-ups de Blur — référence native (consolidation STAB-05)

- **Date** : 2026-11-30, en lecture seule.
- **Rôle** : point d'entrée commun. Ce document **ne remplace pas** les études détaillées : il les résume, les recoupe et renvoie vers elles (§15).
- **Matrice comparative des huit bonus** : `POWERUPS_NATIVE_FEATURE_MATRIX.md`.

**Niveaux de preuve :**
- **CONFIRMÉ CODE** : lu dans `Blur.exe` (désassemblage), dans les données du jeu, ou dans la source privée de juin 2010. Pour la source seule, voir la réserve ci-dessous.
- **CONFIRMÉ EN JEU** ;
- **CORROBORÉ** ;
- **HYPOTHÈSE** ;
- **INCONNU**.

**Réserve sur la source privée (BlurRebuilt, juin 2010) :** `Blur.exe` date de mai 2010. Un comportement lu **seulement** dans la source est noté « CONFIRMÉ CODE (source) ». Il doit être recoupé dans l'exe ou en jeu avant d'être considéré comme acquis (règle reprise de `POWERUPS.md` §0).

**Chemins :**
- `src/` = `Jeux_WII\blur_source\BlurRebuilt\code\amax\game\` ;
- `docs/` = `Jeux_WII\blur_tools\docs\`.

---

## 1. Architecture générale

**Classes et types :**
- Une classe C++ par variante (`PickupClasses.h`, 20 classes). Le **comportement est codé en dur** ; les **réglages et les effets viennent des données** (`pickups.bin`). CONFIRMÉ CODE.
- **11 types** (`E_PICKUP_TYPE`, `RLEnums.h:92`) :

| n° | Interne | Nom |
|---|---|---|
| 0 | Nitrous | Nitro |
| 1 | Shock | Shock |
| 2 | Shunt | Shunt |
| 3 | Blindfire | Bolt (« Orbes » en français) |
| 4 | Barge | Barge |
| 5 | Bomb | Mine |
| 6 | Repair | Réparation |
| 7 | Shield | Bouclier |
| 8 | Fan | — |
| 9 | Stopwatch | — |
| 10 | SuperShield | Super bouclier, **pris par le Railgun** |

  Ce numéro sert d'**index** partout : réserve, réseau (4 bits), IA (`m_IhavePerks[8]`), audio, HUD, `ShuffleTypes` (1 octet). CONFIRMÉ CODE.
- **10 sous-types** (`E_PICKUP_SUB_TYPE`) : `NORMAL`, `DOUBLE_TAP`, `REVERSED`, `REVERSED_DOUBLE_TAP`, `DECOY`, `MOD`, `MOD_REVERSED`, `SUB_MOD`, `SUB_MOD_REVERSED`, `MINI`.
  - Dans `pickups.bin`, chaque type a **7 poignées de niveau** (Normal, DoubleTap, Reversed, ReversedDoubleTap, Mini, Modified, ReversedModified). CONFIRMÉ CODE.

**Création et destruction :**
- **Création** : `C_PickupsManager::CreatePickup` **0xBAAD50**. Switch sur le type en 0xBAADBA (table **0xBAB5D8**, 11 entrées ; types > 10 refusés en 0xBAADB0), puis switch par sous-type (le Bolt a sa table en **0xBAB614**). Les objets viennent de pools de taille fixe (`[ebp+0xA70]`). CONFIRMÉ CODE (exe).
- **Destruction** : `C_PickupsManager::Delete` **0xBA9D00**, 4 appelants seulement, aucun appel indirect. CONFIRMÉ CODE (exe), hooké par le Multi-Manager, **CONFIRMÉ EN JEU** (85 créations = 85 destructions le 30 nov.).

**Chaîne complète** (schéma détaillé : `docs/POWERUPS.md` §2.3) :

> emplacement (`actorpack`) → tirage du type → ramassage (2 m) → réserve (3 cases) → `StartPerk` (sous-type, délai) → `CreatePickup` → classe (`Update`, collisions) → effets (`SpecialFX` du niveau) + messages audio (sous-système 9) → `RegisterHitByPickup` → réseau (`Add_PickupFired`, `HitByPickup`).

**Il reste un seul type libre** (le 10, désormais Railgun). Ensuite, il n'y a plus que des **sous-types libres** des types existants, ou une recompilation. CONFIRMÉ CODE.

---

## 2. Les huit bonus d'origine (synthèse)

Toutes les valeurs : `docs/POWERUPS_DONNEES.md` (généré par `powerups_dump.py`). Comparatif complet : la matrice.

| Bonus | Famille | Classe / adresse connue | Projectile | Décidé en réseau par | Spécificité |
|---|---|---|---|---|---|
| Nitro | effet direct (soi) | `C_PickupEffectsNitrous` ; arrière `C_PickupNitrousReverse` | non (arrière : onde 10 m) | victime | courbe `BalancingGraph` ; probabilité de tirage **dépendante de la place** (seul bonus) |
| Shock | zone à distance | `C_PickupShock` + `C_ShockManager` | dômes ×3 posés à 50-150 m devant la cible, sur les tracés `.aid` | **hôte** (dômes), victime (coup) | chaque tir passe par le sous-type DoubleTap (aiguillage) ; freinage forcé |
| Shunt | projectile à tête chercheuse | `C_PickupShuntProjectile` ; ciblage 0x44DB20 | oui, 110 m/s | victime | guidage par variables `Perks.Shunt.*` codées en dur ; alerte ECM à 25 m |
| Bolt | projectile droit ×3 | `C_PickupBlindfireProjectile` **0xBEE5D0** ; tirs 0x4699F0 | oui, 300 m/s | **tireur** | 3 tirs ; 1 icône HUD par nombre de tirs |
| Barge | zone autour de soi | `C_PickupBarge`, vtable **0xEE0D58**, constructeur **0xBE9230**, `Update` **0xBE8360**, ellipse **0xBE6FB0**, décor **0xBE6970** | non | **tireur** | détruit Mines, Shunts et Bolts dans l'ellipse ; plusieurs voitures touchées |
| Mine | objet posé / lancé | `C_PickupBomb` (+ Reverse, Double, Master, Mini) | posée (avant : lancée 250 m/s) | victime (lancée : tireur) | vie 60 s ; plafond de 30 |
| Réparation | effet direct | — | non | local | +400 |
| Bouclier | défense | `C_PickupShield` **0xBE4E90** (`mShieldTime` +0xBC, `mShieldHealth` +0xC0) | non | local | relancer = redémarrer ; bloque tout sauf le Nitro arrière |

**Niveaux de preuve :**
- les adresses citées sont **CONFIRMÉ CODE (exe)** (`CONNAISSANCES.md`, études du 17 au 19 nov.) ;
- les comportements sont **CONFIRMÉ CODE (source)** ;
- les interactions T1 à T8 sont **CONFIRMÉ EN JEU** (`docs/POWERUP_BEHAVIOUR_STUDY.md` §2).

---

## 3. HUD

| Élément | Fonctionnement | Preuve |
|---|---|---|
| Entrée par type | `ui.bin` → `UiXtConfig.PerkDisplayParameters.<nom>` (16 champs fixes de 0x48 o) : `texture_index`, `colour_fill`, `colour_glow`, `colour_text`, `loc_id_name`, `past_loc_id_name` | CONFIRMÉ CODE (exe + données) |
| Choix de l'entrée | **`C_PerkDisplayParameters::GetPerkInfo` 0xC55320** (`thiscall`, 3 arguments, `ret 0xC`, 3 appelants) ; type 10 → +0x2D0 (`superShield`) | CONFIRMÉ CODE (exe) |
| Icônes | `ui_common.bpr` → `perk_sheet` (< 100) et `perk_sheet_support` (≥ 100), plus leurs versions inversées. Index : Mine 0, Barge 1, Shunt 2, Shock 3, Nitro 4, Bolt 5 / 9 / 6 (tirs restants), Bouclier 7, Réparation 8, SuperShield **104** (étoile), Bolts en plus 100-103 | CONFIRMÉ CODE |
| Seuil 100 | 0xC57FD1 / 0xC57FDC et 0xC592B8 / 0xC592CE choisissent la planche. L'index n'est **pas borné** : agrandir la planche suffit pour avoir 100 à 109 | CONFIRMÉ CODE + **CONFIRMÉ EN JEU** (cases 106-109, `062d552`) |
| Trois affichages | `Perks_MainAttached` (3D derrière la voiture, caméra extérieure) ; `Perks_MainHUD` (caméra pare-chocs) ; `ai_perks` (1 icône au-dessus de chaque adversaire) ; plus la couleur du point sur la barre de course | CONFIRMÉ CODE (source) |
| Animations | timelines `Unfold_Pickup`, `Show_Pickup`, `Pulse_Pickup`, `ability_active_pickup_slot1-3` ; changer de case = son `PerkSwitchActionIn` ; consommation = `RemovePerk` (les cases glissent) ; `AddPerk` (ramassage) **vide** | CONFIRMÉ CODE (source) |
| Nom affiché | `loc_id_name` : **aucun lecteur trouvé dans le C++** (peut-être le Lua `InGameScoring`). Le message « touché par… » est désactivé (`return;` dans `UITargeting::ProcessHitByPerk`) | CONFIRMÉ CODE (source) ; lecteur **INCONNU** |
| Casse des noms | les noms d'origine sont en **majuscules** dans `common.loc` (`BOLT` / `ORBES`, `BARGE` / `IMPACT`, `NITRO`, `MINE`…). Des variantes en casse normale existent sous d'autres clés, pour d'autres contextes | CONFIRMÉ CODE (données décodées le 30 nov.) |
| Deux noms par type | `PickupType.LocString` (`pickups.bin`) **et** `loc_id_name` (`ui.bin`) sont deux clés différentes. SuperShield : `LocString` 21130432 (**absente de tous les `.loc`**) ; `loc_id_name` 1665195695 (`SUPER SHIELD`, aujourd'hui `RAILGUN`) | CONFIRMÉ CODE (données) — **nouveau** |
| IA et HUD | `ai_perks` montre le type de la réserve de l'IA | CONFIRMÉ CODE |

---

## 4. Audio et SFX

| Élément | Fonctionnement | Preuve |
|---|---|---|
| Entrée | la logique envoie des messages au **sous-système 9** par `Audio::InterfaceController::SendMessageToSubsystem` **0x535770** (`thiscall`, `ret 0x10`) : `Fire`, `Fire_Projectile`, `Hit`, `Projectile_Hit_World`, `Ended`, `UpdateMatrix`, `SetFXDurations` | CONFIRMÉ CODE (exe) + EN JEU (filtre du Railgun) |
| Entités | une entité par bonus actif. Noms **codés en dur** par type (`gAudioPickupString`, `PickupSubSystem.cpp:1608-1636`) : charge et tir, impact, projectile. **Aucune pour SuperShield, Fan ni Stopwatch.** Définitions : `audioentities.bin`, groupe `Perks` (18 entités) | CONFIRMÉ CODE (source + données) |
| Actions | `PickupFire`, `PickupBackwardsFire`, `PickupDoubleFire`, `PickupHitCar`, `PickupHitShield`, `PickupSplashHitCar`, `PickupHitWorld`, `PickupHitProjectile`, `PickupProjectileActive`, `PickupEnded`… | CONFIRMÉ CODE (source) |
| Paramètres | `PickupLevel`, **`IsFocusCar`** (son « première personne » ou « extérieur »), `ObjectPosition`, auditeur = la caméra, `AbilitySlot1-3` | CONFIRMÉ CODE (source) |
| Mixage | graphes `pickups.baf` / `.dat` ; étouffement de la musique par `finalsubmix.dat` et `finalperksubmix.dat` | CONFIRMÉ CODE (données), graphes **non décodés** |
| Spatialisation | distance (`DistanceScale`) ; occlusion par un rayon (≤ 250 m) ; mises à jour coupées au-delà de 500 m ; **4 projectiles audibles au plus** | CONFIRMÉ CODE (source) |
| Réseau | aucun son transmis : chaque machine rejoue les événements | CONFIRMÉ CODE (source) |
| Pause, volumes | passent par le moteur audio du jeu, donc suivent la pause et les volumes du jeu | HYPOTHÈSE forte (moteur commun) |
| Pickups au sol | entité `PickupPosition` (`Pickups`) | CONFIRMÉ CODE (source) |
| Ajouter un son | **sans nouvelle entité, il faut jouer hors moteur** (mixeur `waveOut` du Railgun) ; nouvelle entité = KSLF connu, mais banques de sons et rustine `gAudioPickupString` nécessaires ; écrivain de `.baf` **inexistant** | CONFIRMÉ CODE / HYPOTHÈSE |

---

## 5. Effets visuels et caméras

- **Emplacements d'effets par niveau :** `PickedUp`, `Charging`, `Fired`, `Projectile`, `HitVehicle`, `HitEnvironment`, `Shielded`, `Explode`, `Mine`, `Dome`, plus les mods. CONFIRMÉ CODE (données).
- **Chaque entrée** a un lieu (`GroundIcon`, `ActingCar`, `TargetCar`, `WorldPosition`…) et **4 rôles** :
  - `Local` : la voiture concernée et sa caméra ;
  - `External` : vu par les autres ;
  - `Internal` : vue intérieure ;
  - `Global` : tout le monde.
- **Composants :**
  - `AnimatedMeshSpecialFX` (modèle + `.cycle`, qui porte la couleur) ;
  - `ParticleSpecialFX` (`dynamiceffects.bin`) ;
  - `LightSpecialFX` / `SpotLight` ;
  - `FlareSpecialFX` ;
  - `PostSpecialFX` (effet d'écran) ;
  - `Camera*` (secousse, zoom) ;
  - `RumbleSpecialFX` (vibration).

  CONFIRMÉ CODE.
- **Charge :** `PickupFiringDelayFX` pour le joueur, `PickupAIFiringDelayFX` pour une IA. CONFIRMÉ CODE (données).
- **Rétroviseur** (`Mirror.cpp:66-67`) : `DisableRenderNode(DynamicLight)` **et** `DisableRenderNode(DynamicEffectRenderer)`.
  - Ni lumières ni particules, **pour tous les bonus** ; seuls les **maillages** sont visibles (aucun `ExcludeFromMirror` dans les données).
  - Distance de rendu : 500 m.
  - CONFIRMÉ CODE (source + données).
- **Patch 0x4294C5** (`mirror_particles`) : ne rétablit **que** les particules. Les lumières restent coupées par une autre instruction, [HYPOTHÈSE] `and [eax+0x6F8]`, non patchée.
- **Caméras :** `Local` / `Internal` = la caméra de la voiture concernée. La secousse du tireur seul est **CONFIRMÉ EN JEU** (Railgun v5).

---

## 6. IA

- **Deux systèmes, un seul actif :**
  - `C_VehicleComponent_Pickups_AI` est éteint (`return;`), et les données `AIPickupController` sont **mortes** ;
  - le système actif est **AIR** (`src/AI/Perks/`) : `cPerkSystem`, `cPerkLogic` (aller chercher un bonus), `cPerkSkillUsage` (choisir et tirer), et un évaluateur par bonus (`cPerkBolt`… `cPerkRepair`).

  CONFIRMÉ CODE (source).
- **Ramasser :**
  - chaque `PickupPosition` est envoyée à l'IA, qui la projette sur ses tracés `.aid` ;
  - toutes les 0,5 s, elle braque vers un bonus devant elle (moins de 25 nœuds, hauteur de −0,5 à +2 m) si sa réserve a moins de 3 bonus ;
  - un emplacement ajouté est donc vu **sans code**.

  CONFIRMÉ CODE (source).
- **Choisir et tirer :**
  - profil `air.bin` (`AIPerkSkillz` : Offensive, Defensive, Avoidance par bonus ; `AIPerkPrefs`) ;
  - le meilleur bonus est tiré par `C_VehicleFirePickupMsg`, **comme un joueur** ;
  - délai entre deux tirs selon `Offensive` ; Bolt par 3, puis 4 s ;
  - `Perks.AI.MustBeInRangeOfHuman`.
- **Limite :** l'IA ne connaît que les **types 0 à 7** (`m_IhavePerks[8]`, `switch`). Un SuperShield (10) ne serait jamais utilisé : c'est pour cela que l'IA reçoit un Bolt « armé ». CONFIRMÉ CODE + EN JEU.
- **Hook déjà posé :** ramassage d'une IA **0x47CC60** (`GetNumShotsAwarded` dans la réception de `PickupPickedUp`, 0x47CC46). CONFIRMÉ CODE (exe).

---

## 7. Réseau

- **Pair à pair, par événements :** `PickupFired` (type et sous-type sur 4 + 4 bits, délai ×100 sur 1 octet, donc 2,55 s au plus), `PickupPostDelay`, `PickupKilled`, `HitByPickup`, `JudgedPowerupHit`, `ShieldedPickup`, `RegisterShocksWithHost`, `SetPowerupType`. CONFIRMÉ CODE (source).
- **Chaque machine simule le projectile** elle-même. Effets et sons sont locaux.
- **Qui décide d'un coup :**
  - la victime par défaut ;
  - le **tireur** pour le Bolt, la Barge et la Mine lancée ;
  - l'**hôte** pour les dômes de Shock et le tirage des positions fixes.
- **Paramètres d'une course perso :** l'hôte les envoie (`m_Pickups` U16, 8 bits utilisés, **8 libres** ; `m_RandomPickups` ; `m_PickupsRespawnMode`).
- **Option ajoutée par plugin :** elle **ne part pas** aux clients (le `lan_on` du Railgun reste local).
- **Pour qu'un bonus personnalisé fonctionne en réseau,** il faut la même DLL et les mêmes données chez tous, des types et sous-types inférieurs à 16, et un délai ≤ 2,55 s.

---

## 8. Génération et ramassage des pickups

Vérifié pour STAB-05 dans `src/GameLogic/ActorStudioActors/PickupPositionActor.cpp` (CONFIRMÉ CODE source ; adresses exe connues entre crochets).

### 8.1 Type d'un emplacement (l. 140-175)

- Si l'emplacement a un **`PickupType` fixe** (`m_pPickupType`) et que `mOverrideNonRandomPickups` est faux, il **garde ce type** (sauf si l'épreuve le met à 0, auquel cas il devient « aucun »).
- `mEnabled` = `mpLevelState->mPickupsEnabled`.

### 8.2 Tirage `SetRandomPickupType` (l. 1047-1203) [0xB5B492]

- **Sortie immédiate** si le type est fixe (`mFixedType`), sans `mPerksRespawnRandomType` et sans forçage (l. 1051).
- **Tirage seulement si** : l'emplacement n'a **pas** de type fixe, **ou** `mOverrideNonRandomPickups`, **ou** `ConstantShuffle`, `shuffleOnPickedUp`, `mPerksRespawnRandomType` (bonus aléatoires) ou forçage (l. 1065-1067).
- **Pour chaque type de `pickups.bin`** dont `mDoNotRandomise` est faux :
  - **exclus en dur** : Stopwatch, **SuperShield** [cmp 0xA en **0xB5B497**, hooké par le Railgun] et Fan ;
  - plus les types désactivés par débogage ;
  - en `ConstantShuffle` : test `ShuffleFlags & (1 << type)` [**0xB5B4B8**, relais **0xB5B4AF** hooké] ; sinon `ExcludedPickupTypes`.
- **Poids d'un type :**

  > `fProb` = 1 × modificateur de place × **probabilité de `mPickupProbabilities` si le type y figure**
  >
  > `poids` = (bonus vivants − vivants de ce type) × `fProb` + 1

  Un type **absent** de `mPickupProbabilities` garde donc `fProb` = 1 (l. 1143-1150).

### 8.3 Contenu de `mPickupProbabilities`

| Mode | Contenu | Source |
|---|---|---|
| **Course perso** | les **8 bonus d'origine** : `BaseProbability` s'il est coché, sinon 0 ; plus `FAN` 0. **Pas d'entrée pour le SuperShield**, donc le Railgun garde `fProb` = 1, soit un poids comparable à un bonus d'origine de `BaseProbability` 1 | `CustomRace.cpp:103-118`, `GameModeMultiPlayer.cpp:97` |
| **Carrière** | `AmaxEvent.pickupProbabilities` (« NOT USED AT THE MOMENT », d'après le commentaire de la source) | `LevelState.cpp:620-631` |

### 8.4 `BaseProbability` d'origine (données)

| Bonus | `BaseProbability` |
|---|---|
| Barge, Bolt, Mine, Shunt | 1 |
| Nitro, Réparation, Bouclier | 0,5 |
| Shock | 0,2 |
| SuperShield, Stopwatch, Fan | 0 |

`DoNotRandomise` vaut vrai seulement pour le Fan. CONFIRMÉ CODE (données, `POWERUPS_DONNEES.md`).

### 8.5 Bonus aléatoires et mise en place

- **Bonus aléatoires :** `GenerateNextPickupType` (l. 975) tire le type suivant au ramassage, s'il est local à l'hôte ou au véhicule, et l'envoie (`SetPowerupType`).
- **Mise en place multijoueur :** `SetRandomPickupTypeMpSetup` (l. 1000) tire tout si `mPerksRespawnRandomType`. Sinon, il utilise les **rangées** (`PickupPositionRow`), puis retire au sort les types de probabilité 0.

### 8.6 Ramassage

- Rayon de 2 m, une fois par tour et par voiture, pause de 1 s.
- **Chaque machine ne donne le bonus qu'à ses propres voitures.**
- Réserve pleine : le bonus est refusé.

CONFIRMÉ CODE (source).

---

## 9. Collisions et interactions

**Règles générales :**
- **Projectile contre projectile ou Mine :** dégâts croisés selon santé et dégâts (`PickupProjectileBase.cpp:503-560`) : Bolt 50 / 50, Shunt 100 / 100, Mine 100 / 100, Mini 25 / 50. CONFIRMÉ CODE + EN JEU (T3, T5).
- **Dégâts :** toujours `DamageInflicted` du **niveau Normal** (`VLC_Damage::GetDamageInflicted`), sauf Mini et Decoy. Coup mineur de Shunt ou de Shock : ÷ 2.
- **Réactions :** animations scriptées (`FakeVehiclePhysicsState`), pas de vraie physique.
- **Bouclier :** bloque tout sauf le Nitro arrière. La Shock le casse (100 contre 50). CONFIRMÉ CODE + EN JEU (T1, T2, T4).
- **Décor :** trois chemins vivants (rayon des projectiles, Barge 0xBE6970, Shock 0xBE75D0), qui le poussent sans le casser (`PerkForceEffects` `DamageScale` 0). CONFIRMÉ CODE + données (`POWERUP_ENVIRONMENT_INTERACTIONS.md`).
- **Murs** (`PickupProjectileBase` 0xBE6200) : une surface est un mur si `|n·haut| < 0,5`. Rebond seulement à angle rasant. Test de mur appelé en **0xBE654B** (hooké par le Railgun).

**Bonus par bonus :** voir `POWERUP_BEHAVIOUR_STUDY.md` §8 et la matrice.

---

## 10. Fonctions natives et hooks

Adresses confirmées dans l'exe. Celles **hookées par le Railgun** sont en **gras**.

| Adresse | Fonction | Utilisé par |
|---|---|---|
| 0xB5B492 | `PickupPositionActor::SetRandomPickupType` | **0xB5B497** (exclusion du type 10), **0xB5B4AF** (filtre `ShuffleTypes`) |
| 0xB52D40 | `GenerateNextPickupType` | **0xB52D5C, 0xB52D85** (type suivant en mode Railgun seul) |
| 0xB5B048 (zone) | `SetRandomPickupTypeMpSetup` | **0xB5B048** (initialisation des emplacements en mode Railgun seul) |
| 0x47CC46 / 0x47CC60 | réception `PickupPickedUp` / `GetNumShotsAwarded` | **0x47CC60** (IA → Bolt armé) |
| 0x4699F0 | `GetNumShotsAwarded` | — (appelé par le thunk) |
| 0xBAAD50 / 0xBAB5D8 / 0xBAB614 | `CreatePickup`, tables type / sous-type Bolt | **0xBAB600** (case 10), **0xBAB5E4** (case Bolt) |
| 0xBEE5D0 | constructeur `C_PickupBlindfireProjectile` | **0xBAAF9F, 0xBAB083, 0xBEED50** (ses 3 appels) |
| 0xEE1578 / 0xEE15D8 | vtables du Bolt avant / arrière | **0xEE15C0, 0xEE1620** (`Trigger` 0xBEC540), **0xEE1580** (`PostDelayInitialise` 0xBEE6C0) |
| 0xBA6AC0 | `KillPickup` | **0xBECB2A** (pas de destruction au premier coup) |
| 0xBE4D10 | test de mur | **0xBE654B** |
| 0xBA8CC0 | `C_PickupBase::GetDamageToApply` | **0xBA8CC0** (écrasement des orbes, Mines et Shunts) |
| 0xBA8D00 / 0x474170 | `GetRLSubTypeLevel` (base / VLC) | **0xBA8D00, 0x474170** (effets propres) |
| 0x535770 | `SendMessageToSubsystem` (audio) | **0x535770** (sons d'orbe filtrés) |
| 0x4294C5 | rétroviseur (`DynamicEffectRenderer`) | **0x4294C5**, optionnel, désactivé |
| 0xBA9D00 | `C_PickupsManager::Delete` | **0xBA9D00** (Multi-Manager, commun) |
| 0xBAB870 / 0xB915D0 | `C_PickupBase::RegisterHit` / acteur logique | lu, non hooké |
| 0xBE4E90 | constructeur `C_PickupShield` | lu (champs du bouclier) |
| 0xBE9230 / 0xEE0D58 / 0xBE8360 / 0xBE6FB0 / 0xBE6970 | Barge : constructeur, vtable, `Update`, ellipse, décor | **libres** |
| 0xC55320 | `GetPerkInfo` (HUD) | **libre**, point d'accroche recommandé |
| 0xC59293 / 0xC57F89 | case de réserve (`mPickupGroupId` +0x10) / icône au-dessus d'un adversaire | **libres** |
| 0x44DB20 | ciblage du Shunt | lu |

---

## 11. Comparaison avec le Railgun

| Domaine | Bonus d'origine | Railgun | Cause | Mécanisme natif possible |
|---|---|---|---|---|
| Identité | type 0-7 | type 10 (SuperShield) | **remplacement** (dernier type libre) | — |
| Apparition | tirage pondéré, sur les emplacements sans type fixe | idem, mais **seulement là où le tirage a lieu** | §8 : les emplacements à type fixe ne tirent jamais | `mOverrideNonRandomPickups`, données `actorpack` (types fixes), `PickupPositionRow` — **CORROBORÉ** comme cause de l'absence en SOLO |
| Poids | `BaseProbability` × probabilité de la partie | `fProb` = 1 en course perso (absent de la liste), puis filtre DLL 35 % ou 100 % | voulu ou personnalisé | insérer une entrée type 10 dans `mPickupProbabilities` (données ou DLL) |
| HUD : icône | case propre | étoile 104 du SuperShield | remplacement | redessiner la case 104 **ou** `texture_index` 105-109 (planche à 10 cases validée) **ou** enveloppe de `GetPerkInfo` |
| HUD : couleur | `ui.bin` | rose : le titane a été **perdu** quand `ui.bin` a été écrasé le 28 nov. | régression de données | `ui.bin` (données) |
| Nom | MAJUSCULES | `RAILGUN` | **conforme** à la convention | rien ; le lecteur de `loc_id_name` est inconnu |
| IA | évaluateur par type | Bolt « armé » | limite types 0-7 | aucun natif léger ; `ai_perks` montre le Bolt |
| Son | entité audio, sous-système 9, `IsFocusCar`, moteur du jeu | mixeur `waveOut` hors moteur ; tir d'IA muet (condition « humain ») | **pas d'entité pour le SuperShield** | réutiliser une entité **Blindfire** existante (les messages sont déjà là, le Railgun les filtre) — HYPOTHÈSE, voir §12 |
| Visuels | `SpecialFX` du niveau | niveau propre accroché au SuperShield (Modified / ReversedModified) | personnalisé, natif | données (fait) ; faisceau = **maillage** pour le rétroviseur |
| Rétroviseur | maillage seul | orbe seule (pas de faisceau) | règle du moteur | maillage de faisceau |
| Réseau | événements natifs | décidé par le tireur (Bolt) ; les autres machines voient un Bolt si elles n'ont pas la DLL | personnalisé | même DLL partout ; bit libre de `m_Pickups` pour l'option |

---

## 12. Points d'extension du Multi-Manager

**Déjà en place (CONFIRMÉ EN JEU) :**
- crochet `Delete` commun ;
- registre de 128 instances ;
- installation transactionnelle ;
- DLL résidente.

**À mutualiser avant un 2e module** (recommandation, pas implémenté) :

1. **Aiguilleur `CreatePickup`** : une seule réécriture de la table 0xBAB5D8 (type) et des tables de sous-types (0xBAB614 pour le Bolt). Chaque module **déclare** son couple (type, sous-type), au lieu de patcher.
2. **Aiguilleur de la famille Bolt** : un seul jeu de crochets (constructeur, `Trigger`, `KillPickup`, mur, dégâts, niveau d'effets), qui interroge le registre (`custom_id`) puis appelle le module concerné. Aujourd'hui, ces crochets sont **propres au Railgun**.
3. **Aiguilleur de la famille Barge** (vtable 0xEE0D58), sur le même principe. Aucun conflit actuel.
4. **Tirage commun** (0xB5B497 / 0xB5B4AF / `GenerateNextPickupType`) : poids et filtres par module.
5. **Ramassage IA commun** (0x47CC60) : correspondance « type de réserve IA → module ».
6. **Filtre audio commun** (0x535770) et **mixeur commun** (une seule sortie `waveOut` pour tous les modules), **ou** réutilisation des entités natives du type parent.
7. **HUD commun** : enveloppe de `GetPerkInfo` 0xC55320, qui rend un bloc de 0x48 o par module ou sous-type. La réserve est connue par 0xC59293 (`mPickupGroupId`).
8. **Identité en réserve** : `ReserveRegistry` (code présent, **jamais appelé**). Clé (véhicule, `mPickupGroupId`) ; le type 10 ne transmet pas son `groupId` à la création.

---

## 13. Préparation des futurs power-ups (cartographie, pas de conception)

| Futur bonus | Bonus d'origine le plus proche | Mécanismes natifs réutilisables | Hooks probables | Conflits avec l'existant | Besoins particuliers |
|---|---|---|---|---|---|
| **Onde de choc** | **Barge** | ellipse (rayons +0x14C / +0x150), destruction des projectiles, poussée du décor, réaction `ROLL` / `JINK`, décidé par le tireur | constructeur 0xBE9230 ou `Update` 0xBE8360 ; identité par sous-type | aucun (sauf `Delete`, commun) | HUD : icône ; son : entité Barge ; IA : Barge armée |
| **Nuke** | Barge (zone) + effets d'explosion (`LargeExplosion` `PerkForceEffects`, 300 N, 20 m) + `PostSpecialFX` | rayon, forces, effets d'écran | idem Barge, plus rayon et dégâts | famille Barge partagée avec l'onde de choc → **aiguilleur requis** | équilibrage, effets globaux, réseau (tireur) |
| **Cruise Control** | **Nitro** / **SuperShield** (poussées, `NitroOnStartup` vise 50 mph, `SteeringBoost`) ; `FakeSpeed` de la Shock | courbe `BalancingGraph`, effet direct sur soi | effet direct (`RegisterHitByPickup` sur soi) | si basé sur le type 10 : **conflit avec le Railgun** | aucun projectile ; local |
| **Poison** | **Shock** (freinage forcé) + effet `TargetCar` long + `DisableWhenHitBy` | réaction, blocage des bonus, effet qui suit la voiture | dégâts dans le temps = minuterie de la DLL (**pas de natif connu**) | aucun | réseau : décidé par la victime ou le tireur à choisir |
| **Missile à cible noire** | **Shunt** (guidage, `.aid`, ECM) | ciblage 0x44DB20, alerte ECM | choix de cible (règle « noire » : **INCONNU**, à préciser) | aucun, mais les variables du Shunt sont codées en dur | — |
| **Mortar Mines** | **Mine Reversed** (lancée) + **Mastermine** (5 Mini) | `PickupPostDelay`, plafonds 30 / 50 | sous-type de la Mine | aucun | IA : `Avoidance` des Mines |
| **Icewall** | **Mine** DoubleTap / Mastermine en ligne (prototype Blur 2 `PickupIcewall.cpp`) | corps de collision posé, durée de vie | sous-type de la Mine | aucun | pas d'obstacle **solide** natif (la Mine déclenche un coup) ; modèle 3D |
| **Shurikens rebondissants** | **Bolt** (projectile) + `ReboundAngle` (rebond rasant) + fusil à plombs (éventail) | `PickupProjectileBase` | test de mur **0xBE654B**, **déjà hooké** par le Railgun | **conflit direct** → aiguilleur Bolt obligatoire | 3 projectiles, sons d'impact multiples |
| **Jammer** | état **Scrambler** (`m_ScramblerActive` cache le HUD), ECM, `DisableWhenHitBy` | masquage du HUD et blocage des bonus | message à la victime (**INCONNU**) | aucun | réseau : à déterminer |

**Règle commune :** les familles **Bolt** (Railgun, Shurikens) et **Barge** (Onde de choc, Nuke) doivent passer chacune par **un** aiguilleur. Aucun module ne doit repatcher seul ces sites.

---

## 14. Limites et inconnues

- **Lecteurs de `loc_id_name` et `past_loc_id_name`** : INCONNU. Le HUD affiche-t-il seulement un nom de bonus ?
- **Graphes audio** `.baf` / `.dat` : non décodés. Le son propre à chaque bonus et la gestion de la pause dans le moteur ne sont pas lus.
- **Instruction qui coupe les lumières du rétroviseur** : HYPOTHÈSE (près de 0x4294C5).
- **Types fixes des listes d'emplacements « solo »** : CORROBORÉ par le code, non mesuré dans les `actorpack`.
- **Réserve après un wreck**, valeur de `Barge.AngleRange`, points de vie des classes : INCONNU (`POWERUPS.md` §3.3).
- **Contexte du test « LAN » du 30 nov.** (un PC ou plusieurs) : INCONNU.
- **Fréquence de référence** (30 ou 60 i/s) : contradictoire (`POWERUP_BEHAVIOUR_STUDY.md` C6).

---

## 15. Documents historiques (tous conservés, non modifiés)

| Document | Date | Périmètre | Statut |
|---|---|---|---|
| `docs/POWERUPS.md` (64 Ko) | 17 nov., retouché le 19 | référence complète des 11 types, fichiers, chaîne, audio, effets, HUD, IA, emplacements, LAN, réseau, création | **valide** ; §14 tableau du Railgun : couleur titane **périmée** |
| `docs/POWERUPS_DONNEES.md` | 17 nov. | valeurs brutes (généré) | valide (données d'origine) |
| `docs/POWERUPS_HUD.md` | 17 nov. | planches, index, `GetPerkInfo`, extension du HUD | valide |
| `docs/ESSAI_HUD_SHIELD104*.md`, `ESSAI_HUD_SHIELD_PICKUP.md`, `ESSAI_HUD_SUPPORT_ATLAS.md` | 17 nov. | essais HUD | valides (copies `Blur_test_hud*`) |
| `docs/POWERUP_BEHAVIOUR_STUDY.md` v3 | 17-19 nov. | interactions, mods, réserve, contradictions | valide |
| `docs/POWERUP_ENVIRONMENT_INTERACTIONS.md` | 18-19 nov. | bonus et décor | valide |
| `docs/POWERUP_EXTENSION_ARCHITECTURE.md` | 18-19 nov. | audit v7, possibilités d'extension | valide pour le moteur ; « 17 sites » périmé |
| `docs/POWERUP_MULTI_MANAGER_DESIGN.md`, `POWERUP_RAILGUN_REFACTOR_PLAN.md` | 19 nov., **non versionnés** | conception du Multi-Manager | plusieurs affirmations « CONFIRMÉ — CODE » **non implémentées** (RECOVERY-01) |
| `docs/SONS_INUTILISES.md` | — | sons jamais utilisés | non revu |
| `docs/CONNAISSANCES.md` (sections Railgun v2 à v8, bonus) | — | journal des découvertes | valide |
| `rapports_powerups\*` (RECOVERY-01, STAB-02, STAB-03, STAB-04) | 30 nov. | audits | valides |
