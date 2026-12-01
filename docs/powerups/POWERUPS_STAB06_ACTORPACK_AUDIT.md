# POWERUPS-STAB-06 — Audit des actorpacks et de la génération des pickups

- **Date** : 2026-11-30.
- **Mode** : lecture seule. Aucun actorpack, code, configuration ni document STAB-05 n'a été modifié ; rien compilé, installé ou lancé ; aucun commit.
- **Seul script utilisé** : `stab06_lists.py`, qui lit les exports JSON existants (`blur_extracted\xt_json`). Il est rangé dans le scratchpad : `C:\Users\sanqu\AppData\Local\Temp\claude\49938f2b6223e363\3a526648-39a7-4a01-94d9-c46a6172485d\scratchpad\stab06_lists.py`.
- **Niveaux de preuve** :
  - **DONNÉES** : mesuré dans les fichiers du jeu ;
  - **CODE** : source privée (juin 2010), recoupée dans l'exe quand c'est indiqué ;
  - **JEU** : observé ;
  - **HYPOTHÈSE**.

## 0. Réponse courte

1. **Tous les emplacements de bonus de Blur ont un type fixe** : 1 647 sur 1 647 dans les listes solo, 1 654 sur 1 654 dans les listes multi, sur les 34 routes. Il n'y a **aucun** emplacement aléatoire et **aucun** `ConstantShuffle`. (DONNÉES)
2. **En solo (carrière)**, le jeu ne tire **jamais** le type d'un emplacement à type fixe. Le Railgun ne peut donc **pas** apparaître sur les cartes d'origine, quel que soit `lan_on`. (CODE + DONNÉES)
3. **En course perso (mode multijoueur, LAN compris)**, le jeu passe par `ForceRandomisePickups` puis `SetRandomPickupTypeMpSetup`, qui **retire au sort de force** :
   - **tous** les emplacements, si les bonus aléatoires sont activés ;
   - **seulement les emplacements d'un type décoché** (probabilité 0) sinon.

   C'est **ce retirage forcé** qui fait apparaître le Railgun. (CODE)
4. **Conséquence non encore observée** : en course perso **avec les 8 bonus cochés et les bonus aléatoires désactivés**, aucun emplacement n'est retiré au sort, donc **aucun Railgun**, même avec l'option On. (CODE, HYPOTHÈSE à tester)
5. **`mOverrideNonRandomPickups`** est une option native **morte** : initialisée à `false` et **jamais mise à vrai** nulle part dans la source. (CODE)

---

## 1. Inventaire des actorpacks

| Élément | Valeur | Preuve |
|---|---|---|
| Actorpacks d'origine | `blur_extracted\gamedata\gamedata\levels\<ville>\actorpack.xt` (20 villes ou niveaux, dont `global`, `showroom`, `graphical`, `quickexport`, `vehicletestscene`) | DONNÉES |
| Exports JSON (utilisés ici) | `blur_extracted\xt_json\<ville>.actorpack.json` + `amax.json` (`Route`) | DONNÉES |
| Structure | `LevelActorList` → `LevelActors[]`. Un `PickupPosition` a les champs `Name`, `PickupType` (référence ou nul), `ExcludedPickupTypes`, `PickupActiveLevel`, `RotateGraphic`, `ActivationTimer`, `ActivationLap`, `RespawnTimerOverride`, `ConstantShuffle`, `ShuffleTypes`, `RowType`, `RowId`, `WorldMatrix` | DONNÉES (`usa_amboy`) |
| Choix solo / multi | chaque `Route` (`amax.json`) désigne ses listes : **`ActorLists` = solo**, **`MultiplayerActorLists` = multi** ; la course perso utilise la multi | DONNÉES + `reverse_web.py` ; CONNAISSANCES (Confirmé 2026-10-26) |
| Copies modifiées (hors origine) | `blur_extracted\backup_before_groundfix7\…`, `etape0_*`, Map Builder `flat_earth`, Blur 2 (`b2_*`, Marina avec 8 emplacements **SuperShield fixes** posés par `b2pickups.py`) | DONNÉES ; **ne pas confondre avec l'origine** |

## 2. Cartographie des emplacements (34 routes d'origine)

Totaux : DONNÉES (`stab06_lists.py`).

| | Solo (`ActorLists`) | Multi (`MultiplayerActorLists`) |
|---|---|---|
| Emplacements | 1 647 | 1 654 |
| **À type fixe** | **1 647 (100 %)** | **1 654 (100 %)** |
| Sans type (aléatoires) | 0 | 0 |
| `ConstantShuffle` | 0 | 0 |
| `ExcludedPickupTypes` non vide | 0 | 0 |
| Avec `RowType` (rangée) | 0 | **640** (≈ 39 %) |

**Types fixes rencontrés :**

| Bonus | Solo | Multi |
|---|---|---|
| Bolt | 387 | 389 |
| Shunt | 286 | 288 |
| Barge | 240 | 237 |
| Mine | 194 | 197 |
| Réparation | 153 | 157 |
| Nitro | 146 | 153 |
| Bouclier | 139 | 140 |
| Shock | 94 | 93 |
| Fan | 8 | — |
| **SuperShield** | **0** | **0** |

**Exemples par route** (liste complète dans la sortie du script) :

| Route | Solo | Multi | Rangées (multi) |
|---|---|---|---|
| `JPN_MHaruna_1` | 109 fixes | 109 fixes | 43 |
| `USA_Amboy_1` | 52 fixes | 52 fixes | 21 |
| `USA_LA_Downtown_6` | 33 fixes | **91** fixes | 9 |
| `USA_Amboy_Bowl` | 28 fixes | — | — |
| `SPA_Barcelona_Bowl_Multiplayer` | 25 fixes | 25 fixes | 0 |

Les listes solo et multi sont **différentes** (nombre, rangées), et propres à chaque route.

## 3. Analyse du tirage (chemin complet)

Source : `src/GameLogic/ActorStudioActors/PickupPositionActor.cpp`, `Layers/RaceLogicLayer.cpp`, `RaceModes/RaceModeMultiplayer.cpp`, `PlayMode/CustomRace.cpp`, `Structures/LevelState.cpp`. Les adresses de l'exe viennent de `CONNAISSANCES.md` (Confirmé) et des audits précédents.

```mermaid
flowchart TD
  A[actorpack : PickupPosition<br/>PickupType FIXE, RowType éventuel] --> B[Création de l'acteur<br/>PickupPositionActor l.140-175]
  B --> C{mOverrideNonRandomPickups ?<br/>jamais vrai}
  C -- non --> D[mPickupType = type fixe<br/>sauf probabilité 0 d'une épreuve → NONE]
  D --> E{Mode de course}
  E -- "solo / carrière<br/>(pas de RaceModeMultiplayer)" --> F[Aucun retirage.<br/>Au ramassage : canShuffle = mPerksRespawnRandomType = faux<br/>→ SetRandomPickupType ne tire pas]
  F --> G[Toujours le type fixe<br/>→ JAMAIS de Railgun]
  E -- "multijoueur : course perso, LAN, en ligne" --> H[RaceModeMultiplayer l.421<br/>ForceRandomisePickups seed]
  H --> I[SetRandomPickupTypeMpSetup l.1000<br/>zone 0xB5B048 hookée par la DLL]
  I -- "bonus aléatoires ON" --> J[SetRandomPickupType force sur TOUS<br/>+ à chaque ramassage GenerateNextPickupType]
  I -- "bonus aléatoires OFF" --> K[type de la rangée RowType<br/>puis retirage forcé SEULEMENT<br/>si son type a une probabilité 0]
  J --> L[SetRandomPickupType 0xB5B492<br/>exclusion du type 10 en 0xB5B497 → DLL<br/>poids : fProb = 1 car absent de mPickupProbabilities]
  K --> L
  L --> M{spawn_roll DLL<br/>lan_on 0 / 1 = 35 % / 2-3 = oui}
  M -- oui --> N[type 10 dans le sac<br/>tirage au sort]
  M -- non --> O[type 10 ignoré]
  N --> P[ramassage → réserve type 10 → tir<br/>CreatePickup 0xBAAD50 → table 0xBAB5D8 entrée 10 → DLL → Bolt Railgun]
```

### 3.1 Les étapes, une par une

1. **Données.** L'actorpack se charge et la route choisit `ActorLists` en solo, `MultiplayerActorLists` en multi. (DONNÉES)
2. **Création de l'emplacement** (l. 140-175).
   - Le type fixe `m_pPickupType` est gardé, sauf si `mOverrideNonRandomPickups` est vrai **et** que `m_AllowRandomPickupOverride` l'est aussi. Ce dernier vaut vrai par défaut, et faux seulement pour les bonus lâchés sur la piste (`RaceLogicLayer.cpp:1237`, `:1281`).
   - Une probabilité d'épreuve à 0 met le type à NONE (l. 161-173).

   (CODE)
3. **Mode multijoueur uniquement :** `C_RaceModeMultiplayer` (et ses dérivés Racing, Points, Elimination, Destruction) appelle `ForceRandomisePickups(m_RandomSeed)` → `SetRandomPickupTypeMpSetup` sur chaque emplacement (`RaceModeMultiplayer.cpp:421`, `RaceLogicLayer.cpp:1153-1169`). (CODE)
   - **Bonus aléatoires** (`mPerksRespawnRandomType`) : `SetRandomPickupType(false, true)` puis `(true, true)`, c'est-à-dire un tirage forcé du type courant et du suivant.
   - **Sinon** : type donné par la rangée (`RowType`) s'il y en a une, puis tirage forcé **seulement si** le type a une probabilité 0 dans `mPickupProbabilities` (bonus décoché) (l. 1029-1035).
4. **Tirage** (`SetRandomPickupType`, l. 1047-1203) [0xB5B492].
   - **Sortie immédiate** si `mFixedType` (fixé par une rangée), sans bonus aléatoires et sans forçage.
   - **Tirage seulement si** : pas de type fixe, ou forçage, ou `canShuffle` = `ConstantShuffle` ‖ `shuffleOnPickedUp` ‖ `mPerksRespawnRandomType`.
   - `shuffleOnPickedUp` = `!gDebugFixRandomPerks` ‖ `mPerksRespawnRandomType`, et **`gDebugFixRandomPerks` vaut vrai par défaut** (l. 74, chaîne `Perks.PickupActor.FixRandomPerks_NonPersist` présente dans l'exe).

     → **`canShuffle` = bonus aléatoires.** (CODE + exe)
5. **Patch du Railgun** (DLL).
   - 0xB5B497 lève l'exclusion du type 10 selon `spawn_roll` (`lan_on`) ; 0xB5B4AF ne joue qu'en `ConstantShuffle` (jamais dans les données d'origine).
   - En mode Railgun seul, `GenerateNextPickupType` (0xB52D5C / 0xB52D85) et l'initialisation (0xB5B048) forcent le type 10.

   (CODE du module)
6. **Création effective** : ramassage, réserve, tir, `CreatePickup` 0xBAAD50, entrée 10 de la table 0xBAB5D8, cas Bolt avec l'indicateur « Railgun ». (exe, **JEU** : 85 tirs le 30 nov.)

## 4. Comparaison SOLO / LAN

| Question | Réponse | Preuve |
|---|---|---|
| Pourquoi le Railgun apparaît en LAN | course perso = mode multijoueur → retirage forcé (bonus aléatoires, ou emplacements d'un type décoché) → le type 10 entre au tirage | CODE + **JEU** (85 tirs, `lan_on = 2`) |
| Pourquoi pas en SOLO | carrière : aucune course multijoueur → aucun retirage ; 100 % des emplacements à type fixe ; `canShuffle` faux | CODE + DONNÉES |
| Dépend de l'actorpack ? | **oui** : si un emplacement n'avait pas de type fixe, ou s'il était fixé à SuperShield (comme sur la Marina de Blur 2), le Railgun sortirait en solo | DONNÉES (aucun dans l'origine) |
| Dépend de `lan_on` ? | seulement **une fois** le tirage atteint : 0 = jamais ; 1 = 35 % ; 2 ou 3 = toujours admis au sac. **Ne crée pas de tirage** | CODE (module) |
| Dépend de la configuration de course ? | **oui, fortement** : bonus aléatoires ON → Railgun partout ; OFF avec des bonus décochés → seulement sur les emplacements des types décochés ; OFF avec **tout coché** → **jamais** | CODE ; **dernier cas HYPOTHÈSE** à tester |
| Hôte et client, mêmes données ? | même actorpack et même graine (`m_RandomSeed`) ; la configuration de course part de l'hôte. Le type tiré est envoyé par la machine qui tire (`SetPowerupType`). **`lan_on` n'est pas transmis** : un client sans la Lua admet le type 10 à 35 % s'il tire lui-même | CODE ; jamais testé à plusieurs machines |
| Bonus d'origine préservés ? | **oui** : le patch n'ajoute qu'un candidat. Sur les emplacements retirés au sort, le Railgun prend une part égale à celle d'un bonus de `BaseProbability` 1 | CODE |

**Emplacement fixe ≠ probabilité nulle :**
- un **emplacement fixe** n'est jamais tiré (sauf forçage) ;
- une **probabilité nulle** retire un type du sac **et**, en multijoueur, force le retirage des emplacements de ce type.

Ce sont deux mécanismes distincts.

## 5. Analyse des probabilités

**Formule du poids** (l. 1120-1160) :

> `fProb` = modificateur de place × probabilité de `mPickupProbabilities` (si le type y figure)
>
> `poids` = (vivants − vivants de ce type) × `fProb` + 1

Si `fProb` ≤ 0, le type est exclu du sac.

**Contenu de `mPickupProbabilities` :**

| Mode | Contenu | Source |
|---|---|---|
| Course perso | 8 entrées (`BaseProbability` si coché, 0 sinon) + Fan 0. **Pas d'entrée pour le type 10** → `fProb` = 1 | `CustomRace.cpp:103-118`, `GameModeMultiPlayer.cpp:97` |
| Playlist en ligne | même principe | `Playlist.cpp:297` |
| Carrière | `AmaxEvent.pickupProbabilities` (commentaire « NOT USED AT THE MOMENT ») ; ne joue de toute façon que sur les emplacements à type NONE ou en multijoueur | `LevelState.cpp:620-631` |

**`BaseProbability` :** Barge, Bolt, Mine, Shunt 1 ; Nitro, Réparation, Bouclier 0,5 ; Shock 0,2 ; SuperShield 0 (DONNÉES). Elle **n'entre pas** dans la formule pour le type 10, car aucune entrée ne le porte.

**Poids relatif du Railgun** quand il est admis (`lan_on` ≥ 2) : comparable à un bonus de `BaseProbability` 1. Avec tous les bonus aléatoires, cela donne environ 1 / 6,7 des tirages au départ. (CODE, estimation hors effet d'équilibrage)

## 6. `mOverrideNonRandomPickups`

| Point | Constat | Preuve |
|---|---|---|
| Déclaration | `LevelState.h:324` | CODE |
| Initialisation | `false` (`LevelState.cpp:146`) | CODE |
| **Mise à vrai** | **aucune**, dans toute la source (`grep`) | CODE |
| Effet s'il était vrai | à la création : le type fixe est ignoré (l. 148) → `NONE`, puis tirage ; dans `SetRandomPickupType` : tirage forcé (l. 1057-1067) | CODE |
| Garde par emplacement | `m_AllowRandomPickupOverride` (vrai par défaut, faux pour les bonus lâchés) | CODE |
| Présence dans l'exe | pas de chaîne (c'est un simple membre). Son décalage dans `C_LevelState` **n'est pas connu** | exe : INCONNU |
| Le réutiliser | il faudrait une rustine qui écrive ce champ (décalage à trouver) **ou** qui force la branche ; la source ne prévoit **aucun** déclencheur | — |

**Conclusion :** c'est un mécanisme natif **réel mais sans déclencheur**. Il rendrait aléatoires **tous** les emplacements de **tous** les bonus, ce qui changerait profondément la carrière (distribution d'origine perdue).

**Débogage voisin :** `gDebugEnforceRandomPickups` (`Perks.PickupActor.EnforceRandomPickups_NonPersist`, présent dans l'exe) a le même effet global. Les variables `Perks.*` ne sont pas réglables sans rustine (chargeur orphelin, `POWERUPS.md` §17).

## 7. Comparaison des solutions (aucune implémentée)

| | A. Garder les emplacements fixes, n'utiliser que le tirage existant | B. Ajouter le Railgun aux probabilités natives | C. `mOverrideNonRandomPickups` ciblé | D. Génération personnalisée dans le Multi-Manager |
|---|---|---|---|---|
| Principe | état actuel : Railgun seulement là où le jeu tire déjà | entrée type 10 dans `mPickupProbabilities` (poids réglable) | rendre aléatoires les emplacements fixes | à la création ou au ramassage, remplacer **certains** emplacements par le type 10 selon une règle |
| Faisabilité | immédiate | facile **en multijoueur** ; **sans effet en carrière** (aucun tirage) | rustine du champ ou de la branche ; décalage inconnu | moyenne : point d'accroche à la création de l'emplacement ou au ramassage (`SetPickupType` / `HitPickUp`) |
| Modifications | aucune (documenter) | DLL : ajouter l'entrée après `CustomRace` / `Playlist`, ou laisser `fProb` = 1 et régler le poids dans `spawn_roll` | DLL ou données | DLL (nouveau crochet) + réglage (`railgun.txt`) |
| Carrière | **aucun Railgun** | **aucun Railgun** | Railgun **et** distribution d'origine bouleversée | Railgun possible, distribution d'origine préservée si la règle est sélective |
| Course perso | dépend des bonus aléatoires et des types décochés | poids maîtrisé | tout aléatoire | maîtrisé |
| LAN | fonctionne chez l'hôte ; client non testé | idem | le champ ne part pas en réseau : risque de désaccord si le client n'a pas la DLL | idem B ; le type est envoyé par la machine qui tire (`SetPowerupType`) **seulement en multijoueur** |
| Risques | aucun nouveau | faible ; ne règle pas le solo | **élevé** (carrière, défis de fans, emplacements de Fan) | moyen : nouveau crochet, cohérence du compteur `mLivePickups`, réapparition, réseau |
| Bonus d'origine | préservés | préservés | **perdus** (distribution) | préservés si la règle ne touche qu'une fraction |
| Validation | simple | simple (multijoueur) | lourde | moyenne : journal par emplacement remplacé + essais solo et multi |
| **Avis** | acceptable si le Railgun est un bonus « multijoueur » | complément utile de A, ne règle pas le solo | **déconseillé** | **seule voie pour le solo** sans toucher aux données |

**Variante données (hors liste)** : passer quelques emplacements fixes en SuperShield dans les actorpacks de `Blur_test` (comme Marina avec `b2pickups.py`).
- avantages : sûre et native, sans aucun crochet ;
- inconvénients : un travail par route, pour solo et multi, et les fichiers doivent être posés en clair (règle « LogicalFs ») ;
- à évaluer face à D.

## 8. Risques et régressions

- **Course perso, 8 bonus cochés, bonus aléatoires OFF :** probablement **aucun Railgun**. À tester avant de conclure à un défaut.
- **Client LAN :** `lan_on` local, donc 35 % s'il tire lui-même. Désaccord possible entre machines (non testé).
- **Solution C :** perte de la distribution de la carrière, Fan et défis compris.
- **Solution D :**
  - compteur `mLivePickups` à garder cohérent (`SetPickupType` le tient à jour, une écriture directe non) ;
  - réapparition et `GenerateNextPickupType` ;
  - rangées (`mFixedType`) ;
  - réseau (n'envoyer le type que comme le jeu).
- **Variante données :** modification d'actorpacks d'origine (copie de test uniquement), sous la règle « LogicalFs ».
- **Compteur `draws` :** il ne compte que les emplacements en `ConstantShuffle`, absents des données d'origine. **Il restera à 0** ; ce n'est pas un indicateur d'apparition.

## 9. Plan de validation (rien n'est lancé)

| # | Essai | Attendu | Ce qu'il confirme |
|---|---|---|---|
| V1 | Carrière, une épreuve avec bonus, option sans effet | **0 Railgun** ; journal : aucun « railgun destroyed » | §4 solo (CODE + DONNÉES) |
| V2 | Course perso, 8 cochés, aléatoire **OFF**, Railgun On | **0 Railgun** (prévision) | §3.3 et §8 (HYPOTHÈSE) |
| V3 | Course perso, 8 cochés, aléatoire **ON**, Railgun On | Railgun présent, proportion comparable à un bonus de poids 1 | §5 |
| V4 | Course perso, 1 bonus décoché (Shock), aléatoire OFF, Railgun On | Railgun **seulement** aux anciennes places de la Shock | §3.3 (retirage forcé) |
| V5 | Course perso, Railgun **Off** | 0 Railgun | `spawn_roll` |
| V6 | Course perso, Railgun **seul** | uniquement des Railguns | mode Seul (STAB-02) |
| V7 | V3, puis une course de carrière | carrière sans Railgun | absence de fuite d'état |
| V8 | IA : V3 avec 5 IA | des IA tirent des Railguns (Bolt armé) | IA |
| V9 | LAN, 2 machines (en dernier) : V3, V4 | ce que voit le client | réseau |

**Instrumentation utile (future, sur autorisation)** : une ligne de journal par tirage où le type 10 est candidat (emplacement, admis ou non, `lan_on`, mode de course) et par emplacement retiré au sort dans `MpSetup`. C'est ce qui manque pour transformer les prévisions V2 et V4 en preuves.

## Verdict

**Cause identifiée.**
- En solo, le Railgun ne peut pas apparaître sur les cartes d'origine : 100 % d'emplacements à type fixe, et aucun retirage hors multijoueur (DONNÉES + CODE).
- En course perso, il apparaît grâce au retirage forcé du multijoueur, qui dépend des bonus aléatoires et des types décochés (CODE + JEU).

**Mécanisme natif `mOverrideNonRandomPickups` :** sans déclencheur, et trop global : **déconseillé**.

**Deux voies sûres pour le solo :**
- **D**, une génération sélective dans le Multi-Manager ;
- la **variante données**, avec des emplacements SuperShield placés dans les actorpacks de la copie de test.

**B** reste un complément utile en multijoueur.

Aucune implémentation sans ton autorisation.
