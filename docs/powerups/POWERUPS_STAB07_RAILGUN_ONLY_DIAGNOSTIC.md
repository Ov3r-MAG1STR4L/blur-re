# POWERUPS-STAB-07 — Diagnostic du mode « Railgun seul »

- **Date** : 2026-12-01.
- **Mode** : lecture seule. Aucun fichier du projet ni du jeu n'a été modifié ; rien compilé, installé ou lancé ; aucun commit.
- **Seule action technique** : désassemblage, avec l'outil du dépôt `luadis.py`, des scripts de menu compilés (`blur_extracted\ui_lua\*.luac`). La sortie est dans le scratchpad : `C:\Users\sanqu\AppData\Local\Temp\claude\49938f2b6223e363\3a526648-39a7-4a01-94d9-c46a6172485d\scratchpad\stab07\`.
- **Niveaux de preuve** :
  - **BYTECODE** : lu dans les scripts du jeu ;
  - **CODE** : source privée ;
  - **EXE** : octets de `Blur.exe` ;
  - **JOURNAL** ;
  - **JEU** ;
  - **HYPOTHÈSE**.

## 1. Résumé

| Élément | Constat |
|---|---|
| **Problème** | avec seulement « Railgun » coché en course perso LAN, des Bolts et des Railguns apparaissent au hasard (JEU). Le journal montre `lan_on` 3, puis 2 (JOURNAL) |
| **Cause** | la configuration temporaire injectée par `railgun.lua` (Bolt coché, bonus aléatoires) est **enregistrée par le jeu**, puis **relue** dans `UIGlobals.CustomRaceSettings` à l'entrée suivante d'un écran de course perso (`Mp_ReadCustomRaceSettings`). La Lua la prend alors pour un vrai choix (« un bonus d'origine est coché ») et envoie `railgun_on` (`lan_on = 2`) |
| **Résultat en course** | Bolt coché + bonus aléatoires + Railgun admis au tirage, d'où des Bolts et des Railguns tirés au sort (mécanisme STAB-06) |

## 2. Chronologie des appels à `Amax.SetupRace`

Les **seuls** appels réels (BYTECODE) :

| Script | Fonction | Argument | Moment |
|---|---|---|---|
| `Multiplayer\Shared\MpCustomRace.luac` | `main.16` (sortie de l'écran principal) | `UIGlobals.CustomRaceSettings` | après lecture des sélections (circuit, classe…) |
| `Multiplayer\Shared\MpCustomRaceAdvanced.luac` | `main.11` (sortie de l'écran avancé) | idem | après lecture des options avancées (IA…) |
| `Multiplayer\Shared\MpCustomRacePowerups.luac` | `main.13` (sortie de l'écran des bonus) | idem | après lecture des 8 cases, de « aléatoire » et de la réapparition ; puis la ligne Railgun via le plugin |
| `Loading\PrepLoading.luac` | `main.6` | **aucun argument** | **seulement hors multijoueur, hors écran partagé et hors épreuve de débogage**, c'est-à-dire la carrière. En multijoueur, le chargement appelle `Multiplayer.SetupLevelState()` à la place |

**Faux positifs :** les autres résultats de recherche (`MpOnline`, `MpShowRaceSummary`, `MpShowLeaderboard`) sont `SetupRacer`, `SetupRaceSummaryResults`…, pas `SetupRace`.

**Fonctionnement des appels :**
- ils sont **synchrones** : appel direct depuis le script, sans file d'attente ;
- ils ne sont **pas imbriqués** : chacun termine la fonction de sortie de son écran.

**Relecture des réglages** (BYTECODE) : à l'entrée des trois écrans de course perso (`main.1`, juste après `Init`), le jeu appelle **`Mp_ReadCustomRaceSettings`** (`MpGuiBank.luac`, `main.25`) :

```
s = Multiplayer.GetCustomRaceSettings()           -- réglages NATIFS enregistrés
UIGlobals.CustomRaceSettings = { … , powerups = s.powerups,
                                 powerup_respawn = s.powerup_respawn,
                                 random_powerups = s.random_powerups }   -- NOUVELLE table
```

Cette fonction **remplace** la table Lua par une copie des réglages natifs. La clé `powerups.railgun` du plugin n'existe pas côté natif : elle **disparaît**, et la Lua la remet à `true` par défaut (`settings()`).

**Chronologie logique** d'une configuration « Railgun seul » (BYTECODE + `railgun.lua` + JOURNAL) :

1. **Écran principal → sortie.** Les 8 bonus d'origine y sont encore cochés (valeurs par défaut) : `SetupRace` → la Lua envoie `on` → `lan_on = 2`.
2. **(Éventuellement) écran avancé → sortie** : `lan_on = 2`.
3. **Écran des bonus.** L'utilisateur décoche les 8 bonus et garde Railgun. À la sortie :
   - la Lua détecte « aucun d'origine » ;
   - elle met **`bolt = true`, `random_powerups = 1`** dans la table ;
   - elle envoie `only` → `lan_on = 3` ;
   - `SetupRace` **enregistre ces valeurs côté natif** ;
   - puis la Lua restaure **sa** table.
4. **Retour à un écran de course perso** (principal ou avancé). À l'entrée, `Mp_ReadCustomRaceSettings` **recrée la table depuis le natif** : `bolt = true`, `random_powerups = 1`, plus de `railgun` (remis à `true`).
5. **Sortie de cet écran** : la Lua voit un bonus d'origine coché → envoie `on` → `lan_on = 2`. `SetupRace` réenregistre « Bolt + aléatoire », cette fois comme un **vrai** réglage.
6. Les entrées et sorties suivantes répètent l'étape 5, puis la course part avec `lan_on = 2`.

**Correspondance avec le journal** : la séquence `2, 2, 2, 3, 2, 2, 2, 2` correspond à : sorties d'écrans → sortie de l'écran des bonus (3) → sorties d'écrans suivantes (2). (JOURNAL ; l'attribution exacte de chaque ligne à un écran reste une HYPOTHÈSE, car le journal n'a pas d'horodatage.)

## 3. Analyse de la fuite

**Le code en cause**, `natif\railgun\railgun.lua` (version installée `c6827a52…`), l. 66-93 (wrapper de `Amax.SetupRace`) :

```lua
local on = not (s and s.powerups and s.powerups.railgun == false)
local any = false
for _, k in ipairs(VANILLA) do if s and s.powerups and s.powerups[k] then any = true end end
if on and not any and s and s.powerups then
    local bolt, random = s.powerups.bolt, s.random_powerups
    s.powerups.bolt, s.random_powerups = true, 1
    tell_dll("only")
    local r = { org_setup(s, ...) }
    s.powerups.bolt, s.random_powerups = bolt, random
    return unpack(r)
end
tell_dll(on and "on" or "off")
return org_setup(s, ...)
```

| Question | Réponse | Preuve |
|---|---|---|
| 1. Paramètres d'origine sauvegardés avant modification ? | **Oui**, mais seulement `bolt` et `random_powerups`, dans des variables locales de cet appel | `railgun.lua` |
| 2. Restauration toujours faite, même si l'appel échoue ? | **Non** : pas de `pcall` autour de `org_setup`. Une erreur laisse `bolt = true`. (Hors erreur, la restauration a lieu.) | `railgun.lua` |
| 3. Les paramètres temporaires peuvent-ils être relus ? | **Oui, et c'est la cause** : ils sont enregistrés côté natif par `SetupRace`, puis relus par `Mp_ReadCustomRaceSettings` à l'entrée de chaque écran de course perso | BYTECODE |
| 4. Le jeu les garde-t-il dans une structure persistante ? | **Oui** : `Multiplayer.GetCustomRaceSettings()` les rend, donc ils sont gardés côté natif (`C_CustomRace` : bitfield `m_Pickups`, `m_RandomPickups`). Ce sont aussi eux qui partent aux clients | BYTECODE + CODE (`CustomRace.cpp`) |
| 5. La Lua distingue-t-elle le vrai choix de l'injecté ? | **Non** : elle ne lit que la table, qui après relecture contient les valeurs injectées | `railgun.lua` |
| 6. Existe-t-il un état persistant sans ambiguïté pour « Railgun seul » ? | **Non** aujourd'hui. La clé `powerups.railgun` est perdue à chaque relecture, et il n'y a pas de variable propre au plugin. Les variables locales du module (`rail_id`, `wrapped`) survivent, elles, à la relecture : on peut y loger un tel état | `railgun.lua` + BYTECODE |

**Prévision vérifiable** : en rouvrant l'écran des bonus après l'avoir quitté en « Railgun seul », **les cases Bolt et Aléatoire devraient apparaître cochées** (relues depuis le natif). (HYPOTHÈSE forte, à confirmer à l'écran.)

## 4. Structures et décalages natifs

| Élément | Type | Décalage | Statut | Qui écrit / qui lit |
|---|---|---|---|---|
| `C_LevelState::mPerksRespawnRandomType` | bool | **+0xAC** de `LevelState` | **CORROBORÉ EXE** : `cmp [eax+0xAC], dl` juste après `mov eax, [esi+0x1B0]` dans `SetRandomPickupTypeMpSetup` (octets `38 98 ac 00 00 00` vers 0xB5B054), conforme au `if (mpLevelState->mPerksRespawnRandomType)` de la source | écrit par `CustomRace::SetupLevelState` ; lu par `MpSetup`, `SetRandomPickupType`, `InitNormalValues` |
| `PickupPositionActor::mpLevelState` | pointeur | **+0x1B0** de l'acteur | **CONFIRMÉ EXE** (`mov eax, [esi+0x1B0]`, 0xB5B048) | — |
| `PickupPositionActor::mPickupType` / `mNextPickupType` | `E_PICKUP_TYPE` | **+0x1C0 / +0x1C4** | **CONFIRMÉ EXE** (`mov ecx, [esi+0x1C0]` / `mov [esi+0x1C4], ecx`, 0xB5B042-0xB5B04E ; 0xB52D5C-0xB52D67) | DLL : mode Seul |
| `C_LevelState::mPickupsEnabled` | bool | +0xC6 (code de la DLL) | **NON VÉRIFIÉ** dans l'exe | écrit par `CustomRace::SetupLevelState` (aucun bonus d'origine coché → faux) ; lu à la création de l'emplacement (`mEnabled`) |
| `C_LevelState::mPickupProbabilities` (vecteur de {type, float}, 8 o par entrée) | `Btl::Vector` | +0xC8 (données) / +0xD0 (taille) (code de la DLL) | **NON VÉRIFIÉ** ; la disposition interne de `Btl::Vector` n'a pas été établie | écrit par `CustomRace` / `Playlist` ; lu par le tirage et `MpSetup` |
| `C_LevelState::mOverrideNonRandomPickups` | bool | inconnu | **jamais mis à vrai** (STAB-06) | — |
| `PickupPositionActor::mEnabled` | bool | +0xE6 (code de la DLL) | **NON VÉRIFIÉ** | — |
| `lan_on` | int de la DLL | variable de la DLL | **CONFIRMÉ** (code du module) | écrit par les exports `railgun_on` / `only` / `off` ; lu par `spawn_roll`, les thunks et `setup_pickup_actor` |
| Réglages natifs de course perso (`m_Pickups` U16, `m_RandomPickups` S8, `m_PickupsRespawnMode` S8) | `NetRaceSettings` | inconnu | CODE (source) ; décalages **non établis** | écrits par `SetupRace` ; relus par `GetCustomRaceSettings` ; envoyés aux clients |

**`setup_pickup_actor` (DLL, STAB-02)** :
- en mode Seul, elle lit `mPickupProbabilities` aux décalages **non vérifiés** +0xC8 / +0xD0 ;
- si la lecture est fausse, la garde « un bonus d'origine autre que le Bolt » peut décider à tort de quitter le mode Seul ;
- dans ce journal, aucune ligne « railgun-only dropped » : la garde **ne s'est pas déclenchée**. La retombée vient donc de la Lua, pas d'elle (JOURNAL).

**Recommandation** : **ne pas** écrire `mPickupsEnabled` ni forcer le retirage tant que +0xC6 / +0xC8 / +0xD0 / +0xE6 n'ont pas été confirmés dans l'exe (désassemblage de `CustomRace::SetupLevelState` et de la création de l'emplacement).

## 5. Cause

| Partie du mécanisme | Statut |
|---|---|
| La Lua injecte `bolt = true` et `random = 1` puis appelle `SetupRace` | CONFIRMÉ (code du plugin) |
| `SetupRace` est appelé à la sortie de chacun des 3 écrans de course perso, avec la table globale | **CONFIRMÉ** (BYTECODE) |
| Chaque écran de course perso **relit** les réglages natifs dans une **nouvelle** table à son entrée | **CONFIRMÉ** (BYTECODE `Mp_ReadCustomRaceSettings`) |
| Les réglages natifs contiennent les valeurs injectées | CORROBORÉ (fonction de lecture des réglages enregistrés ; pas de relevé en mémoire) |
| La Lua prend alors « Bolt coché » pour un choix et envoie `on` | CONFIRMÉ (code) + JOURNAL (3 puis 2) |
| Course partie avec Bolt + aléatoire + Railgun | CONFIRMÉ (JEU : Bolts et Railguns au hasard) + CODE (STAB-06) |
| Attribution exacte des 8 lignes du journal aux écrans | HYPOTHÈSE (pas d'horodatage) |

## 6. Comparaison des solutions (aucune implémentée)

| | A. Correction Lua | B. Correction native | C. Hybride |
|---|---|---|---|
| Principe | mémoriser le choix « Railgun seul » dans une **variable du module** (fixée seulement à la sortie de l'écran des bonus, là où la ligne Railgun est lue) ; **envelopper `Mp_ReadCustomRaceSettings`** pour corriger la table relue (`bolt` et `random` de l'utilisateur, `railgun = true`) ; `pcall` autour de `org_setup` | ne plus cocher le Bolt ; la DLL garde les bonus actifs (`mPickupsEnabled`) et fait retirer au sort les emplacements, seulement en mode Seul | intention mémorisée dans la Lua (comme A) ; comportement appliqué par la DLL (comme B) ; mode transmis aux clients par un **bit libre** de `m_Pickups` |
| Faisabilité | bonne : fonctions globales Lua, déjà enveloppées de la même façon pour `AddTableRow` et `SetupRace` | conditionnelle : décalages non vérifiés (§4), réglages natifs à ne pas fausser | la plus longue : A + B + réseau |
| Modifications | `railgun.lua` seulement | DLL (nouvelle écriture dans `LevelState`) + Lua | Lua + DLL + rustine de `CustomRace` et de sa lecture côté client |
| Risques | faible ; dépend du nom global `Mp_ReadCustomRaceSettings` | **élevé tant que les décalages ne sont pas prouvés** (bonus de toutes les courses) | élevé (réseau, 2 rustines) |
| Bonus d'origine | inchangés (rien de natif ne change) | inchangés si la condition « mode Seul » est stricte | idem B |
| Courses normales | inchangées | inchangées si la condition est stricte | inchangées |
| LAN hôte | **corrigé** : `lan_on` reste à 3 | corrigé | corrigé |
| LAN client | **inchangé** : les clients reçoivent toujours « Bolt + aléatoire » et peuvent voir des Bolts | inchangé sans transmission | **corrigé** (si tous ont la DLL) |
| Tests | courts (§8, T1 à T8) | moyens (+ vérification des décalages) | longs (+ 2 machines) |

**Limite commune de A et B sans C** : la course LAN reste annoncée aux clients comme « Bolt + aléatoire ».

## 7. Recommandation

1. **D'abord A**, petit changement dans `railgun.lua`, sans toucher au natif.
   - C'est ce qui corrige la cause prouvée, chez l'hôte : `lan_on` ne retombera plus à 2, et le menu affichera de nouveau le vrai choix au lieu de « Bolt + aléatoire ».
2. **En parallèle, en lecture seule** : confirmer dans l'exe les décalages +0xC6, +0xC8, +0xD0 et +0xE6 de `LevelState` et de l'acteur. Ils servent à la garde de `setup_pickup_actor`, et à B et C plus tard.
3. **Ensuite seulement**, si le LAN à plusieurs machines est un objectif : **C** (bit libre transmis aux clients), après un essai réel à deux machines.
4. **B seul n'est pas recommandé** : il touche au natif sans régler le problème client, et repose sur des décalages non prouvés.

## 8. Plan de tests (aucun lancé)

| # | Essai | Où | Attendu avec le code actuel | Attendu après A |
|---|---|---|---|---|
| T1 | Railgun seul, réglé en dernier, course lancée directement | solo LAN (F1) | `lan_on` 3 jusqu'au départ si aucun écran n'est rouvert → **uniquement des Railguns** | idem |
| T2 | Railgun seul, puis retour à l'écran principal ou avancé, puis course | solo LAN | `3` puis `2` → **Bolts + Railguns** (reproduit le défaut) | `3` gardé → uniquement des Railguns |
| T2b | Après T2, rouvrir l'écran des bonus | solo LAN | **Bolt et Aléatoire affichés cochés** (prévision) | choix de l'utilisateur affiché |
| T3 | Railgun On + un bonus d'origine coché | solo LAN | `lan_on 2` ; Railgun seulement sur les emplacements retirés au sort | idem |
| T4 | Railgun Off | solo LAN | `lan_on 0` ; aucun Railgun | idem |
| T5 | Aucun bonus, Railgun Off | solo LAN | aucun bonus | idem |
| T6 | Les 8 cochés, Railgun On, aléatoire **OFF** | solo LAN | **aucun Railgun** (prévision STAB-06) | idem |
| T7 | Les 8 cochés, Railgun On, aléatoire **ON** | solo LAN | Railguns + bonus d'origine au hasard | idem |
| T8 | Carrière après une course Railgun seul | solo | aucun Railgun (pas de tirage) ; `lan_on` 2 (appel sans argument de `PrepLoading`) | idem |
| T9 | T1, T2 et T7 avec un client | LAN à 2 machines | le client voit des Bolts (« Bolt + aléatoire » transmis) | inchangé sans C |

**Instrumentation suggérée** (sur autorisation) : une ligne de journal datée à chaque `tell_dll` (mode, écran d'origine si connu, valeurs `bolt` et `random` lues), pour attribuer chaque ligne `lan_on`.

## 9. Fichiers et fonctions examinés

**Scripts de menu :**
- `blur_extracted\ui_lua\Screens\Multiplayer\Shared\MpCustomRace.luac` (`main.1`, `main.16`) ;
- `MpCustomRaceAdvanced.luac` (`main.1`, `main.11`) ;
- `MpCustomRacePowerups.luac` (`main.1`, `main.13`) ;
- `Screens\MpGuiBank.luac` (`main.24` `Mp_ResetCustomRace`, `main.25` `Mp_ReadCustomRaceSettings`) ;
- `Screens\Loading\PrepLoading.luac` (`main.6`) ;
- `Multiplayer\Shared\MpModeSelect.luac`, `Multiplayer\Ingame\MpSpectate.luac`, `UiGlobals.luac` (création de la table vide) ;
- `MpOnline`, `MpShowRaceSummary`, `MpShowLeaderboard` (faux positifs).

**Autres :**
- `natif\railgun\railgun.lua` (installé dans `Blur_test`, `c6827a52…`) ;
- `natif\modules\railgun\railgun_module.c` (`setup_pickup_actor`, `init_actor_thunk`, `spawn_roll`, exports) ;
- source privée : `CustomRace.cpp:96-121`, `LevelState.cpp`, `PickupPositionActor.cpp:1000-1051` ;
- octets de `Blur.exe` relevés en RECOVERY-01 (0xB5B040-0xB5B067, 0xB52D50-0xB52D8B) ;
- `Blur_test\amax\dlls\blur_mods.log` (30 nov., 22:20).

## 10. Limites

- Le bytecode est lu **désassemblé**, pas décompilé. L'ordre `Init` / `PostInit` exact de `main.1` n'est pas établi, mais l'appel a bien lieu à l'entrée de l'écran.
- Le contenu natif rendu par `GetCustomRaceSettings` n'a pas été relevé en mémoire : CORROBORÉ, pas mesuré.
- Le journal ne permet pas d'attribuer chaque ligne `lan_on` à un écran.
- Décalages de `LevelState` (`mPickupsEnabled`, `mPickupProbabilities`, `mEnabled`) non vérifiés dans l'exe.
- Comportement côté client non observé.

## Verdict

**CAUSE CONFIRMÉE**, pour le mécanisme de retombée de `lan_on` 3 à 2.
- **Prouvé par le bytecode du jeu** : `SetupRace` est appelé à chaque sortie d'écran, et `Mp_ReadCustomRaceSettings` remplace la table par les réglages natifs à chaque entrée.
- **Prouvé par le code du plugin** : la décision « only / on » repose sur cette table.
- **Concordant** avec le journal et l'observation en jeu.

Deux points restent à vérifier, sans changer la conclusion : l'attribution ligne par ligne du journal (hypothèse) et les décalages natifs non prouvés (§4).

Aucune correction avant revue et autorisation.
