# Matrice des bonus natifs de Blur (STAB-05)

- **Rôle** : complément de `POWERUPS_NATIVE_REFERENCE.md`.
- **Niveaux de preuve** :
  - **C** = CONFIRMÉ CODE (exe, données ou source) ;
  - **J** = CONFIRMÉ EN JEU ;
  - **Co** = CORROBORÉ ;
  - **H** = HYPOTHÈSE ;
  - **?** = INCONNU.
- **Sources** : `docs/POWERUPS.md`, `POWERUPS_DONNEES.md`, `POWERUPS_HUD.md`, `POWERUP_BEHAVIOUR_STUDY.md`, `POWERUP_ENVIRONMENT_INTERACTIONS.md`, source privée (`PickupPositionActor.cpp`, `CustomRace.cpp`).

## 1. Identité, données, tirage

| | Nitro | Shock | Shunt | Bolt | Barge | Mine | Réparation | Bouclier | *SuperShield / Railgun* |
|---|---|---|---|---|---|---|---|---|---|
| n° de type | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 10 |
| `PickupType` (#, `pickups.bin`) | 502 | 213 | 159 | 287 | 352 | 155 | 36 | 399 | 652 |
| `BaseProbability` | 0,5 | 0,2 | 1 | 1 | 1 | 1 | 0,5 | 0,5 | **0** (exclu en dur) |
| Niveaux présents | Normal, DoubleTap, Reversed | Normal, DoubleTap | Normal, DoubleTap, Reversed | Normal, Reversed, Modified, ReversedModified | Normal | Normal, DoubleTap, Reversed, Mini, Modified | Normal | Normal, DoubleTap | Normal (+ Modified / ReversedModified du Railgun) |
| Probabilité dépendant de la place | **oui** | non | non | non | non | non | non | non | non |
| Tirs par ramassage | 1 | 1 | 1 | **3** | 1 | 1 | 1 | 1 | 1 |
| Preuve | C | C | C | C | C | C | C | C | C |

## 2. HUD

| | Nitro | Shock | Shunt | Bolt | Barge | Mine | Réparation | Bouclier | Railgun |
|---|---|---|---|---|---|---|---|---|---|
| Entrée `ui.bin` | `nitrous` | `shock` | `shunt` | `blindfire1/2/3` | `barge` | `bomb` (couleurs « Flash ») | `repair` | `shield` | `superShield` |
| `texture_index` | 4 | 3 | 2 | 5 / 9 / 6 (tirs restants) | 1 | 0 | 8 | 7 | **104** (étoile) |
| Nom (`loc_id_name`, en) | MAJUSCULES (C) | idem | idem | `BOLT` / fr `ORBES` (C) | `BARGE` / fr `IMPACT` (C) | `MINE` (C) | idem | idem | `RAILGUN` (installé) |
| Compteur de réserve | case | case | case | **icône par nombre de tirs** | case | case | case | case | case |
| Animations | communes (`Unfold`, `Show`, `Pulse`, glissement à la consommation) (C) | idem | idem | idem | idem | idem | idem | idem | idem |
| Alerte reçue par la cible | flèches (C) | `WarningDistance` 15 m (C) | **ECM** 25 m (C) | `WarningDistance` 100 m (C) | ? | Mine avant : 100 m (C) | — | — | héritée du Bolt (H) |
| Humain / IA | carrousel / `ai_perks` | idem | idem | idem | idem | idem | idem | idem | IA : **icône Bolt** (C) |

## 3. Audio (moteur : sous-système 9, entités `audioentities.bin` groupe `Perks`)

| | Nitro | Shock | Shunt | Bolt | Barge | Mine | Réparation | Bouclier | Railgun |
|---|---|---|---|---|---|---|---|---|---|
| Entité « charge et tir » | `Nitrous` | `Shock` | `Shunt` | `Blindfire` | `Barge` | `Bomb` | `Repair` | `Shield` | **aucune** → mixeur `waveOut` |
| Entité « impact » | `NitrousHit` | ✓ (C) | `ShuntHit` | ✓ (C) | ✓ (C) | ✓ (C) | — | — | `railgun_hit_car` / `_wall` (DLL) |
| Entité « projectile » | — | — | `ShuntProjectile` | `BlindfireProjectile` | — | ? | — | — | `railgun_loop` / `_rear` (DLL) |
| Ramassage | entité `PickupPosition` (commune) (C) | idem | idem | idem | idem | idem | idem | idem | probablement celle de l'emplacement (H) |
| Activation, tir | `PickupFire`, `BackwardsFire` (C) | idem | idem | idem | idem | idem | idem | idem | tir **joueur seulement** (anomalie) |
| Impact voiture, bouclier | `PickupHitCar`, `PickupHitShield` (C) | `SplashHitCar` (C) | idem | idem | `SplashHitCar` (C) | idem | — | — | voiture : oui ; bouclier : **non** |
| Fin de vie | `PickupEnded` (C) | idem | idem | idem | idem | idem | idem | idem | **aucun** |
| Spatialisation, occlusion | moteur : distance, occlusion, 4 projectiles audibles au plus, `IsFocusCar` (C) | idem | idem | idem | idem | idem | idem | idem | DLL : distance + gauche / droite par rapport au joueur 1 |
| Pause, volumes du jeu | moteur (H forte) | idem | idem | idem | idem | idem | idem | idem | **hors moteur** (H : continue pendant la pause) |
| Son propre à chaque bonus | graphes `.baf` **non décodés** (?) | ? | ? | ? | ? | ? | ? | ? | WAV connus |

## 4. Visuels et vues

| | Nitro | Shock | Shunt | Bolt | Barge | Mine | Réparation | Bouclier | Railgun |
|---|---|---|---|---|---|---|---|---|---|
| Modèle du projectile ou de l'objet | — (effet sur soi) | dômes | boule (maillage) | spirale `Blind_projectile_01` | onde | Mine posée | — | bulle | spirale du Bolt + lumière |
| Faisceau | — | — | — | — | — | — | — | — | **aucun** (retiré en v3) |
| Traînée (particules) | ✓ | — | ✓ (31 points) | `RearLightTrail` | — | — | — | — | traînée lumineuse + néon |
| Lumières | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | blanches |
| Charge (`ChargingSpecialFX`, `Delay`) | — | 1 s | 0,5 s | ~0,1 s | 0,2 s | 0,2 s | 0 | 0 | 1 s avant / 0,5 s arrière |
| Effets caméra | secousse et écran (rôles Local / Internal) (C) | idem | idem | idem | idem | idem | idem | idem | idem (**J** v5) |
| **Rétroviseur** | maillages seulement : **ni lumière ni particules** (C, `Mirror.cpp:66-67`) | idem | idem | idem | idem | idem | idem | idem | orbe seulement |
| Caméra arrière (regarder derrière) | rendu normal (H) | idem | idem | idem | idem | idem | idem | idem | **non testé** |

## 5. IA (système AIR)

| | Nitro | Shock | Shunt | Bolt | Barge | Mine | Réparation | Bouclier | Railgun |
|---|---|---|---|---|---|---|---|---|---|
| Évaluateur | `cPerkNitro` | `cPerkShock` | `cPerkShunt` | `cPerkBolt` | `cPerkBarge` | `cPerkMine` | `cPerkRepair` | `cPerkShield` | **aucun** (type 10 inconnu de l'IA) |
| Obtention | emplacements projetés sur les `.aid`, réserve < 3 (C) | idem | idem | idem | idem | idem | idem | idem | reçoit un **Bolt armé** (C, J) |
| Usage | `AIPerkSkillz` (Offensive, Defensive, Avoidance) + `AIPerkPrefs` (`air.bin`) (C) | idem + esquive | bornes 40-100 m, alignement 0,8 / 0,98 (C) | par 3, puis 4 s (C) | ? | esquive (C) | ? | ? | logique du Bolt |
| Effet de charge | `PickupAIFiringDelayFX` (C) | idem | idem | idem | idem | idem | idem | idem | (celui du Bolt) |

## 6. Réseau

| | Nitro | Shock | Shunt | Bolt | Barge | Mine | Réparation | Bouclier | Railgun |
|---|---|---|---|---|---|---|---|---|---|
| Coup décidé par | victime | **hôte** (dômes) + victime | victime | **tireur** | **tireur** | victime (lancée : tireur) | local | local | tireur (c'est un Bolt) |
| Événements | `PickupFired` + simulation locale (C) | + `RegisterShocksWithHost` | idem | + `JudgedPowerupHit` | + `JudgedPowerupHit` | + `PickupPostDelay` (DoubleTap) | idem | idem | `PickupFired` d'un Bolt (H) |

## 7. Moteur

| | Nitro | Shock | Shunt | Bolt | Barge | Mine | Réparation | Bouclier | Railgun |
|---|---|---|---|---|---|---|---|---|---|
| Adresses exe connues | — | dôme 0xBE75D0 (décor) | ciblage 0x44DB20 | constructeur 0xBEE5D0, vtables 0xEE1578 / 0xEE15D8, `Trigger` 0xBEC540 | constructeur 0xBE9230, vtable 0xEE0D58, `Update` 0xBE8360, ellipse 0xBE6FB0, décor 0xBE6970 | ? | — | constructeur 0xBE4E90 | 22 sites (`POWERUPS_NATIVE_REFERENCE` §10) |
| Durée de vie | 1,3 s | 1,5 s par dôme | 40 s | 10 s | 0,4 s | 60 s | — | 6 s | 10 s (celle du Bolt) |
| Plafond simultané | — | 12 | — | — | — | 30 (Mini 50) | — | — | 128 (registre) |

## 8. Systèmes communs : qui les possède

| Système | Moteur (exe) | Ressources (données) | Scripts (Lua BZUI / AMAX) | Modules natifs (nos DLL) |
|---|---|---|---|---|
| Ramassage, réserve | ✓ | rayon, réapparition | — | — |
| Tirage des emplacements | ✓ (`SetRandomPickupType`) | `BaseProbability`, `actorpack` (types fixes, shuffle) | probabilités de course perso (via `SetupRace`) | filtre du type 10 |
| Activation, lancement | ✓ (`StartPerk`, `CreatePickup`) | `Delay` | — | aiguillage du type 10 |
| Projectiles, collisions, dégâts | ✓ | vitesse, rayon, santé, dégâts | — | Railgun (traversée, dégâts) |
| Effets visuels | rendu | **tout** (`SpecialFX`, `.cycle`, particules) | — | — |
| Sons | moteur audio | entités, `.baf`, mixage | — | mixeur `waveOut` du Railgun |
| HUD | `UIPerks2`, `GetPerkInfo` | `ui.bin`, `ui_common.bpr`, `.loc` | `HUD.lua` (alertes) | — |
| IA | AIR (types 0-7) | `air.bin`, CSV | — | Bolt armé |
| Réseau | ✓ | — | options de course perso (hôte) | rien (option locale) |
| Nettoyage | `Delete` 0xBA9D00 | — | — | registre du Multi-Manager |
