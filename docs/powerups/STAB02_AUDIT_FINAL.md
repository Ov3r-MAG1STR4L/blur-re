# STAB-02 — Audit final (lecture seule)

- **Date** : 2026-11-30
- **Périmètre** : `natif/blur_mods.c`, `natif/modules/railgun/railgun_module.{c,h}`, `natif/railgun/railgun.lua`, `natif/railgun/railgun.txt`, comparés à `natif/_backups_stab02_avant/` (état avant STAB-02).
- **Garanties de l'audit** : aucune modification du projet, aucune compilation, aucune installation, aucun lancement, aucun commit.
- **Légende** : [VÉRIFIÉ] = constaté dans le code, les fichiers ou le binaire de vérification ; [HYPOTHÈSE] = à confirmer en jeu.

## 0. Sauvegardes [VÉRIFIÉ]

| Dossier | Contrôle `sha256sum -c` |
|---|---|
| `natif/_backups_stab02_avant/` (12 fichiers, dont la DLL jouée `84d74d0c…`) | toutes conformes |
| `natif/_backups_stab02_b1_avant/` (3 fichiers) | toutes conformes |

- Les anciennes sauvegardes (`_backups_audit_fix`, `_backups_lan_mirror_fix`, `_backups_phase2`) n'ont pas été touchées.
- `Blur_test\amax\dlls\railgun.dll` est toujours `84d74d0c…`.

## 1. Diff complet depuis le début de STAB-02 [VÉRIFIÉ]

| Fichier | Lignes changées | Contenu |
|---|---|---|
| `blur_mods.c` | 61 | `refuse_load`, épinglage, threads en dernier, `DETACH` vide |
| `railgun_module.c` | 200 | cycle de vie des threads, Railgun seul explicite, `readable()`, option rétroviseur, compteur de murs, commentaires |
| `railgun_module.h` | 7 | champ `walls`, prototype `int Railgun_StartThreads` |
| `railgun.lua` | 10 (git : 6 ajouts, 4 retraits) | `bolt = true` et commentaire |
| `railgun.txt` | 1 | ligne `mirror_particles 0` |
| `custom_manager.{c,h}`, `build.bat` | 0 | inchangés |

## 2. Cohérence entre les fichiers [VÉRIFIÉ]

- **Prototypes :** ceux de l'en-tête correspondent aux définitions. `Railgun_StopThreads` et `Railgun_Shutdown` n'existent plus nulle part.
- **Exports Lua :** les noms appelés par la Lua (`railgun_on`, `railgun_off`, `railgun_only`) sont bien exportés. La DLL est chargée sous le nom `amax\dlls\railgun.dll`, ce qui correspond au nom installé.
- **Clés de `railgun.txt` :** toutes sont lues par `load_settings`. La v8 ignore les clés qu'elle ne connaît pas, donc le même fichier reste compatible avec elle.
- **`railgun.lua` :** identique à celle de la v8 (`561dbe3`) à l'exception du commentaire du mode Railgun seul. Le fichier entier apparaît différent dans `git show`, mais seulement à cause des fins de ligne : la copie de travail est en CRLF, le dépôt stocke en LF (`core.autocrlf = true`). C'était déjà le cas avant STAB-02.

## 3. Les 22 sites [VÉRIFIÉ]

- **Répartition :** 20 patchs obligatoires du module, 1 patch optionnel (`MirrorView`, 0x4294C5) et le crochet `Delete` (0xBA9D00, 7 octets). Avec la valeur par défaut `mirror_particles 0`, **21 sites** sont écrits.
- **Octets d'origine :** ils correspondent, 22 sur 22, au `Blur.exe` installé (vérifié pendant RECOVERY-01).
- **Taille des patchs :** 10 octets au plus, alors que la zone de sauvegarde `saved[16]` en prévoit 16. Pas de débordement.
- **Installation en deux temps :**
  - d'abord un contrôle préalable de chaque site voulu ;
  - puis l'écriture, avec sauvegarde des octets d'origine, `VirtualProtect` vérifié et retour arrière en ordre inverse si un site échoue ;
  - un patch optionnel désactivé n'est ni contrôlé ni écrit (`applied = 0`), donc jamais restauré à tort.
- **Ordre des retours arrière :** les patchs du Railgun sont défaits, puis le crochet `Delete`.

## 4. Cycle de vie et chemins d'échec [VÉRIFIÉ, y compris dans le binaire]

**Ordre d'installation :** crochet `Delete`, puis patchs, puis épinglage (drapeaux 5 = `FROM_ADDRESS | PIN`, adresse de référence `DllMain`, `0x10001000`), puis threads.

| Échec | Ce qui est défait | Threads | Résultat |
|---|---|---|---|
| Crochet `Delete` | ressources communes, journal | aucun | chargement refusé |
| Patchs | patchs posés, puis crochet, ressources, journal | aucun | chargement refusé |
| Épinglage | patchs, crochet, ressources, journal | aucun | chargement refusé |
| Démarrage d'un thread | rien | partiel | accepté, ligne `DEGRADED` dans le journal |

- **`DETACH` :** il ne fait rien. Le code machine ne contient qu'un `mov eax,1` puis le contrôle de pile ajouté par le compilateur.
- **`FreeLibrary` :** les seuls appels restants sont dans la bibliothèque C.
- **Aucun refus de chargement n'est possible une fois un thread démarré.** Aucun thread n'attend un signal d'arrêt.

## 5. Opérations dans DllMain [VÉRIFIÉ / HYPOTHÈSE]

- **Opérations effectuées :** ouverture de fichier (bibliothèque C), `VirtualProtect`, `InitializeCriticalSection`, `GetModuleHandleExA(PIN)`, `CreateThread`.
- **Hors de `DllMain` :** `waveOutOpen` et `LoadLibrary`. L'ouverture du son se fait dans le thread audio.
- **Risque faible [HYPOTHÈSE] :** l'épinglage reprend le verrou du chargeur, que `DllMain` tient déjà. C'est un appel réentrant et courant, mais il n'a pas encore été vu en jeu.
- **Risque connu, déjà présent en v8 :** les patchs sont écrits sans suspendre les autres threads du jeu.

## 6. Synchronisation entre threads [VÉRIFIÉ]

**Verrous utilisés :**
- un verrou du registre (`CRITICAL_SECTION`), réentrant ;
- le verrou du fichier journal, interne à la bibliothèque C.

**Qui prend quoi :**
- **Thread du jeu :** `Delete` puis `Release` tiennent le verrou du registre et appellent `Railgun_OnDestroy`, qui écrit dans le journal. L'ordre est donc « registre, puis fichier ».
- **Thread audio :** il tient le registre pendant `loops()` et `mix()`, mais n'y écrit jamais dans le journal.
- **Reporter :** il ne prend que le verrou du fichier.

**Conclusion :** aucun ordre inverse, donc **pas d'interblocage possible**.

**Effet de bord :** quand le jeu écrit dans le journal en tenant le verrou du registre, le thread audio peut attendre, ce qui peut produire un léger accroc du son. Ce n'est pas un blocage.

**Contention (I-2, non résolue) :** le thread audio, en priorité `TIME_CRITICAL`, tient le verrou du registre pendant le mixage d'un bloc de 1 024 échantillons, et `FindByPtr` le prend dans des crochets appelés à chaque image. Le risque d'à-coups n'a pas été mesuré.

**Compteurs globaux :** lus par le `reporter` sans verrou. Ce sont des `LONG` volatils, incrémentés de façon atomique (`Interlocked`), donc pas de risque de corruption.

## 7. Mode Railgun seul [VÉRIFIÉ / HYPOTHÈSE]

**Activation :**
- Seule la Lua de l'hôte l'active, avec `railgun_only` qui met `lan_on` à 3.
- La Lua est appelée à chaque course perso (on, off ou only), donc `lan_on` est remis à jour à chaque fois.
- La détection automatique a disparu, et la DLL n'écrit plus dans l'état de course.

**Garde contre un état incohérent :** si `lan_on` vaut 3 alors qu'un bonus d'origine autre que le Bolt a une probabilité positive, la DLL repasse `lan_on` à 1 et ne force rien.

**Configuration illisible :**
- table hors bornes (moins de 8 ou plus de 64 entrées), ou mémoire illisible : la garde n'est pas évaluée, mais les types des emplacements sont quand même forcés à 10 ;
- sans effet si le jeu n'a pas activé les bonus.

**Cas résiduel [HYPOTHÈSE] :** une course hors menu perso (carrière, en ligne) qui suit une course perso en Railgun seul garde `lan_on` à 3.
- si cette course a des bonus d'origine, la garde le détecte ;
- si elle n'a **aucun** bonus, les emplacements sont réglés sur le Railgun, mais le jeu les a désactivés : a priori rien n'apparaît. **À tester.**

**Hypothèse de type :** la garde suppose que le Bolt porte le n° 3 dans la table des probabilités (énumération du jeu, comme dans `pick()`).

**Client LAN [HYPOTHÈSE, jamais testé] :**
- La Lua ne tourne que chez l'hôte. Chez un client, `lan_on` reste à 1.
- D'après `POWERUPS.md`, les types des emplacements sont envoyés par la machine qui les tire.
- Un client pourrait donc voir des Bolts, ou des Railguns tirés à 35 %, dans une course « Railgun seul ». Avec la Lua v8 (Bolt activé en coulisse), des Bolts d'origine sont possibles côté client.

## 8. Rétroviseur [VÉRIFIÉ]

- **`mirror_particles` :** seule la valeur `1` l'active. Absente, à `0` ou invalide, le site 0x4294C5 n'est ni contrôlé ni écrit : le rendu reste celui du jeu pour tous les bonus.
- **Option à `1` :** elle change le rendu de **tous** les effets dans le rétroviseur, bonus d'origine compris, même avec le Railgun désactivé. C'est documenté dans le `.txt`.
- **Différence avec la version jouée le 29 nov. :** le patch y était toujours actif, il est maintenant désactivé par défaut. Moins de particules sont donc attendues dans le rétroviseur.

## 9. Compteurs [VÉRIFIÉ]

| Compteur | Incrémenté dans | Signification |
|---|---|---|
| `fired_cnt` | `after_ctor`, après enregistrement réussi | Railguns créés, joueur et IA |
| `passes` | `trigger_hook`, si le jeu a vraiment touché | voitures touchées |
| `walls_cnt` et `rs->walls` | `wall_hit`, si plus de 150 ms depuis le contact précédent | murs traversés : une traversée de bâtiment compte pour 1 |
| `shields_cnt` | `trigger_hook` | boucliers cassés |
| `draws` | `shuffle_thunk` | tirages d'emplacement filtrés |
| `rs->pierced` | voitures + murs | sert à la dégressivité des dégâts (sans effet avec `falloff 1 1 1`) |

- Le message de destruction affiche « N pierced (voitures = pierced − murs, murs) ». Cette somme est exacte, car `pierced` n'est incrémenté qu'à ces deux endroits.
- **Équilibre attendu :** autant de « railgun destroyed » que de tirs, ce qui était le cas (46 / 46) le 29 nov.

## 10. Modifications involontaires [VÉRIFIÉ]

- **`railgun.lua` :** 6 lignes ajoutées, 4 retirées, dont 1 ligne de code (`false` → `true`) et le reste en commentaires. Aucune autre différence avec la v8.
- **`railgun.txt` :** une seule ligne ajoutée.
- **`custom_manager.{c,h}` et `build.bat` :** inchangés.

---

## Points confirmés

1. Le plantage C-1 est éliminé : aucun thread n'existe quand le chargement est refusé.
2. La DLL ne peut plus être déchargée pendant une partie (épinglage vérifié dans le code machine).
3. `DETACH` ne fait plus rien de dangereux, et aucun thread n'attend un arrêt impossible.
4. Le mode Railgun seul n'est plus deviné. Une course perso sans bonus avec Railgun désactivé reste sans bonus.
5. L'option rétroviseur est désactivée par défaut et sans effet quand elle est désactivée.
6. Le compteur de murs est réel et cohérent avec le compteur global.
7. La compilation de vérification passe avec 0 erreur et 0 avertissement (DLL `1cb7d4fc…`, 195 072 octets, x86).
8. Les sauvegardes sont intactes et les fichiers installés ne sont pas touchés.

## Anomalies (non bloquantes)

- **A1.** Un commentaire de `blur_mods.c` parle de « 22 sites », alors qu'il y en a 21 avec `mirror_particles 0`. Purement documentaire.
- **A2.** `g_audio_running` est écrit mais plus jamais lu. Variable inutile.
- **A3.** Le code de retour de `waveOutPrepareHeader` n'est pas vérifié. Défaut qui existait déjà.
- **A4.** Toujours présents : `ReserveRegistry`, et les rappels `OnHitVehicle`, `OnHitWall` et `OnCreate`, vides ou jamais appelés (code mort).
- **A5.** Toujours vrai : les sources du Multi-Manager ne sont pas suivies par git, et la branche locale a 7 commits d'avance sur GitHub.

## Risques bloquants

**Aucun pour un premier essai solo dans `Blur_test`**, à deux conditions :
- installer **la DLL et la Lua ensemble** ;
- remettre le plugin `railgun` dans le `plugins.lua` de la copie de test.

Il y a en revanche un **risque bloquant pour un usage LAN multi-machines :** le comportement du mode Railgun seul chez un client est inconnu (§7).

## Risques acceptables pour une première validation en jeu

- L'épinglage pendant `DllMain` n'a pas encore été vu en jeu. Le journal le dira dès le premier lancement.
- Contention du verrou partagé entre le thread audio et les crochets du jeu : à surveiller (son haché, à-coups d'image).
- Cas `lan_on` resté à 3 après une course hors menu perso.
- Dégâts écrits temporairement dans les données partagées du Bolt (inchangé depuis la v8).
- Un seul joueur local géré.
- Rétroviseur moins riche qu'au 29 nov. (choix assumé).

## Tests à effectuer ensuite (dans `Blur_test` seulement, après autorisation)

**Préalables :**
- sauvegarde horodatée de `railgun.dll`, `railgun.lua` et `railgun.txt` installés ;
- copie de la DLL `1cb7d4fc…` sous le nom `amax\dlls\railgun.dll`, de la nouvelle Lua et du nouveau `.txt` ;
- plugin `railgun` réactivé ;
- aucune autre DLL Railgun dans `amax\dlls`.

| # | Test | Preuve attendue |
|---|---|---|
| T1 | Lancement et menu, sans course | `blur_mods.log` : crochet `Delete`, « 21 wanted … (of 21) », « skipped 0x4294C5 », « dll pinned », « audio and reporter started », sons chargés |
| T2 | Course perso, Railgun On, bonus d'origine actifs | Railguns et bonus d'origine présents ; créations = destructions dans le journal |
| T3 | Course perso, Railgun **Off** | aucun Railgun ; aucune ligne « railgun destroyed » |
| T4 | Course perso **sans aucun bonus**, Railgun Off | aucun bonus sur la piste |
| T5 | Course perso **Railgun seul** | uniquement des Railguns, aucun orbe ni Bolt ; `lan_on = 3` dans le journal |
| T6 | T5, puis immédiatement une course perso normale | bonus d'origine de retour ; `lan_on = 1` ou `2` |
| T7 | T5, puis une course de carrière ou d'une autre catégorie que course perso | aucun Railgun forcé ; si bonus d'origine, ligne « railgun-only dropped » |
| T8 | 200 tirs ou plus (NR-10), course longue | créations = destructions, aucune ligne « registry full », pas de plantage |
| T9 | Tir avant, tir arrière, deux tirs simultanés (NR-8) | vues avant, arrière et rétroviseur (NR-15) ; deux sons de vol sans coupure |
| T10 | Traversées : murs, plusieurs voitures, bouclier (NR-1 à NR-3) | compteurs « vehicle(s) / wall(s) » cohérents avec ce qui est vu |
| T11 | Mort dans l'eau avec un Railgun en réserve (NR-12), tir juste avant l'arrivée (NR-11) | pas de plantage, destructions équilibrées |
| T12 | `mirror_particles 1` | particules dans le rétroviseur ; vérifier aussi les bonus d'origine |
| T13 | IA : tirs des IA, Bolt d'origine d'une IA pendant un Railgun (NR-9) | dégâts du Bolt inchangés |
| T14 | Fluidité : course chargée en tirs | ni son haché ni à-coups (contention I-2) |
| T15 | LAN 2 machines, en dernier : On, Off, Railgun seul | noter ce que voit le client ; **aucune conclusion de validation sans cet essai** |

## Verdict de l'audit

**CORRECTIONS TERMINÉES — PRÊT POUR VALIDATION EN JEU**, pour le solo dans `Blur_test`.
Le LAN multi-machines reste à valider (T15).
