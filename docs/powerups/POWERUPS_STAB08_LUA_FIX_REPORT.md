# POWERUPS-STAB-08 — Correction Lua du mode « Railgun seul »

- **Date** : 2026-12-01.
- **Périmètre** : `natif\railgun\railgun.lua` uniquement.
- **Non fait** : aucune modification de la DLL, du Multi-Manager, des actorpacks ni des autres plugins ; rien compilé, installé ou lancé (le `railgun.lua` de `Blur_test` est **inchangé**) ; aucun commit.
- **Statut** : **non validé en jeu**. Une mission de validation distincte est nécessaire.

## 1. Cause traitée (STAB-07, cause confirmée)

1. Chaque écran de course perso appelle `Amax.SetupRace(UIGlobals.CustomRaceSettings)` quand on le quitte.
2. À son entrée, il appelle `Mp_ReadCustomRaceSettings` (`MpGuiBank.luac`), qui **recrée** la table à partir des réglages enregistrés par le jeu.
3. En « Railgun seul », la Lua enregistrait côté jeu « Bolt + aléatoire ». La table relue disait donc « Bolt coché ».
4. La Lua repassait alors en `on` (`lan_on` 3 → 2), ce qui donnait des Bolts et des Railguns tirés au sort.

## 2. Architecture de la correction

| Élément | Rôle |
|---|---|
| `user` (état local au plugin) | choix réel de l'utilisateur : `railgun` (bool), `random` (valeur de l'écran), `vanilla` = les 8 bonus (bool). `nil` tant qu'il n'est pas connu |
| `capture(s)` | remplit `user`, et **seulement** à partir d'une table sûre : (a) à la sortie de l'écran des bonus (`GUI.powerups[12] == rail_id` ; la table vient d'être remplie depuis ses boutons) ; (b) au tout premier passage « Railgun seul », si `user` est encore inconnu (aucune injection n'a encore eu lieu) |
| `restore_user(s)` | remet dans une table les 8 bonus, `random_powerups` et `powerups.railgun` de `user`. **Tous les autres champs** (ville, route, tours, classe, IA, réapparition…) restent ceux écrits par le jeu. Sans effet si `user` est inconnu ou si la table est absente |
| Enveloppe de `Mp_ReadCustomRaceSettings` | appelle l'original (valeurs de retour transmises telles quelles), puis `restore_user(UIGlobals.CustomRaceSettings)`. Une erreur de l'original remonte inchangée, avant toute correction |
| Enveloppe de `Mp_ResetCustomRace` | `user = nil`, puis l'original : un retour aux réglages par défaut du jeu oublie l'ancien choix |
| `hook_bank()` | installe ces deux enveloppes **une fois chacune**. Elle n'enveloppe que si la globale n'est **pas déjà** notre enveloppe, donc jamais d'empilement. Elle réenveloppe seulement si le jeu redéfinit la fonction. Elle est appelée à chaque `PushScreen` / `GoScreen`, ce qui couvre une initialisation tardive |
| `Amax.SetupRace` (enveloppe existante, modifiée) | depuis l'écran des bonus : lit la ligne Railgun puis `capture`. Depuis un autre écran : `restore_user`. Puis la décision `only` / `on` / `off` est prise **sur le choix réel**. En `only` : injection de `bolt = true` et `random = 1` → `tell_dll("only")` → appel protégé par `pcall` → **restauration systématique** → si erreur, `error(msg, 0)` relance la même erreur ; sinon, toutes les valeurs de retour sont rendues (`pack` / `unpack` avec `n`) |

**Ce qui ne change pas :**
- `on` / `off` et courses normales : même chemin qu'avant (`tell_dll`, puis appel direct) ;
- appel **sans argument** (chargement d'une course de carrière, `PrepLoading`) : `restore_user(nil)` ne fait rien, la Lua envoie `on` comme avant ;
- la ligne Railgun du menu, `AddTableRow` et `add_row` : inchangés.

**Effet secondaire voulu :** `powerups.railgun` (Off) n'est plus remis à On quand le jeu relit la table, car la clé est restaurée depuis `user`.

## 3. Fichiers modifiés

| Fichier | Avant | Après |
|---|---|---|
| `blur_tools\natif\railgun\railgun.lua` | 3 807 o, 102 lignes, `c6827a52ac2d1abc693518cba9236917f5773b0143621a44ee95a80807588f20` | 172 lignes (CRLF, sans BOM), `67730e134de02bb188ad7636648deeb736871cc665928168e3983f0cbdce6677` |

- **Non modifié :** `Blur_test\amax\plugins\railgun\railgun.lua` (toujours `c6827a52…`).
- **Git :** `natif/railgun/railgun.lua` modifié (81 insertions, 9 suppressions par rapport au dernier commit), non commité.

## 4. Sauvegardes

| Sauvegarde | Contenu | SHA-256 |
|---|---|---|
| `natif\_backups_stab08_avant\railgun.lua` (nouvelle) | `railgun.lua` d'avant STAB-08 | `c6827a52ac2d1abc693518cba9236917f5773b0143621a44ee95a80807588f20` (+ `SHA256SUMS.txt`) |
| `natif\_backups_stab02_avant`, `_backups_stab02_b1_avant` | — | **intactes** (`sha256sum -c`) |
| `sauvegardes_stab03` | — | **intacte** (`sha256sum -c`) |

**Retour arrière :** recopier `_backups_stab08_avant\railgun.lua` à la place de `natif\railgun\railgun.lua`.

## 5. Diff

Diff complet : `rapports_powerups\STAB08_RAILGUN_LUA.diff` (65 lignes changées, fins de ligne ignorées). Résumé :
- ajouts : commentaire d'en-tête STAB-08, `version = 0.2`, `user`, `pack`, `capture`, `restore_user`, `hook_bank` (enveloppes de `Mp_ReadCustomRaceSettings` et `Mp_ResetCustomRace`), appel de `hook_bank()` dans `PushScreen` et `GoScreen` ;
- `Amax.SetupRace` : `capture` (écran des bonus) ou `restore_user` (autres) ; capture du premier passage ; `pcall`, restauration systématique, relance de l'erreur, retour de toutes les valeurs.

## 6. Tests statiques

Il n'y a pas d'interpréteur Lua sur la machine, et il est interdit d'installer une dépendance. Les contrôles se font donc par script et par lecture.

| Contrôle | Résultat |
|---|---|
| BOM | absent (important pour AMAX) |
| Fins de ligne | 172 CRLF, aucun LF seul (même convention que l'original) |
| Équilibre des blocs `function` / `do` / `then` ↔ `end` | 32 / 32, jamais négatif, profondeur finale 0 |
| Parenthèses, accolades | 60 / 60, 6 / 6 |
| Compatibilité Lua 5.1 (bytecode `LuaQ` du jeu) | `select("#", ...)`, `unpack(t, i, j)`, `pcall(f, ...)` et `error(msg, 0)` existent en 5.1 ; pas de `table.pack`, pas de `goto` |

**Les six points demandés, vérifiés en déroulant le code à la main :**
1. **Choix mémorisés :** `capture` n'est appelé qu'à la sortie de l'écran des bonus, ou avant toute injection. Les valeurs injectées n'existent que pendant l'appel protégé.
2. **`lan_on` reste à 3** pendant toute une configuration « Railgun seul » : à chaque sortie d'écran, `restore_user` remet « aucun bonus d'origine » ; la décision donne `only`, d'où `railgun_only`.
3. **Appels successifs :** la table relue est corrigée deux fois, à l'entrée (enveloppe de lecture) et à la sortie (`restore_user`). Elle ne peut plus indiquer « Bolt coché » si l'utilisateur ne l'a pas coché.
4. **Configurations normales :** avec un bonus d'origine coché, ou Railgun Off, la décision et l'appel sont ceux d'avant. `restore_user` réécrit les valeurs déjà présentes, puisque le jeu stocke alors les vrais choix.
5. **Erreurs :** la restauration est faite **avant** la relance de l'erreur. Une erreur dans l'enveloppe de lecture survient avant toute modification.
6. **Autres plugins :** seules des globales de `MpGuiBank` et `Amax.SetupRace` (déjà enveloppée avant) sont touchées. `laps`, `solo`, `musicctl`, `ai19`, `photoss`, etc. ne les enveloppent pas, d'après une revue de leurs noms et rôles. **À confirmer en jeu** (voir §7).

**Scénarios de robustesse (lecture) :**

| Scénario | Comportement attendu |
|---|---|
| Appels multiples, changement de page | à chaque entrée : relecture puis correction ; à chaque sortie : `restore_user` puis `only` |
| Appel sans argument | inchangé (`on`) |
| Bonus modifiés après activation du Railgun | à la sortie de l'écran des bonus, nouvelle capture, donc nouveau mode |
| Railgun désactivé | capture `railgun = false`, d'où `off`, conservé aux relectures |
| Railgun seul → course normale | l'utilisateur coche un bonus → capture → `on` ; le jeu stocke de nouveau de vraies valeurs |
| Ouverture et fermeture répétées | enveloppes non empilées (test d'identité) |
| Initialisation tardive | `hook_bank()` à chaque changement d'écran ; `Mp_*` sont des globales lues à l'appel par les écrans |
| Nouvelle course perso (réglages par défaut) | `Mp_ResetCustomRace` → `user = nil` |

## 7. Limites restantes

- **Jamais exécuté.** Aucun interpréteur disponible, rien lancé : le comportement réel reste à prouver en jeu.
- **Noms globaux :** `Mp_ReadCustomRaceSettings` et `Mp_ResetCustomRace` viennent du bytecode d'origine. Si un autre plugin les remplaçait après nous, notre enveloppe serait réinstallée par-dessus la sienne (identité différente). Aucun cas de ce genre n'est connu.
- **Le menu des bonus rouvert devrait afficher le vrai choix**, si l'écran lit bien `UIGlobals.CustomRaceSettings` après sa relecture (prévision fondée sur le bytecode `main.1`).
- **Côté jeu, le réglage stocké reste « Bolt + aléatoire »** en Railgun seul, et c'est ce que reçoivent **les clients LAN**. Hors périmètre (solution C de STAB-07).
- **`lan_on` de la carrière** reste à 2 après le chargement (inchangé, sans effet, aucun tirage).
- `user.random` reprend la valeur exacte de l'écran (nombre). Si le jeu attendait un autre type, la table resterait celle que l'écran avait écrite : aucun changement de type.

## 8. Plan de validation en jeu (mission distincte)

Préalable : installer **ce seul fichier** dans `Blur_test\amax\plugins\railgun\`, après sauvegarde. Sa ligne dans `plugins.lua` est déjà présente.

| # | Essai | Attendu |
|---|---|---|
| L1 | Railgun seul, puis retour à l'écran principal, puis course (le défaut de STAB-07) | journal : `lan_on = 3` **jusqu'au départ**, aucun `2` après le `3` ; sur la piste, **uniquement des Railguns** |
| L2 | L1, puis rouvrir l'écran des bonus | Bolt et Aléatoire **non cochés**, Railgun coché |
| L3 | Railgun seul, plusieurs allers-retours entre les 3 écrans | toujours `3` |
| L4 | Railgun On + un bonus d'origine | `2` ; comportement d'avant |
| L5 | Railgun Off, puis relecture (changement d'écran) | `0` gardé ; la ligne reste Off |
| L6 | Railgun seul → course → nouvelle configuration normale | retour à `2` dès que l'utilisateur coche un bonus |
| L7 | Carrière après L1 | aucun Railgun ; `lan_on 2` (inchangé) |
| L8 | Les 8 cochés, aléatoire OFF / ON | comme STAB-06 (V2, V3) |
| L9 | Retour arrière | recopie de la sauvegarde → comportement d'avant |

**Instrumentation utile (sur autorisation) :** `print_api` du mode, à chaque `tell_dll`, avec l'origine de l'appel (écran des bonus ou autre).

**Statut : correction implémentée dans les sources, vérifiée statiquement, NON validée en jeu.**
