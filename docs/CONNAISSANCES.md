# Blur (PC, 2010) : base de connaissances

Tout ce qui a été découvert, avec le niveau de confiance. Règle : **ne jamais présenter une
hypothèse comme un fait**. Chaque entrée porte une étiquette :

- **Confirmé** : vérifié (en jeu, ou sur toutes les données, avec un test reproductible)
- **Fort** : très probable, une seule vérification indirecte
- **Hypothèse** : piste à valider

Dernière mise à jour : 2026-11-17.

---

## 1. Règles du projet

- **Ne jamais modifier les fichiers d'origine** du jeu installé dans
  `C:\Program Files (x86)\Activision\Blur(TM)` : l'utilisateur joue en ligne via AMAX
  (amax-emu.com). Les tests de mods se font sur une **copie** du dossier du jeu.
- Les outils mémoire sont en **lecture seule** (aucune écriture dans le processus).
- **Blur se met en pause quand sa fenêtre perd le focus.** Tout enregistrement mémoire doit
  attendre que le jeu reprenne (voir `blur_live.py record`).
- Aucun fichier du jeu dans ce dépôt (exe, fichiers extraits, enregistrements mémoire).

## 2. Environnement

| Élément | Emplacement |
|---|---|
| Jeu installé | `C:\Program Files (x86)\Activision\Blur(TM)` |
| Outils (ce dépôt) | `C:\Users\sanqu\Jeux_WII\blur_tools` |
| Données extraites (hors dépôt) | `C:\Users\sanqu\Jeux_WII\blur_extracted` |
| Projet Ghidra | `C:\Appli\ghidra\projects\Blur` (copie de `Blur.exe` : le `.bat` de Ghidra casse sur « (TM) ») |
| Script de décompilation | `C:\Appli\ghidra\scripts\Decomp.java` (arguments : fichier de sortie, puis adresses) |

Décompiler une fonction (projet en lecture seule, sans réanalyse) :

```
analyzeHeadless.bat C:\Appli\ghidra\projects\Blur Blur -process Blur.exe -noanalysis -readOnly
  -scriptPath C:\Appli\ghidra\scripts -postScript Decomp.java C:\chemin\sortie.c 0xADRESSE
```

### Exécutables

- `Blur.exe` (13,7 Mo, compilé en mai 2010) : **non protégé**, idéal pour Ghidra. Base 0x400000,
  `.text` RVA 0x1000 (fichier 0x400), `.rdata` RVA 0xA53000 (fichier 0xA51E00), `.data` RVA 0xB6C000
  (fichier 0xB6A000). **Confirmé.**
- `Blur_debug.exe` (28,9 Mo) : malgré son nom, ce n'est **pas** une version de débogage. C'est la
  même chose plus une section protégée `.8thSin` (point d'entrée dedans). **Confirmé.**

### AMAX (jeu en ligne)

- `d3d9.dll` (proxy), `amax/dlls/lua_hooks.asi` (blur-lua-loader de tobii-dev, en Rust) lance
  `amax/init.lua`, puis les plugins listés dans `amax/plugins/plugins.lua`.
- API exposée minimale : `print_api`, `BlurAPI.set_fps`, et le rappel `M.GoScreen(screen)` avec les
  noms d'écrans Lua du jeu (`Ingame\Hud.lua`…).
- `amax/config/amax-redirect.cfg` redirige les serveurs Demonware vers amax-emu.com.
- `d3d9.dll` charge **tous** les modules de `amax/dlls` : `lua_hooks.asi` (Lua), `amax_auth.asi` (connexion
  AMAX), `amax_pfp.dll`, `blur_rpc.dll` (Discord). **Confirmé** (chaînes).
- Plugins actifs : `resprays`, `laps` (tours jusqu'à 99 pour l'hôte ; intercepte `GetCustomRaceRoutes`),
  `block_popups`, **`solo`** (« race alone in LAN » : intercepte `MpLobby_HostCanPressStart`, d'où la touche
  F1 pour lancer seul une partie perso en réseau local), `fps`, `revs`. Sans AMAX, **pas de partie perso en
  solo**. Le chemin pour lancer un circuit : Online → Local Network → Custom Game → Game Settings (Lieu, Circuit).
- `Amax.*` côté Lua est l'espace de noms du **jeu** (nom de code « amax » de Bizarre Creations), pas du serveur AMAX.

---

## 3. Formats de fichiers

### 3.1 `.pak` (« 2KAP ») : **Confirmé** — outil `blurpak.py`

- En-tête `2KAP`, pages de 0x800 octets.
- Page 1 : u32 taille, puis table des chemins séparés par des NUL, XOR avec la clé de 14 octets
  ``xVXo40j3@$%\%` `` (indice de clé `(i+1) % 14`).
- Entrées de 40 octets (64 avec empreinte dans `gamedata*.pak`) :
  `[hash, nameOfs, dirOfs, usize, crc, ?, startPage, flags, hash2, csize]`.
- Données à `startPage*0x800` : boot/root = blocs deflate ; gamedata = flux zlib ; root_streaming = brut.
- `shaders-speed.pak` (version 1) : non décodé.
- Le jeu vérifie des signatures RSA (`.sig`) sur les paks. Fichiers en clair : seulement pour
  les fichiers absents du pak, voir 3.1 bis (**Confirmé**).

### 3.1 bis Chargement des fichiers (« LogicalFs ») : **Confirmé** (Process Monitor, 2026-10-19)

- **Le pak passe avant le dossier.** Le jeu ne cherche `<jeu>\gamedata\<chemin>` en clair que pour un fichier
  **absent** de `gamedata.pak` (vu : `gamedata\xt\loc\racebookscripts\pressday.loc` et
  `gamedata\levels\showroom\showroom.aid` → PATH NOT FOUND). Un fichier présent dans le pak n'est jamais
  remplacé par un fichier en clair.
- Donc : un fichier **nouveau** (ex. `jpn_mharuna_7.aid`) peut être posé en clair ; pour **modifier** un fichier
  existant (`amax.bin`, `multiplayer.bin`, `actorpack.xt`), il faut retirer le pak et tout poser en clair
  (« unpacked files » de la commu), ou reconstruire le pak.
- **Vérifié en jeu** : `cache\gamedata.pak` + `.sig` renommés en `.off` dans la copie, les 588 fichiers posés en
  clair dans `<jeu>\gamedata\` → le jeu démarre, aucun pak gamedata ouvert, et le menu course perso compte
  **31 routes** dont `JPN_MHaruna_7` (Index 3, `LocString` « Ascent ») : la route ajoutée et ses références
  par hash (`0xFFFF0001..3`) sont résolues. Le `.sig` n'empêche pas de démarrer sans le pak.
- **Grille de départ (essai 2026-10-19)** : avec nos listes clonées (`#67`, `#68`) bien chargées et bien
  référencées par la route, les voitures sont **parties de la grille d'origine** (en haut), puis ont fini dans le
  lac du sommet. Hypothèse (**Fort**) : les acteurs sont retrouvés par `SerialisableUid`, et nos clones gardaient
  ceux de l'original. Dans un pack, un `SerialisableUid` identifie un acteur ; les autres occurrences sont des
  **références** (ex. `HandOfGodEntry.VehicleMessage.ResetPositionActor` → l'acteur de sortie). Correctif :
  nouveaux uids (`0xB1E00000+`) pour les 56 acteurs clonés, références internes conservées. À vérifier en jeu.
- **2e course (uids corrigés)** : le joueur apparaît bien sur notre grille du bas (1324, 510, −3355), puis tombe
  à travers la route en boucle (réapparition, chute). Cause (**Fort**) : `RouteNumber` choisit le bloc `Route`
  de `level.levelphysics` (collision de la route) ; Haruna n'a que les blocs 0 (vide) et 1. Avec 7, aucune
  collision de route. Le `.aid` est trouvé par le **nom** de la route
  (`.\gamedata\levels\<ville>\<Nom>.aid`, `0xBBDD80`), donc `RouteNumber = 1` garde notre piste inversée.
- **3e course (RouteNumber 1)** : la collision de route est là (2 voitures tiennent sur la grille), mais
  (a) la grille d'origine est décentrée (fraction 0,72 à 1,13 d'une route de 36 m) : recopiée en bas sur 20 m,
  une colonne était hors route (−12 m pour ±9,8 m) ; (b) la **collision s'arrête ~250 m après l'ancienne
  arrivée** (vers 13 780 m du tracé d'origine) : la place la plus en arrière tombait. Correctif dans
  `gridreverse.py` : grille centrée et resserrée (`MAX_BEHIND` = 219 m derrière la ligne, 1re rangée gardée).
- **Caméras d'intro (2026-11-02)** : `Route.VistaCameraSequence` (survol, 4,5 s) puis `PackCameraSequenceMP`
  (plan de grille en multi / course perso, 3,5 s ; `PackCameraSequence` en solo) → `AnimatedCameraSequence`
  {Animation, StageTime} → `CycleResourceDef` → `root.pak animations/cameras/<nom>.cycle`, en coordonnées monde.
  `camcycle.py` les lit (format décrit par Map Builder) : **99 fichiers sur 171** ; les 72 autres (`pack_am1`,
  `pack_bri1`…) ont une autre disposition, non lue. **Les routes inversées gardent les caméras de l'original** : sur
  Manhattan View Reverse (Dumbo 2R), le plan de grille filme une route vide, car la grille a bougé (vu dans Reverse
  Studio, à confirmer en jeu). Correctif possible : écrire nos propres `.cycle` (`write_cycle` de Map Builder).
- **Hauteur d'un nœud `.aid` (2026-11-02, Confirmé hors jeu)** : le `y` d'un nœud vaut son `ylow` (bas d'un volume
  `ylow`..`yhigh`), pas la hauteur du bitume. Écart médian des places de grille au-dessus du nœud le plus proche :
  Barcelona Oval 1R 3,2 m, Brighton 1R 7,1 m, Dumbo 2R 8,1 m, Haruna 7 14,4 m. Reverse Studio remonte la route de
  cet écart pour l'affichage (hauteur estimée).
- **Relevé en roulant (Descent complète, `trackrec.py`, 2026-10-19)** : **le nœud d'un `.aid` est un BORD de la
  route**, pas son centre. Position du joueur rapportée à la largeur : 0,04 à 0,95 (médiane 0,50) sur 13,5 km.
  Point d'une ligne en XZ = `(x, z) + latéral2D × frac × largeur`. **Confirmé** (1 765 points). L'ancienne formule
  `(frac − 0,5)` était fausse : elle n'avait été vérifiée que sur les hauteurs. Le vecteur à +24 a la même
  direction XZ que +16 mais une grosse composante y (0,8) : ce n'est pas un décalage latéral utilisable.
  Conséquences : l'inversion doit déplacer le nœud au bord opposé (`aidreverse.py` corrigé ; sinon les lignes
  des IA sont symétriques, hors de la route : les IA « allaient tout droit ») ; la grille doit se placer avec ce
  modèle. Fond d'Haruna : murs invisibles de 0 à ~19 m, mur du fond vers 13 760 m du tracé, sol à +13 à +14 m
  au-dessus des nœuds.
- **Haruna montée jouable (2026-10-19)** : départ en bas, IA qui suivent la route, bonus en place, pas de
  chute. Seul défaut vu : texte d'arrivée trop loin. Règle mesurée sur l'original : un texte `Start_Text_*` est
  posé **juste après le premier nœud de sa porte** (Start : +20 m, Finish : +4 m), au milieu de la route.
  Recopiés tels quels, nos textes étaient ~90 m après le début des portes ; corrigé dans `gridreverse.py`.
- **Mesurer sur l'axe central** : le nœud est un bord, et le bord ne fait pas la même longueur dans les deux sens
  (écarts jusqu'à ~75 m en bas d'Haruna). `gridreverse.py` travaille sur `nœud + latéral × largeur / 2`
  (13 975 m dans les deux sens). Sur l'original : grille solo 4 m avant la porte Start, grille multi **124 m**
  avant, texte « Start » 16 m après la porte, texte « Finish » au début de la porte Finish. En sens inverse,
  l'arrivée se déclenche ~77 m dans la porte (retour joueur), et le texte y est placé (`FINISH_TEXT_AFTER`).
- **Grille utilisée en course perso (2026-10-26, Confirmé)** : la liste `MultiplayerActorLists` de la route (les
  voitures tombées sur City Breach R, Highland Charge R et Stormdrain Surge R partaient toutes des places de cette
  liste, à moins de 0,7 m près). Les hauteurs et largeurs des `.aid` ne suffisent pas à poser une grille : Highland
  Charge R était ~80 m sous la route, Stormdrain Surge R 10 à 26 m à côté. **Méthode** : rouler la route d'origine
  avec `trackrec.py --all` (20 voitures sur toute la largeur), garder les voitures en mouvement (`kmh > 5` : des
  voitures garées avant l'apparition faussent la mesure ; les courses inversées contiennent aussi les chutes),
  `blur_extracted/ground/<route>.csv`, puis `gridreverse` (clé `ground`) garde chaque place dans la largeur roulée
  (marge 1,5 m) à la hauteur roulée + 0,3 m (grilles qui marchent : +0,1 à +0,3). Attention : plusieurs niveaux ont
  des coordonnées qui se recouvrent ; une course s'attribue à un niveau par la distance médiane à son `.aid`.
- **Lignes peintes d'Haruna** (arrêt dessus en Descent, `trackrec.py`, 2026-10-19) : départ (−2474,1 ; 1051,0 ;
  −1305,1) = 547,6 m de l'axe central, **exactement** le texte « Start » d'origine ; arrivée (1112,4 ; 524,5 ;
  −3071,2) = 13 439 m, au début de la porte Finish (13 443). **Confirmé.** Ascent : textes posés sur ces lignes
  (inversées), première rangée 20 m derrière la ligne de départ (comme la grille solo d'origine).
- **Une course démarre / finit au premier nœud de sa porte** (**Fort**) : original, porte Start 16 m avant la ligne
  peinte, porte Finish 4 m après ; inversées telles quelles, les portes commençaient ~92 m avant les lignes et
  l'arrivée se déclenchait avant le texte (vu en jeu). `aidreverse.move_gate` fait glisser une porte le long de
  la route (même nombre de nœuds, même largeur, centrée) et rattache ses références de la table de logique par
  géométrie (la table pointe aussi vers les nœuds de porte : 84 réf. Start, 28 Finish sur Haruna). À vérifier
  en jeu.
- **Encodeur DXT1** (`blurbpr.dxt1`) : axe principal des couleurs + moindres carrés ; ~40 % d'erreur en moins que
  Pillow sur le symbole néon (Pillow donnait un halo pixélisé en jeu).
- **Routes : point à point ou boucle** (`.aid`) : **Haruna est la seule route point à point** (Main type 0, portes
  Start 0x02 + Finish 0x04). Les 32 autres sont des **boucles** (bloc de course type 0x01, une seule porte Start qui sert
  de départ et d'arrivée, logique 0x21) ; presque toutes ont des jonctions. Sans jonction : `uk_brighton_1`,
  `uk_brighton_5`, `usa_la_downtown_multiplayer_figureof8`. Une jonction : `jpn_tokyo_shutoko_2`,
  `uk_london_hackney_2` / `_4`, `usa_la_downtown_3` / `_4`, `usa_sanfran_russianhill_1`. Les noms de sections varient
  (`mainLoop`, `START`, `Start_line`…) : `aidreverse.roles` les reconnaît par les bits de type.
- **Brighton 1 d'origine** (axe central) : porte Start à 1 036 m, les 4 textes sur la ligne à 1 040 m, grille solo
  (`#27`) de 664 à 996 m. La liste multi (`#97`) a sa grille, mais nommée **`NewStartPosition0..19`** : une place de
  départ se reconnaît à son **type** (champ `StartNumber`), pas à son nom (filtrées par nom, elles restaient sur
  la grille d'origine, dans l'ancien sens : vu en jeu).
- **Textes inutilisés « Reverse »** (`cityandroutenames.loc`) : `CRN_ROUTE_1_REVERSE` « Route 1 Reverse » / « Route 1
  Miroir », `CRN_ROUTE_2_REVERSE`, `CRN_TOKYO_SHUTOKO_R1` « Tokyo Shutoko Reverse 1 » ; aussi `RBC_REVERSED`
  « reversed » / « miroir ». **Les développeurs avaient prévu des routes inversées.**
- `.bpr` : avec la bonne lecture, **les 6 doublons ont des images identiques** → 6 emplacements libres pour les
  images des routes inversées (noms d'au plus 11, 14, 19, 22, 23, 25 caractères).
- **IA en course perso (LAN)** : réglage « Max AI » (`MP_CUSTOM_RACE_AIPADDING`, l'« AI padding » du jeu de base,
  pas d'AMAX), jusqu'à 18 (= 20 voitures − 2 joueurs supposés). Puis le jeu limite à `MultiplayerConfig.max_ai_per_console`
  IA **par joueur** (4 : seul = 4 IA, 2 joueurs = 8, 3 = 12 ; texte `MP_CRHELP_AIPADDING`). Mod : 19 →
  **18 IA seul, confirmé en jeu**.
  Aussi : `ai_padding_limit` = 10 (rôle inconnu), `number_of_ai_players` = [19, 8, 5, 4] (écran partagé 1 à 4
  joueurs ?), 20 `ai_characters`. `GetCustomRaceLimits` (0xC60140) ne renvoie que max_laps, max_time, time_step.
  **20 voitures est une limite du moteur** (20 places de départ, 20 colonnes de difficulté, classement à 20 cases).
  **Testé en jeu** : menu et `max_ai_per_console` à 49 → le jeu coupe à 20 voitures, sans planter (plafond fixe dans le code).
- **Scripts des menus et du HUD** : dans `Blur.exe`, archive **`BZUI`** (après la chaîne de révision du build) :
  gros-boutiste, u32 nombre (144), puis 144 × (u32 nom, u32 données, u32 taille compressée, u32 taille), table des
  noms, données (positions comptées depuis la table des noms) ; chaque script = flux zlib d'un chunk Lua 5.1
  compilé (petit-boutiste). **Confirmé** (`blurui.py` extrait les 144, `luadis.py` les désassemble).
- **Plafond « Max AI » = 18** : constante du script `Screens\Multiplayer\Shared\MpCustomRaceAdvanced.lua`,
  `for i = 2, 18 do UIButtons.AddItem(GUI.ai_padding_id, i, "GAME_NUM_" .. i, true) end`. Sans toucher l'exe :
  plugin AMAX `ai19` (dans `mod_static/`) qui enveloppe `UIButtons.AddItem` et ajoute 19 après 18. **Confirmé en jeu :
  19 IA, 20 voitures.**
- **Mode photo bloqué en écran partagé et en course réseau** (2026-11-27, lu dans `Screens\Ingame\Paused.lua`, Init) :
  si `IsSplitScreen()`, `UIEnums.RwGameBranch.Photo` va dans `GUI.locked_table` puis `UIButtons.ChangeText(..., UIText.MP_SS_RETRY)` ;
  sinon si `IsNetworkRace()`, Photo et Retry sont verrouillés. `PhotoMode.lua` ne teste pas l'écran partagé (caméra
  native `StartPhotoCam`). Dans tous les cas, Init appelle ensuite `NetRace.CanReturnPlayersToLobby()` (seul
  `Paused.lua` s'en sert). Plugin `photoss` v0.2 (`mod_static`) : enveloppe cet appel et retire Photo de
  `GUI.locked_table` (Retry reste verrouillé) : photo en écran partagé **et en LAN** (le jeu continue derrière).
  **Construit, pas testé en jeu** (caméra avec deux vues, et pendant une course réseau qui tourne).
- **Limites de la caméra photo** (2026-11-27, code source `amax/game/Game/AmaxCam/PhotoCamera2.cpp`) : variables
  debug `Camera2.PhotoCamera2.*` : `RangeRadius` 10 m (cylindre autour de la voiture), `HeightLimit` 4 m au-dessus
  du sol, `CameraRadius` 0,5 m (sphère de collision avec le décor), `MoveSpeed` 12, `VerticalSpeed` 4, `FovMin/Max`
  30 / 80. Les 13 noms sont dans `Blur.exe` (variables compilées). `Debug::Float::SetValue` ne bride pas à la plage.
- **`debug_values.xml`** : `Framework::LoadDebugVars` lit `User\debug_values.xml` puis `debug_values.xml`, une ligne
  par variable `<Variable name="..." type="float" value="..." />` (format de `SaveDebugVars`). Appelé par
  `Debug::NetworkStart()` (si `GAMESYS_USE_DEBUGVARS`) : **on ne sait pas si le jeu vendu le fait** (les deux noms
  de fichier sont dans l'exe). Essai 2026-11-27 : `edits/debug_values/photo_drone.xml` copié à la racine de
  Blur_test (rayon 5000, hauteur 500, vitesses 30 / 15, FOV max 120). Repli si rien ne change : la DLL `natif`
  écrit la valeur dans l'objet `Debug::Float` (nom → objet par la liste chaînée des variables).
  - **Résultat en jeu : `debug_values.xml` ignoré** (limite inchangée). Le jeu vendu ne charge pas ce fichier.
  - Objets dans `Blur.exe` (base fixe 0x400000, `.data`) : trouvés par `push <nom>` / `mov ecx, <objet>` / `call
    0x4F6BE0` (constructeur `Float`). `Float` : +0x00 vtable `0xE83B68`, +0x0C nom, +0x24 valeur, +0x28 défaut.
    `MoveSpeed` 0x111B8C8, `VerticalSpeed` 0x111B900, `HeightLimit` 0x111B938, `FovMin` 0x111BA40, `FovMax`
    0x111BA78, `RangeRadius` 0x111BAB0, `CameraRadius` 0x111BB48 ; la caméra lit +0x24 (ex. 0x4103BE). **Fort.**
  - `natif/photocam/` : DLL autonome (`amax\dlls`, comme `b2gravity`) : attend que les objets soient construits
    (vtable + nom vérifiés, rien d'écrit sur un autre exe), puis écrit les valeurs de `photocam.txt`. Journal
    `photocam.log`. **Confirmé en jeu (2026-11-27)** : la caméra photo va loin et haut (seuls les murs invisibles
    du circuit l'arrêtent : `CameraRadius`, collision avec le décor).
- **Caméras de debug** (code source `CameraSwitcher.cpp`, `UserControls.cpp`) : `Framework::g_DebugKeyCombos`
  (`GameSys.Debug.KeyCombos`, faux en version finale ; `Debug::Bool` 0x11AA868, vtable 0xE83B80, octet +0x24,
  lu en 0x40B623 / 0x40B677 / 0x49BDD8 / 0x850CA6). Vrai : manette Back + LB = FlyCamera on / off, Back + RB ou
  **F9** = menu des caméras (Fly, Fixed, RelativeFly, Tv…), **F10** gel, **F11** menu debug ; FlyCamera au
  clavier W/A/S/D + souris, Shift rapide, Ctrl lent, manette Y = image clé. `Camera2.CameraChoice` (Enum
  0x111B378) = caméra choisie. `photocam.dll` met `DebugKeyCombos=1`. **En jeu (2026-11-27)** : F10 (gel) marche ;
  F9 dans le mode photo ouvre le panneau des effets (touche du mode photo sur PC), pas le menu des caméras.
  - Bascule de l'exe vendu (0x40B6E0, bouton 0x16 = Back + LB) : `[0x111B3A0]` (`CameraChoice`, Enum vtable
    0xE66980, valeur +0x28) passe de 1 (caméra de jeu) à 0x326 = 806 (`Cam2::E_FlyCamera`) et inversement ; le
    sélecteur appelle ensuite `SetType`. `photocam.dll` fait la même bascule sur **F8** (`DroneKey`, code de
    touche virtuelle, fenêtre de Blur au premier plan). **En jeu : la valeur change (journal) mais la caméra
    reste la même** : le jeu vendu n'applique plus ce choix. Piste FlyCamera abandonnée.
- **`C_PhotoCamera2::TimeStep` dans l'exe** (0x411540..0x411AA7, `edi` = caméra, `[ebp+8]` = pas, 1/60 s ; `OnUpdate`
  fait 2 pas de 1/60 par image, quelle que soit la fréquence) : champs +0x2C position, +0x38 et +0x48 orientation
  (quaternion x y z w, les deux écrits), +0x58 FOV (rad), +0xB4..+0xBC commande de déplacement (x, -, z), +0xC0
  lacet, +0xC4 tangage, +0xC8 roulis, +0xCC zoom, +0xD0 montée, +0xD8 vitesse. Appels : 0x410D40 `UpdatePhantom`
  (site 0x4119F2, juste après la dernière écriture de vitesse), 0x410ED0 `HeightConstraint`, 0x410340
  `RangeConstraint`, 0x40F7C0 `RenderContacts`, 0x40F870 `ProcessContacts`, puis 0x411A13 intégration de la
  position, 0x410720 `GroundBelow` (la caméra ne bouge que s'il y a un sol dessous). **Fort** (désassemblage +
  code source).
- **Drone FPV** (`photocam.dll`, 2026-11-27, **construit, pas testé en jeu**) : crochet A (0x4119F2) = physique du
  drone (poussée selon l'axe haut du drone, gravité, traînée linéaire, rotations acro locales, caméra inclinée
  de `CamTilt`, FOV `DroneFov`) écrite dans la vitesse et l'orientation ; crochet B (0x411A13) = vitesse relue après
  les collisions du jeu (rebond `Bounce`, crash au-delà de `CrashSpeed` : moteurs coupés `CrashTime` s). Pas réel
  mesuré (moyenne des écarts entre appels), vitesse remise à l'échelle du pas du jeu. Commandes = celles que le
  jeu lit pour la caméra photo, en Mode 2 : stick gauche haut / bas = gaz (centre = vol stationnaire), gauche /
  droite = lacet ; stick droit = tangage / roulis ; au clavier les touches de déplacement de la caméra photo et la
  souris. Sens à régler en jeu (`Sign*`). F8 = drone / caméra photo normale. Journal : vitesse, hauteur, gaz,
  valeurs max des commandes toutes les 2 s.
  - **1er vol (2026-11-27, Confirmé : ça vole, « assez bordélique »)** : journal = toutes les commandes clavier et
    souris arrivent à 0 ou 1 (souris saturée par le jeu), 13 crashs à 45-70 km/h perdus (seuil 43 km/h trop bas),
    pointes à 238 km/h, pas réel 1/120 s (60 i/s, 2 pas par image). Ajouts : lissage des commandes (`Smooth`),
    mode stabilisé par défaut (`Acro=0` : inclinaison demandée jusqu'à `MaxAngle`, retour à plat, cap tenu à part),
    F7 = angle / acro, `CrashSpeed` 20 m/s, rotations acro 300 / 350 / 180 °/s. À réessayer.
  - **Convention du quaternion de caméra (Fort, 0x4117E5..0x4119B4 transcrit à la main)** : le jeu construit la
    matrice standard R(q) (Hamilton, x y z w) puis déplace par Rᵀ · commande : un vecteur local v va au monde par
    conj(q) v q (axes locaux : x droite, y haut, z avant, d'après les commandes de la caméra photo). La 1re version
    du drone utilisait q v q* : poussée et vue divergeaient dès l'inclinaison (« comme dans une sphère »,
    utilisateur). Corrigé : le drone échange conj(corps) avec le jeu.
  - Commandes lues par la DLL : clavier Z / S tangage, Q / D roulis, A / E lacet, Espace / Maj gaz (rien =
    stationnaire), souris x (entrée de visée photo du jeu) = lacet ; manette XInput Mode 2.
  - **En jeu (2026-11-27)** : « c'est mieux ». Espace prend la photo dans le mode photo (Entrée aussi, Ctrl = effets,
    Échap = retour) : gaz passés sur R / F. Caméra trop levée à l'arrêt : `CamTilt` (25°) seulement en acro,
    `CamTiltAngle` 0° en mode stabilisé.
  - **Touche G = course ↔ drone (2026-11-27, construit, pas testé en jeu)** : d'après `Paused.lua` (source), la pause
    ouvre le mode photo par `UIScreen.SetNextScreen("Ingame\PhotoMode.lua")` (son Init envoie `Pause` et
    `Amax.StartPhotoCam`) et reprend la course par `GoScreen("Ingame\HUD.lua")`, puis à sa fin
    `Amax.SendMessage(GameFlowMessage.UnPause)` et `Camera_UseInGame()`. Plugin `photoss` v0.4 : `CMN_G` depuis le
    HUD = `GoScreen` vers le mode photo ; depuis le mode photo = retour au HUD puis, 2 images plus tard, UnPause +
    `Camera_UseInGame`. `photocam.dll` arme le drone sur la même touche hors mode photo ; la photo du menu pause
    redevient normale (`Drone=0`) une fois le mode photo fermé.
  - Constaté (utilisateur, 2026-11-27) : en LAN la course continue pendant le mode photo (sauf F10).
  - **Pilote automatique (2026-11-27, construit, pas testé en jeu)** : T = voiture suivante de la liste de course
    (celle de `b2gravity` : `[[[[0x11AA04C]+0xC90]+0x30]+0xA10]`, 0 = joueur ; position +0x130, vitesse +0x13C, AZ
    +0xE4), Y = mode (manuel, poursuite, orbite, survol). Le point visé (derrière / autour / au-dessus) donne une
    vitesse voulue (celle de la voiture + rappel `AutoKp`), d'où la poussée et l'inclinaison nécessaires
    (`AutoKv`, inclinaison max `AutoMaxTilt`) ; le corps du drone s'y oriente (`AutoLevel`), la même physique vole.
    Caméra : visée sur la voiture, une part de l'inclinaison du drone en roulis (`BankCam`). Toute touche du drone
    ou stick = retour au manuel. `natif/photocam/test_drone.c` : 17 vérifications des quaternions et des sens.
  - **v2 (2026-11-27, demandes de l'utilisateur, pas testé en jeu)** : Y parcourt seulement les modes automatiques
    (poursuite, poursuite basse, côté, devant, orbite, survol, spectateur qui garde sa place) ; le manuel revient
    par une touche du drone. Les poursuites suivent la **trace de la voiture** (un point tous les 0,5 m, 1024
    points, remise à zéro sur un saut > 150 m) : le point visé est à `ChaseDist` m en arrière le long du chemin
    pris (pas de virage coupé à travers un mur, suit les dérapages). Pilote auto plus puissant pour les voitures
    lancées : `AutoThrust` 5 g, `AutoDrag` 0,1, inclinaison 70°. Test : 20 vérifications (trace comprise).
    Stabilisé ↔ acro (« drone normal / pro ») : F7.
- **Essai des reverses du pack LAN (utilisateur, 2026-11-27)** : spawn et IA bons partout sauf :
  - City Breach (Oval 1 R) : un chemin pas pris = `AltTwo`, jonction partant d'`AltOne` (retirée par prudence) ;
    ses deux bouts sont à 8 m / 1 m de la boucle : rattaché à la boucle (`SUB_BRANCH_M` 15 m ; River `avoidone`
    23 m et Sausalito 2 `EdgeRoute` 37 m restent retirés). Inversion vérifiée hors jeu.
  - Speedway (Oval 2 R) : un chemin possible pas pris, les IA tentent un chemin impossible ; The Money Run
    (Downtown 1 R) : un chemin secondaire pas utilisé. Identifiés sur les cartes (`captures/reverse_ia/`) :
    Speedway `AltTwo` = saut infranchissable à l'envers (retiré, `ROUTE_DROP`) ; Speedway `AltOne` et Money Run
    `AltRoute` jamais pris : leurs jonctions ont la règle 9 fermée au départ (source `AI_Amax.cpp` : règle 9 =
    état (1 ouvert / 0 fermé), nombre de voitures, durée de remise à zéro ; l'évaluation n'est pas dans la
    source). À l'envers elles ne s'ouvrent pas ; règle retirée (drapeaux 0x40, `OPEN_JUNCTIONS`) : toujours
    ouvertes, comme les jonctions sans règle (prises, ex. City Breach).
  - Build `reverse_studio14` (`--lan`) installé dans Blur_test (sauvegardes `.avant_lan14`), `lan_pack/files` rempli
    (`photoss` exclu du pack). À réessayer en jeu avant le zip.
  - City Breach R (utilisateur, sur la carte) : `AltTwo` retiré finalement, `AltOne` / `AltThree` / `AltFour` /
    `AltFive` toujours ouverts (seule `JunctionThree` avait une règle 9). Build `reverse_studio15`. Installé dans Blur_test,
    `lan_pack/files` rempli (76 fichiers, `aimods.dll` + licence de Md compris). À tester en jeu avant le zip.
  - New York : Brooklyn Tour (Dumbo 3) se joue à l'envers **sans rien ajouter** (sa rampe n'est pas utile),
    Manhattan View (Dumbo 2) non. Pack LAN : `USA_NY_Dumbo_3R` sans objet (`LAN_NO_OBJECTS`, raccourcis rendus),
    `USA_NY_Dumbo2R` retirée (`LAN_EXCLUDE`).
  - **v3, disposition de l'utilisateur (2026-11-27, pas testée en jeu)** : une touche = une action. Y = modes de
    suivi on / off ; pendant ce temps 1..9, 0 (rangée du haut, AZERTY & é " ' ( - è _ ç à) = mode, et les touches de
    vol règlent le mode en direct : Z / S distance, R / F hauteur, Q / D décalage (orbite, spirale : vitesse),
    A / E zoom (FOV). Valeurs gardées par mode dans `photocam_modes.txt` (écrit au relâchement). 10 modes :
    poursuite, poursuite basse, côté, devant, orbite, survol, spectateur, embarquée (pare-chocs, regarde où va la
    voiture, rappel x4), spirale (orbite dont rayon et hauteur respirent), duel (cadre la voiture et sa rivale la
    plus proche à < 150 m). `musicctl` : ç / à (morceau suivant) ignorées en mode photo.
  - Embarquée : « du mal à arriver sur la position du véhicule » (physique de vol en retard). Elle est maintenant
    fixée sur la voiture : point calculé dans le repère de la voiture (AY +0xD8 haut, AZ +0xE4 avant, droite
    refaite par haut x avant), position et vitesse de la voiture écrites à chaque pas, pas de rebond ni de crash,
    caméra dans les axes de la voiture (pentes, roulis), 3,4° vers le bas.
  - Confirmé en jeu (embarquée). Retour : chaque changement de mode « téléporte » la caméra (visée et zoom
    différents). Transitions (`Transition`, 0,8 s) : à un changement de mode, de voiture ou manuel ↔ suivi, la
    caméra (orientation), le zoom et la place de l'embarquée glissent depuis la dernière image vers les nouveaux
    (part 2·dt / temps restant : départ vif, arrivée douce).
  - Suppr (`ResetKey`) = réglages en direct du suivi en cours remis aux valeurs d'origine (table du code, copiée
    avant la lecture de `photocam_modes.txt`), Maj + Suppr = tous les suivis ; enregistré, transition. Retour
    arrière évité : c'est « retour » (`MenuCancel`) dans les menus du jeu.
  - **Classement (2026-11-27, construit, pas testé en jeu)** : `VLC_NewScoring::GetVehicleIndexAtRacePosition`
    (source) lit `C_MpResults` quand la partie n'est pas locale (LAN, en ligne), sinon la `mRacePosition` de chaque
    acteur logique (offset non trouvé : les messages de `RLRacePositionController` ne sont plus dans l'exe).
    `C_MpResults` = objet fixe 0x12260A8 (tous les appels de 0xBBD420 / 0xBBD460 font `mov ecx, 0x12260A8`) :
    20 cases de 0xD4 à +0x10C8, case p-1 = place p, octet +0x10C9 = index de voiture. `photocam.dll` : O / L = voiture
    une place devant / derrière, P = le 1er (portable sans Début / Page : lettres), T = sa propre voiture ; table vérifiée (chaque
    voiture une fois), sinon ordre de la liste et message `no race order` au journal.
    **Confirmé en LAN (2026-11-27)** : `race order: place 19 = car 1`, puis 18, 17.
  - **Suivi v4, mouvement « cinéma » (2026-11-27, pas testé en jeu)** : essai précédent = rebonds, trop lent, murs,
    basculements (journal : 13 crashs à 95-133 km/h perdus, pointes à 490 km/h : le pilote à poussée limitée
    prenait du retard puis dépassait). Les modes de suivi ne sont plus propulsés : ressort amorti critique vers
    la place visée, vitesse de repos = celle de la voiture (`Stiffness` 4/s), vitesse bornée à 150 m/s ;
    inclinaison du drone = accélération lissée sur 0,3 s, au plus `FollowTilt` 30° ; caméra = 25 % du roulis
    (`BankCam`). Collisions en suivi : annulées (`FollowCollision=0`, la caméra traverse les murs) ou glissement
    (=1), jamais de rebond ni de crash. Le pilotage manuel garde la vraie physique.
  - **Son coupé en drone** (utilisateur, 2026-11-27) : `PhotoMode.lua` Init envoie `GameFlowMessage.Pause`, qui
    coupe le son même en LAN (la course, elle, continue). `photoss` v0.5 : drone ouvert par G → `UnPause` 3 images
    plus tard (si l'écran est toujours le mode photo). Pas testé : effets possibles d'UnPause dans le mode photo
    (commandes de la voiture, course solo qui reprend derrière le drone).
  - **Sauts en boucle en suivi (2026-11-27)** : journal = drone noté à 720-795 km/h à hauteur fixe (135,2). Cause :
    `TimeStep` ne déplace la caméra que si `GroundBelow` (0x410720) trouve un sol sous le nouveau point ; en
    traversant le décor il n'en trouve pas, la caméra se fige puis saute. Correctif : en suivi sans collision la
    DLL écrit elle-même la position (+0x2C) et donne une vitesse nulle au jeu. Visée lissée (prédite avec la
    vitesse de la voiture, écarts amortis en 0,1 s). Pas testé en jeu.
  - Ensuite « des fois fluide, des fois saccadé ». Pas de temps : moyenne lissée remplacée par le temps réel exact
    de chaque appel (2 appels par image : le temps de l'image puis ~0), pour que le drone avance autant que les
    voitures quand la fréquence d'images change. Diagnostic au journal (toutes les 2 s) : nombre de changements
    des 4 copies de la position de la voiture suivie (+0x130, +0xF0, +0x1CC, +0x5B0) contre le nombre de pas de
    caméra ; la copie qui change à chaque image doit être celle de l'affichage. À lire après le prochain essai.
    **Lu (journal de Blur_test, 2026-11-28)** : 240 pas de caméra / 2 s (60 i/s) contre 110-120 changements des
    copies +0x130, +0xF0 et +0x5B0, pour le joueur et pour les IA (voitures 1 à 14) : **la position bouge à chaque
    image** ; +0x1CC parfois moins (copie secondaire). Les voitures calculées sur la machine ne saccadent donc pas.
    Les joueurs distants en ligne n'ont jamais été mesurés (voir « Voitures distantes en ligne »).
  - **Commandes séparées (2026-11-28, construit, pas testé en jeu)** : demande de l'utilisateur, piloter sa voiture à
    la manette pendant que le drone vole au clavier. Cause (source privée, `GameControls.cpp`) : Blur PC fusionne
    clavier, souris et manette dans un seul `C_GameInput` par joueur, lu par la voiture
    (`RaceLogicCore::SendControls`, coupée tant que la course est en pause : d'où l'`UnPause` de `photoss`), par
    les actions de menu de l'écran photo (manette A = photo, B = retour, Y = effets…) et par la caméra photo ; le
    drone lisait aussi la manette en XInput. Exe vendu (**Fort**, désassemblé) : `C_GameInput::Update` 0x8435A0
    (ecx = entrée ; +4 seuil, +8 boutons de 0x10 octets : +0 valeur, +8 arbre d'entrées, +0xC type d'appareil ;
    +0x10 nombre ; +0x14 axes de 8 octets : +0 valeur, +4 arbre ; +0x1C nombre), mise à jour d'un bouton 0x8431B0
    (thiscall, seuil). Feuilles : `C_ButtonInputFromDevice::GetValueAndDevice` 0x843C90 (vtable 0xEADDD8, case
    0xEADDDC) et `C_AxisInputFromDevice::GetValue` 0x843D50 (vtable 0xEADDE8, case 0xEADDEC) ; feuille +8 = appareil,
    appareil +0x34 = type (0 clavier, 1 souris, 2..5 manettes). Numéros de l'exe : boutons voiture 32..60
    (Throttle..UsePickupBackward), boutons de menu 61..80, axes voiture 10..12 (direction, direction numérique,
    tangage ; table 0xE65268), axes photo et menu 13..22. `photocam.dll` remplace `Update` par la même boucle (saut
    écrit en un seul bloc de 8 octets) et coupe, pendant le vol du drone seulement : clavier + souris pour la
    voiture, manettes pour les menus et la caméra photo ; le drone n'écoute plus la manette. Réglage `PadDrivesCar`
    (1 ; 0 = comme avant). Installé dans Blur_test (`photocam.dll.avant_split` = version d'avant).
    **Confirmé en jeu (utilisateur, 2026-11-28)** : ça marche ; saccades moins flagrantes, mais en très gros plan
    sur une carrosserie on voit encore de légers décalages.
  - **Gros plans (2026-11-28, construit, pas testé)** : la voiture avance par pas physiques entiers de 1/60 s (0, 1
    ou 2 par image, `CalcNumberOfSteps`), la caméra de suivi avançait au temps réel : quelques cm de tremblement
    relatif. La caméra reporte maintenant le déplacement réel de la voiture à chaque pas (position et visée) ; seul
    son propre écart est lissé (sauf « watch », caméra fixe).
  - **Noms des joueurs en drone (2026-11-28, construit, pas testé)** : les noms et barres de vie au-dessus des
    voitures sont le gadget `UIAiHud` (`AIHud_Main`, enfant de `2D_Intermediate`) de l'écran `HUD.lua` ; il les place
    avec la caméra réellement affichée (`GetPlayerCamera` = `DebugFeed(i).Live()`), fondu selon la distance à la
    caméra, sa propre voiture exclue. Le mode photo remplace `HUD.lua` : plus de noms. `photoss` v0.6 : G lance
    la caméra photo depuis le HUD (`Amax.StartPhotoCam`, sans le `Pause` de `PhotoMode.lua` : son et commandes
    gardés) et masque ce qui est à sa voiture : `GUI.safe_3d_ids` (HUD 3D : vitesse, carte, place, bonus) et, dans
    le 2D, `Mirror_Root`, `GUI.mp_fan_msg_root`, `mp_rank_up_ids.root`, `mp_challenge_complete_ids.root`,
    `jump_the_gun_standalone_ID` (noms présents dans le `HUD.lua` de l'exe). G à nouveau ou tout changement d'écran
    = `Amax.EndPhotoCam` + `Camera_UseInGame`. Les effets photo restent dans Pause → Photo. `DRONE_OVER_HUD=false`
    = ancien comportement.
  - **Caméra bonus, touche J (2026-11-28, idée de l'utilisateur, construit, pas testé)** : pendant un suivi, quand
    la voiture suivie tire un **shunt**, la caméra poursuit le missile puis suit la voiture touchée (la plus proche
    à moins de 30 m quand le missile disparaît ou passe à 4 m d'une voiture) ; un **shock** : regard vers le ciel
    (`SkyTime` 0,6 s, `SkyPitch` 70°), coupe derrière le premier (cible du shock), descente sur lui en `SkyDown`
    1,4 s, les dômes tombent devant lui. O / L / P / T coupent J. Exe (**Fort**) : `C_PickupShuntProjectile` vtable
    0xEE1518, case 0xEE1524 = `PostDelayInitialise` 0xBEB690 (au tir ; +0x20 index du tireur, matrice +0x5C,
    position +0x80, relue par `Update` 0xBF1F60) ; `C_ShockManager::RegisterShocks` 0xBAA530 (thiscall : tireur,
    cible), appelée en 0xBAB174, 0xBAB1C0, 0xBADD6D. Trouvés par les objets debug `Perks.Shunt.KillTime`
    (0x123C47C) et `Perks.ShockManager.NumShocks` (0x1222E20).
- **Voitures distantes en ligne (source privée, 2026-11-28, Fort pour le code, à mesurer en jeu)** : chaque machine
  envoie l'état de ses voitures toutes les 100 ms (`NET_VEHICLE_UPDATE_TIME`, `Multiplayer.VehicleUpdateFrequencyInMilliseconds`
  dans l'exe ; plus tôt sur un évènement) : 24 octets (position, orientation, vitesses, n° d'image physique depuis
  le départ) + commandes (gaz, frein, direction). Les voitures distantes sont **simulées sur place**
  (`CONTROL_TYPE_NETWORK`, `racingphysics/.../carnetworkphysics.cpp`, `networkupdate.cpp`, `car.cpp`) avec ces
  commandes, et un **ressort** (force + couple, bornés) les tire vers l'état reçu prolongé jusqu'à l'image
  courante ; la force s'éteint en 60 images de prédiction (`timeFactor`). Si l'écart dépasse **2,5 m** de côté
  (2,5 + v/20 m en long) ou 60° d'orientation : **téléportation** (`NetworkJump`). Horloge : images physiques de
  1/60 s comptées depuis le départ ; à la réception, l'horloge locale est **avancée d'un coup**
  (`PhysicsTimer::NetworkCatchUp`) si l'état reçu est en avance, d'après l'aller-retour mesuré. Pas de lissage
  d'affichage : la carrosserie est la physique. Explique les symptômes (« parkinson », téléportations, parfois
  fluide) : paquets en retard ou irréguliers (relais, perte) → prédiction longue puis correction brusque ; au-delà
  de 2,5 m → saut ; sauts d'horloge du rattrapage → toutes les voitures distantes extrapolées d'un coup. Les
  seuils de saut ne sont pas des variables dans l'exe vendu (constantes) ; `RunCatchUp`, `CarNetworkJumpToPredicted`,
  `ResetRoundTrip`, `UseShortestSlerp` et `PatchAroundDeath` en sont. Physique : pas fixes de 1/60 s accumulés sur
  le temps réel (`CalcNumberOfSteps`), au plus `Game.MaxPhysicsUpdates` (4) simulés par image, l'horloge avance
  quand même (sous 15 i/s le jeu perd du temps). Plugin AMAX `fps` : 60 i/s seulement sur `Hud.lua` / `IntroRace` /
  `SpWrecked`, 120 ailleurs, **mode photo compris** ; le mode photo coupe aussi les niveaux de détail
  (`StartPhotoCamera` : `Lod::g_LodEnabled = false`), donc plus lourd à afficher.
- **Inactivité en ligne** (source privée, `VLC_MP_IdleKickController`) : sans commande de la voiture pendant 30 s
  (`GhostInactiveTimeLimit`), la voiture passe en fantôme puis le joueur peut être exclu. Le drone en ligne doit
  donc laisser la voiture pilotée (commandes séparées ci-dessus).
- **Drone en ligne (analyse 2026-11-28, rien de construit)** : la caméra photo est purement locale (rien n'est
  envoyé : l'état réseau vient de la physique de sa propre voiture). En ligne, `Paused.lua` verrouille Photo comme en
  LAN et `photoss` le déverrouille déjà (`IsNetworkRace` vaut pour les deux) ; G ouvre le mode photo depuis le HUD
  sans passer par la pause. Dans une course réseau, `Pause` ne fige que les commandes (`RLC::SetPaused`), pas le jeu.
  Ce qu'AMAX contrôle n'est pas touché (serveurs, connexion `amax_auth.asi`, plugins) ; les modules de
  `amax\dlls` sont chargés par le proxy `d3d9.dll`, sans vérification connue. Obstacles : Blur_test n'a pas
  `amax_auth.asi` / `amax_pfp.dll` / `blur_rpc.dll` (pas de connexion en ligne depuis la copie) et le jeu installé
  ne doit pas être modifié ; `DebugKeyCombos=1` (F10 gèle le jeu local) à couper en ligne ; LOD coupés en photo
  (images par seconde, donc réseau, plus irréguliers).
  **Utilisateur (2026-11-28)** : veut le drone G en ligne ; le fantôme après 30 s d'inactivité ne gêne pas (pas
  d'exclusion en pratique). `drone_pack/` (dépôt) : `photocam` + `photoss` avec l'installateur réversible du pack LAN
  et `DebugKeyCombos=0`, à installer par l'utilisateur dans le jeu de son choix.
  **1er essai dans le jeu installé (2026-11-28) : `abort` (MSVCR90, code 0x40000015, jamais vu avant) 22 s après le
  lancement, dans les menus, drone pas lancé** ; les crochets étaient posés dès le chargement. Cause pas isolée
  (Blur_test sans `amax_auth.asi` ne le fait pas). Depuis : crochets posés seulement au premier G / J,
  `Hooks=0` = aucun (bissection à faire par l'utilisateur).
- **Interface cachée** : `UISystem.Render(false)` (utilisé par `PhotoMode.lua` pendant la prise). Plugin
  `photoss` v0.3 : touche **H** (`CMN_H`) = interface cachée / affichée ; tout changement d'écran la réaffiche.
  **À tester en jeu.**
- **FlyCamera** dans l'exe : `Camera2.FlyCamera.*` (`AddKeyFrame`, `ClearKeyFrames`, `KeyFramePeriod`, `SmoothValue`,
  `GameSpeed`, `MoveSpeed`…) : caméra libre à images clés, piste pour une « caméra drone ». Activation : à chercher.
- Plugin AMAX `laps` : met aussi `point_to_point = false` pour `JPN_MHaruna_1` (tours sur Haruna).
- `gamedata_boot.pak` n'est **pas ouvert** en jeu normal : le `multiplayer.bin` utilisé est celui de `gamedata.pak`.
- Fichiers ouverts au démarrage : `boot.pak`, `root.pak`, `root_streaming.pak`, `shaders-speed.pak`,
  `lut_rampak.pak`, `gamedata.sig` puis `gamedata.pak`, `levels\<carte>\level.*`, `amax\...` (Lua),
  `%APPDATA%\bizarre creations\blur\settings.xml` et `save\blursave`.

Ancien constat (avant Process Monitor) :

- **Essai en jeu (2026-10-19)** : `gamedata/xt/amax.bin` et `gamedata/xt/multiplayer.bin` posés en clair dans la
  copie ont été **ignorés**. En mémoire, la liste du menu a toujours 30 routes et la chaîne `JPN_MHaruna_7` est
  absente. Le montage du dossier du jeu est pourtant inconditionnel (`0xCB2400` renvoie toujours 1, montage
  sur `/` en `0xCB1610`). Pistes : mauvais chemin logique (les noms internes du pak commencent par `\gamedata\`,
  d'où un essai en `gamedata/gamedata/...`), ou des paks lus sans passer par cette recherche. À trancher avec
  Process Monitor.
- `gamedata_boot.pak` (2010) contient 48 fichiers aussi présents dans `gamedata.pak` (2013). `xt/amax.bin` est
  identique dans les deux, mais **`xt/multiplayer.bin` diffère** (`MultiplayerConfig` = `#735` d'un côté,
  `#736` de l'autre, 30 routes chacun). On ne sait pas encore lequel est chargé.

- Les sources de fichiers sont rangées en **couches** (`0xCB54C0`, un tableau par couche).
  - **Couche 0** : `CFileSystem` = le système de fichiers Windows, monté à la racine, donc **le dossier du jeu**
    (`0xCB1610`, drapeaux 0x11).
  - **Couche 1** : les paks (`0x42D160`, `0xBC3390`) : `root.pak` sur `/`, `root_streaming.pak` sur `/audio/`,
    `shaders-speed.pak` sur `/graphics/shaders/speed/`, `gamedata.pak` sur `/gamedata/` (plus `gamedata_boot.pak`,
    `boot.pak`, `boot_rampak.pak` selon des drapeaux).
- La recherche d'un fichier (`0xCB5700`) liste les candidats **couche 0 d'abord, puis couche 1**, et dans chaque
  couche du dernier montage au premier. **Un fichier en clair dans le dossier du jeu passe donc avant le pak.**
  Non vérifié : la boucle qui ouvre ensuite le premier candidat existant.
- Signature : `0xCBA840` charge `cache/gamedata.sig` (et `gamedata_boot.sig`) s'il existe et a la bonne taille
  (clé publique de 0x8C octets en `0xE678F8`) ; elle porte sur les paks. `Util.LogicalFs.VerifyPaks` est une
  commande de débogage (rappel `0xCB2420`). Un fichier en clair n'est pas concerné.
- `Mercury.FileSystemGlobals.FileAccessOrder` n'est qu'un nom de statistique (aucun code ne lit sa valeur).
- **Où poser un fichier modifié** (dans la copie du jeu) : le chemin du pak, sous la racine du jeu. Exemples :
  `gamedata/xt/amax.bin`, `gamedata/xt/multiplayer.bin`, `gamedata/levels/jpn_mharuna/jpn_mharuna_7.aid`
  (chemin construit en `0xBBDD80`). Les `levels/<nom>/Level.*` sont déjà en clair dans le dossier du jeu.

### 3.2 `.loc` (« OLTX », textes) : **Confirmé** — outil `blurloc.py`

5 langues (en, fr, de, it, es), chaînes UTF-16, clés en clair + hash 32 bits (fonction de hash inconnue,
pas nécessaire pour lire).

### 3.3 `.bin` / `.xt` (« KSLF », le format « Flask ») : **Confirmé** — outil `blurxt.py`

Tables de données du jeu (voitures, IA, épreuves, bonus…). 26 fichiers `.bin` + les `actorpack.xt` des niveaux.

- En-tête : `KSLF`, u32 version (1 ou 2), puis 8 couples (offset, nombre) :
  0 types (12 o), 1 parents (u32), 2 champs (8 o), 3 noms, 4 index (8 o), 5 enregistrements (16 o),
  6 chunks (6 o), 7 données.
- **Noms chiffrés** (version 2) : fonction `0x5871B0` de `Blur.exe`
  (`dl=0xCC ; out=(dl-(b^0xB3))&255 ; dl=(dl+out-i)&255`). L'encodeur inverse est en `0x5871F0`.
- Types : (nameOfs, nbChamps, aUnParent, genre, primitif, taille) ; genre 3 = structure, 2 = drapeaux,
  1 = énumération, 0 = primitif. Les champs (et les valeurs d'énumération) se suivent dans la table des champs.
- Enregistrement : (idx, nbChunks, tailleDonnées, tailleChaînes). Les chunks se suivent, puis une zone
  de chaînes chiffrée comme les noms.
- Tableau = `(chunk | début<<16, nombre)` ; pointeur interne = `chunk | élément<<16` ;
  chunk avec drapeau pointeur ≠ 0 = éléments de 4 octets ; `0xFFFFFFFF` = nul.
- Référence externe (drapeau 5) = case de l'index (section 4) donnant le hash de la cible ; si l'élément
  local vaut 0xFFFF, la cible est dans un autre fichier (on la retrouve par son hash).
- Chaîne de chargement dans l'exe : `0x585660` (entrée) → `0x584700` (validation, « Flask failed validation »)
  → `0x5850D0` (schéma).

**Écriture** (2026-10-19) :
- `encode_names` (inverse de `0x5871B0`) : aller-retour **identique à l'octet** sur les 49 fichiers KSLF
  (zones de noms) et sur les 6 622 zones de chaînes des enregistrements. **Confirmé.**
- Modification **sur place** d'un nombre, booléen ou énumération, par chemin :
  `blurxt.py --set ENTREE.bin SORTIE.bin "Enregistrement" "engine.engineTorque_Rpm.dataPoints[7]" 1.5`.
  Testé sur 7 cas (réel, élément de tableau, réel imbriqué, énumération, booléen, profil IA, voiture) :
  la valeur se relit, et un seul enregistrement change. **Confirmé** hors jeu ; **jamais testé en jeu**.
- **Reconstruction complète** (`kslfwrite.py`, 2026-10-19) : les 49 fichiers sont relus puis réécrits
  **identiques à l'octet**. **Confirmé.** Règles de disposition : sections contiguës à partir de 0x48, seule la
  section données alignée sur 4 (zéros) ; l'`idx` d'un enregistrement est toujours son emplacement dans l'index ;
  enregistrements alignés sur 4, zone de chaînes multiple de 4.
- **Ajouts** :
  - `clone(source, nouveau_nom, hash)` : copie un enregistrement avec un nouveau nom ;
  - `add_external(hash, type)` : déclare une référence vers un enregistrement d'un autre fichier ;
  - `append_to_array(propriétaire, champ, emplacement)` : ajoute une référence à une liste et **décale les
    tableaux et pointeurs qui suivent** dans le même chunk.
  - Test : route `JPN_MHaruna_7` clonée dans `amax.bin` et ajoutée à `MultiplayerConfig.routes` (30 → 31,
    arènes intactes) ; relecture complète : seuls ces deux enregistrements changent. **Confirmé hors jeu.**
  - Les nouveaux enregistrements reçoivent un hash au-dessus de tous les existants (le plus haut : 0xFFFE3216),
    donc ajoutés en fin d'index sans décaler les emplacements. La fonction de hash du jeu (nom → hash) reste
    inconnue : une recherche par nom pourrait ne pas trouver un ajout. **Risque, non testé en jeu.**
- Aussi : `clone` accepte les enregistrements sans nom (ex. `LevelActorList`, nommés `#<emplacement>`) ;
  `set_array_ref(propriétaire, champ, i, emplacement)` remplace une référence dans une liste.
- Grilles de départ (actorpack) : une `Route` désigne ses objets par `ActorLists` (solo) et `MultiplayerActorLists` ;
  sur Haruna, la grille est dans les listes #62 (solo) et #15 (multi), avec le point et les zones « Hand of God »
  et les textes `Start_Text_*`. Matrice d'un objet : `az` = avant, `ax` = opposé de l'axe latéral des `.aid` (le nœud `.aid` est un bord de la route),
  `aw` = position. Sur Haruna, les hauteurs des `.aid` sont ~11-14 m sous le sol réel. **Confirmé** (mesuré).
- Pas encore possible : modifier une chaîne existante, insérer dans un tableau d'éléments non-référence.
- Attention : une fiche physique peut être partagée par plusieurs voitures (ex. `*_Shannon`).

Commandes : `blurxt.py FICHIER` (schéma), `blurxt.py --json FICHIER`,
`blurxt.py --all DOSSIER_XT SORTIE levels/*/actorpack.xt` (tout, références résolues :
**0 référence non résolue**).

### 3.4 `.model` / `.texture` : **Fort** — outils `blurmodel.py`, `blurtex.py`

- Textures = DDS sans en-tête (DXT1/DXT5). `blurtex.py` extrait toutes les textures d'un `.model`
  (intégrées + niveaux de mip en flux) et sait les **réinjecter** (`blurtex.py inject`).
  Aller-retour vérifié sur bmw_m3e92_tuner ; **jamais testé en jeu**.
- La peinture de carrosserie est faite par des shaders (`veh_Paint_*`), pas par une texture.
  Les voitures avec une texture de livrée (modifiables) sont listées dans le cahier des charges.

### 3.5 Fichiers de niveau (`levels/<nom>/`) : en cours

| Fichier | Format | Contenu | État |
|---|---|---|---|
| `.level` | « CP » (chunks) | Header, MdlDat, NavDat, Advert, MtaDbg (journal d'export) | Structure lue |
| `.levelphysics` | « CP » | Physic { Header, Main (collision), Routes { Route… } } | Structure lue, contenu non décodé |
| `.levelrender` | « CP » + archive « ARCH » | rendu (`RenderingData::CullNode`…) | Non décodé |
| `.levelstream` | archive « ARCH » | géométrie en flux | Non décodé |

Format « CP » (outil `cpdump.py`) : magie `"  CP"`, puis des chunks
`[tag 8 o][u32 taille, en-tête de 16 o inclus][u16 nombre][u16 'C' conteneur ou 'A' données]`. **Confirmé.**

Dans `gamedata/levels/<nom>/` (extrait des `.pak`) :

- `actorpack.xt` (format KSLF) : **objets placés sur la carte**. Positions de départ (`StartPosition`, grilles
  de 20), bonus (dont `Stopwatch`, placé 60 fois sur Amboy), zones de déclenchement (`FailTriggerRegion`,
  `FanTriggerRegion`), objets physiques, effets… Lu et décodé. **Confirmé.**
- `<nom>_<n>.aid` : **trajectoires de l'IA et logique de course**, voir 3.6.

Les `Routes` de `.levelphysics` (Amboy : 4 chunks Route ; un Route = en-tête, 4 compteurs comme
462/219/5188/77, boîte englobante, 462 points groupés en « portes », puis ~970 Ko compactés) : **non décodées**.

### 3.6 `.aid` (données de piste de l'IA) : **Confirmé** (structure) — outil `blurroute.py`

**Les 33 fichiers se lisent intégralement, jusqu'au dernier octet.**
Le vocabulaire vient des noms de débogage de l'exe : `AmaxAI.DebugDraw.TrackData.{Racing, RacingSpline,
RacingWidth, ExtremeWidth, Segment, Junctions, Logic, LogicStart, LogicInter1, LogicInter2, LogicFinish}`.

- Fichier : f32 version (6.0), u32 nbBlocs, les blocs, puis la table logique.
- Chaînes : u32 longueur + caractères (sans NUL ni bourrage). Nœud = **323 octets**.
- **Bloc section** : nom, u32 0, u32 0, u32 type, [u32 en plus si type & 0x80], u32 nombre, nœuds.
  Bits du type : 0x01 boucle fermée, 0x02 départ, 0x04 arrivée, 0x08 intermédiaire 1, 0x10 intermédiaire 2,
  0x20 ligne logique, 0x80 entier supplémentaire, 0x400 inconnu (5 boucles principales).
  0 = tronçon (raccourci / variante), 1 = boucle principale, 0x21 = logique en boucle, 0x20 = logique d'un point à un autre.
- **Bloc jonction** : nom, section de départ, section d'arrivée, u32 drapeaux (0x40 ou 0xC0).
  Si drapeaux & 0x80 : u32 genre, puis genre 5 → u32 + 3 réels, 9 → u32 + 2 réels, 6 → u32 + 1 réel,
  2 → nom de section + u32. Ensuite u32 nombre + nœuds.
  Signification des valeurs (poids de choix de route pour l'IA ?) : **Hypothèse**.
  **Géométrie d'une jonction (Tokyo Bayshore `JunctionOne`, mesuré 2026-11-02)** : 8 nœuds, 22 m de large (la route
  en fait 30), posés **à mi-chemin entre la boucle et le raccourci là où ils se chevauchent encore** (3 à 4 m de chaque),
  6 nœuds avant que le raccourci ne s'écarte de plus de 6 m. Le raccourci (`AltrouteOne`, 291 nœuds) part de la boucle
  au nœud 155, s'en écarte jusqu'à 25 m et la rejoint au nœud 451 **sans jonction de retour** (rejoint par la géométrie
  et la table logique). `CatchOne` (155 nœuds, type 0, sans jonction, 12 m à côté de la boucle) : rôle inconnu.
  `aidreverse` reconstruit chaque jonction au même endroit relatif dans l'autre sens (près de l'ancien point de retour),
  règle gardée ; la table logique renvoie vers chaque nœud de jonction depuis les lignes qui voient le nœud de boucle
  dessous. **Confirmé en jeu (2026-11-03, les deux Tokyo)** : les IA prennent les raccourcis et le Shunt suit leur tracé.
  Appliqué depuis à toutes les routes inversées (64 jonctions). Quelques `.aid` d'origine (Gracia 5, Amboy 3,
  Downtown 3/4) ont des jonctions mortes, qui mènent à une section absente : elles sont retirées à l'inversion.
- **Table logique** (fin du fichier) : u32 N (= nombre de nœuds de la ligne logique), puis pour chaque
  nœud logique : u32 n, n × (u32 index de nœud, nom de section). 137 032 renvois au total, **tous valides**.
- **Nœud (323 octets) = en-tête de 48 octets + 11 « lignes » de 25 octets.** Statistiques mesurées sur
  les 99 181 nœuds des 33 fichiers :

  | Offset | Contenu | Confiance |
  |---|---|---|
  | +0 / +4 / +8 | position x, y, z (**Z inversé** par rapport au niveau) | Confirmé |
  | +12 | largeur (m) : l'échelle latérale des 11 lignes (plus grande sur la ligne logique : un couloir) | Confirmé |
  | +16 / +20 | direction latérale (vecteur unitaire en X, Z), perpendiculaire à la route (produit scalaire médian -0,999) | Confirmé |
  | +24 / +28 / +32 | même axe latéral en 3D, incliné par le **dévers** (partie horizontale identique à 100 %) | Confirmé |
  | +36 / +40 | hauteurs basse et haute, plus larges que celles des lignes (plancher et plafond du volume de piste ?) | Hypothèse |
  | +44 | toujours 0 | Confirmé |

  Ligne k (k = 0 à 10), à l'offset 48 + 25 × k :

  | Offset | Contenu | Confiance |
  |---|---|---|
  | +0 | lié à l'angle de virage de la ligne entre deux nœuds (corrélation 0,65) : indication de braquage ? | Hypothèse |
  | +4 | longueur jusqu'au nœud suivant le long de cette ligne (m ; écart médian 0,015) | Confirmé |
  | +8 | toujours 0 | Confirmé |
  | +12 | hauteur du point de la ligne (écart médian 0 avec y + dévers × décalage latéral) | Confirmé |
  | +16 | position latérale de 0 à 1 (médianes 0,24 … 0,77 ; ligne 5 au centre, 0,5) | Confirmé |
  | +20 à +24 | toujours 0 | Confirmé |

  Point d'une ligne = (x, y, z) + axe latéral 3D × (fraction − 0,5) × largeur. Les 11 lignes sont donc des
  trajectoires parallèles à travers la route, au même nombre sur chaque nœud (rôle exact pour l'IA :
  choix de ligne, dépassement ? **Hypothèse**). `blurroute.py --full` les exporte.
  Pour inverser une route (projet C), les champs orientés sont : la direction latérale et l'axe 3D (à
  retourner), l'ordre des 11 lignes et leurs fractions (1 − f), `+4` (longueur vers le nœud *suivant*,
  à décaler d'un cran) et le signe de `+0` (si c'est bien un virage).
- Validation visuelle : les trajets passent par les grilles de départ ; Brighton est en huit ;
  Haruna est une descente d'un point à un autre. Exports JSON + PNG dans `blur_extracted\routes`.
- Chaque carte a une ou plusieurs routes (Amboy : `_1`, `_3` ; Brighton : `_1`, `_2`, `_3`, `_5` ;
  Haruna : `_1`). Il y a parfois plus de grilles de 20 que de routes (Haruna : 2 grilles, toutes deux en haut,
  dans le même sens ; sans doute une par mode). Chemin construit par l'exe en `0xBBDD80` :
  `.\gamedata\levels\%s\%s.aid`.
- **Les hauteurs des `.aid` ne décrivent pas fidèlement le relief** : certains tronçons sont plats à hauteur
  constante (Amboy `Catch` à 0 m, `CrossRamp` à 4,31 m ; boucles de Brighton 1 et 5, figure de 8), et `AltRamp`
  ne montre qu'une descente douce. Le jeu trouve sans doute le sol par la collision. Les `.aid` seuls ne
  permettent donc pas de détecter un saut. **Confirmé.**
- Indices de sauts dans les actorpacks : Brighton `Jump_Entry/Exit_Trigger_Box` ×4 + `JumpFailResetPosition` ×4
  (sur la boucle de la route 2) ; Downtown `Building_TopofJump` (à 92 m de haut, 40 m des routes 1 et 6) ;
  River `FloodgateLanding` ×6 et Docks `Ramp` ×2 (110 à 600 m des tracés). Tronçons nommés : Amboy 1
  (`AltRamp`, `CrossRamp`, `FlatbedRamp`), Docks 3 (`Ramp`, `RampCatch`), River 3 et 6 (`Altjump`).
- **Écriture** : `blurroute.parse(b, raw=True)` garde l'ordre des blocs et les 323 octets de chaque nœud ;
  `blurroute.build(d)` réécrit le fichier. Aller-retour **identique à l'octet sur les 33 fichiers**. **Confirmé.**
- Non validé en course.

---

### 3.6 bis `.bpr` (« 2RZB », images de l'interface) : **Confirmé** — outil `blurbpr.py`

- En-tête de 0x14 o : `2RZB`, u16 version 0x203, u16 = octets de la table + des noms, u32 octets de la table
  (n × 28), u32 octets des données, u32 0.
- n entrées de 28 o à 0x14 : u16 0x1C, u16 début du nom (table des noms), u32 début des données, u32 1, u32 taille,
  u32 0, u16 format (1 = DXT1, 5 = DXT5, 6 = RGBA), u16 nombre de mips, u16 largeur, u16 hauteur.
- Puis la table des noms, puis les données, qui commencent **juste après les noms** (`0x14 + u16 à +6`), puis
  du bourrage jusqu'à la fin du fichier (1 392 o pour `ui_frontend.bpr`). **Confirmé** en jeu : lues depuis
  « fin − taille des données », toutes les images sortaient décalées de 1 392 o (= 174 blocs DXT1 = une rangée
  + 184 px : coupure verticale et image enroulée, le même genre de décalage que sur NFS).
- Vérifié sur les 4 `.bpr` : réécriture identique à l'octet ; 224/226 tailles égales au calcul (format, mips).
- **Images de présentation des circuits** (menu « Track » et écran de chargement) : dans
  `root.pak` `ui\data\ui_frontend.bpr`, **nommées comme la route** (`JPN_MHaruna_1` : DXT1 512×256, 2 mips ; le menu
  montre la partie gauche ~330 px). Le champ `Thumbnail` de la `Route` n'est pas utilisé pour ça : le Lua reçoit
  le nom (`+0x10`). Sans image du bon nom → fond blanc lumineux (vu en jeu).
- `JPN_MHaruna_7` : image de la Descent + symbole demi-tour néon (`thumbreverse.py`). `root.pak` passe avant
  les fichiers en clair : dans la copie de test, `root.pak` est mis de côté et son contenu posé en clair.
  **Essai 1** : image ajoutée à la fin du fichier → le jeu trouve le nom (écran noir au lieu de blanc) mais
  n'affiche rien (budget mémoire des textures d'interface ? **Hypothèse**). **Essai 2** : `ui_frontend.bpr` contient
  6 noms en double ; `USA_Amboy_3` a deux copies identiques, la 2e est reprise pour `JPN_MHaruna_7` (nom écrit
  dans les octets libres après les noms). **Résultat : TOUTES les images d'interface corrompues.** Cause
  (**Confirmé** par l'effet) : le u16 à +6 (table + noms) donne au jeu le **début des données** ; l'augmenter de
  14 octets a décalé toutes les images. **Essai 3** : l'en-tête et la table ne changent plus ; le 2e
  `USA_LA_Downtown_FigureOf8` (images identiques, nom de 25 caractères) reçoit « JPN_MHaruna_7 » écrit **sur son
  propre nom** (complété de zéros) et notre image. À voir en jeu.
- **Règle d'écriture d'un `.bpr`** : ne jamais changer la taille de la table ni des noms (le début des données
  en dépend) ; remplacer en place. Doublon réellement identique (bonne lecture) : `JPN_Tokyo_Shutoko_4` (n° 17 et
  101), le 2e est repris pour `JPN_MHaruna_7`.
- **Reconstruction avec ajout d'entrées (2026-10-24, confirmé hors jeu)** : `blurbpr.Bpr.rebuild()` recalcule la table,
  les noms et les offsets. Sans ajout, le résultat est identique à l'octet. Avec une image ajoutée, les 226 payloads
  d'origine sont inchangés. Les offsets relatifs d'origine et toutes les tailles sont multiples de 16 (`data0` absolu
  est décalé de 15) ; le rebuild garde cet alignement. L'original est sauvegardé dans
  `blur_extracted/mods/reverse_remaining_complete/ui_frontend.original.bpr` (SHA-256 vérifié). Les nouvelles images
  et la reconstruction agrandie restent à valider en jeu.
- **Les entrées forment une liste chaînée (2026-10-26, Confirmé par le code)** : le lecteur version 3 (`0xD53660`,
  appelé par `0xD531E0` qui teste `2RZB` puis l'octet de version) saute d'entrée en entrée avec le u16 à +0 (0x1C)
  et **s'arrête sur l'entrée dont ce u16 vaut 0** (la dernière, `Volkswagen_Scirocco_24`). Le 1er BPR agrandi
  gardait ce 0 sur l'ancienne dernière entrée : les 11 vignettes ajoutées étaient ignorées (fond blanc en jeu,
  test Sausalito). `rebuild()` remet 0x1C partout et 0 sur la dernière ; BPR réinstallé, à vérifier en jeu.

### 3.7 Inventaire du dossier du jeu (2026-10-19) : ce qui reste non lu

| Zone | Taille | Contenu | État |
|---|---|---|---|
| `levels/*/level.levelrender`, `.levelstream` | ~4,9 Go (avec `.level*`) | géométrie et rendu des cartes | **non décodé** |
| `levels/*/level.levelphysics` | | collision : `Main` + un bloc `Route` par `RouteNumber` (route jouable) | structure ; contenu non décodé |
| `levels/*/level.level` | | MdlDat, NavDat, Advert, MtaDbg | structure seulement |
| `root.pak` `ui\data\*.bpr` (4) | 46 Mo | images des menus / HUD, magie `2RZB` | **décodé** (3.6 bis) ; pas de Lua dedans |
| `root.pak` `ui\data\ipf\*.ipf` (75) | 29 Mo | images d'interface, dont une **mini-carte par carte** (`minimap\jpn_mharuna_game.ipf`) | **non décodé** (utile pour le HUD) |
| `root.pak` `ui\data\pf\*.pf`, `ui_font_eur.*` | | polices | non décodé |
| scripts Lua des menus (`Screens\...\MpCustomRace.lua`…) | ~0,4 Mo | **dans `Blur.exe`** : archive `BZUI` (144 scripts Lua 5.1 compilés, zlib) | **extraits** (`blurui.py`), lisibles (`luadis.py`) |
| `root.pak` `animations` (`.cycle`, `.skeleton`) | ~1 300 fichiers | animations (pilotes, foule…) | non décodé |
| `root.pak` `audio` (`.baf`, `.dat`, `.wbl`) + `root_streaming.pak` | ~700 Mo | sons, musique | non décodé |
| `shaders-speed.pak` | 6 Mo | shaders | non décodé |
| `root.pak` `dontship` (42) | 16 Mo | restes de développement : police de débogage, cubemaps, textures de test | lu (rien de jouable) |
| `UI/movies/*.bik` (31) | 1,3 Go | vidéos Bink (tutoriels, boss vaincus) | format standard |
| `Docs/` | | lisez-moi, licences | sans intérêt technique |

## 4. Données de jeu décodées

Exports JSON de tous les `.bin` : `blur_extracted\xt_json`. Récap des voitures :
`carsummary.py` → `blur_extracted\blur_voitures.csv` (81 voitures).

| Fichier | Contenu utile |
|---|---|
| `amax.bin` | `AmaxVehicle` (81 voitures : classe, `GameplayTopSpeed`, stats d'interface, lien vers la physique…) |
| `racingphysics.bin` | `RP_CarDynamics` (62 fiches : masse, moteur et courbe de couple, rapports, pneus, freins…) |
| `air.bin` | profils IA : `AISkillz`, `AIPerkSkillz`, `AIPerkPrefs`, `AISteering` |
| `singleplayer.bin` | 86 épreuves `AmaxEvent`, avec réglages Easy/Medium/Hard (`DifficultySettings`) |
| `pickups.bin` | bonus (11 `PickupType` et leurs variantes) |
| `finalracebook.bin` | pilotes (`RaceBookCharacter`) et leurs voitures (`RaceBookVehicle`) |

Fichiers de difficulté : `gamedata/events/*_easy|medium|hard.csv`, désignés par `AIBalancingFileName`.
Chaque colonne = une voiture (colonne 0 = joueur). Une ligne donne l'`Index` du profil `AIPerkSkillz`, la suivante
celui de `AIPerkPrefs`. **Confirmé** (correspondance des valeurs et lecture en mémoire).

### Circuits et menus : **Confirmé** (données)

- `amax.bin` déclare **22 villes** (`City` = une carte) et **70 routes** (`Route`), chaque route avec : ville,
  `RouteNumber`, nom affiché (`LocString`), vignette (`Thumbnail`), `CircuitType`, `OnlyAllowSingleLap`…
- Seules 33 routes ont un `.aid`. Les autres : une **route 0** sans `.aid` pour chaque ville (rôle inconnu ;
  `JPN_MHaruna_0` est de type « Hilly » alors que la route jouée `_1` est « Technical »), des routes de test
  (`*_OBJTest`, `QuickExport_0…6`, `VehicleTestScene`).
- **Les menus utilisent des listes explicites**, il n'y a pas de parcours automatique des routes :
  - multijoueur / course perso : `multiplayer.bin` → `MultiplayerConfig.routes` = exactement les **30 routes
    jouables** ; `arenas` = 4 arènes ; `defaults.track` = USA_Amboy_3 ; aussi `online_playlists`,
    `splitscreen_playlists`, `system_link_playlists` ;
  - carrière : `singleplayer.bin` → `SP_TierData` = 9 paliers (épreuves avec restriction de classe et
    objectif de fans) et 9 boss ; chaque `AmaxEvent` désigne sa route ;
  - écran partagé : `splitscreen.bin` → `AmaxSplitScreenEvent` ;
  - succès : `achievements.bin` → `AllCitiesInTheGame` (14 villes).
- **Ajouter un circuit au menu** = déclarer la `Route` (et la `City` si nouvelle carte), un texte `.loc`,
  une vignette, puis l'ajouter à `MultiplayerConfig.routes` et/ou créer une épreuve dans un palier.
  Aucun bouton à coder, mais il faut savoir **écrire** le KSLF. Ce qui se passe si on touche au multijoueur
  en ligne : **inconnu**, à éviter.
- **Menu course perso (Lieu / Circuit)** : **Confirmé** (code). Les fonctions Lua `GetCustomRaceCities(mode)`
  (`0xC6C4F0`) et `GetCustomRaceRoutes(id)` (`0xC6C760`) parcourent la liste de routes à `[0x10FBF90]+0x88`
  (`+0x90` pour le mode 3 = arènes) = `MultiplayerConfig.routes`. Les lieux sont dédoublonnés par ville,
  les circuits filtrés par ville. Elles renvoient au Lua l'id, le nom (`LocString`), la vignette, `debug_tag`
  et `point_to_point`. En mémoire, un enregistrement est décalé de +8 par rapport au fichier (`City` à `+0x20`).
  Les écrans de menu sont des scripts Lua (`Screens\Multiplayer\Shared\MpCustomRace.lua`…) dont les noms sont
  dans l'exe. On ne les a pas trouvés dans les paks.
- **Texte inutilisé « Ascent » / « Montée »** : clé `CRN_MOUNT_HARUNA_2`, hash **226956641**, dans
  `cityandroutenames.loc`. Les développeurs avaient prévu une montée d'Haruna. On s'en sert comme nom de
  `JPN_MHaruna_7` (`LocString` = hash de la clé).

### Bonus et contenu laissé par les développeurs

| Bonus (nom interne) | Variantes dans `pickups.bin` |
|---|---|
| Nitrous (Nitro) | Normal, DoubleTap, Reversed |
| Shunt | Normal, DoubleTap, Reversed |
| Bomb (Mine) | Normal, DoubleTap, Reversed, Mini, Modified |
| Shock | Normal, DoubleTap |
| Shield | Normal, DoubleTap |
| Blindfire (Bolt) | Normal, Reversed, Modified, ReversedModified |
| Barge, Repair | Normal |
| SuperShield | Normal (non rencontré en jeu : **Hypothèse** contenu coupé) |
| Stopwatch | Normal (placé dans les niveaux, donc **utilisé**, sans doute en mode checkpoint) |
| Fan | Normal (bonus de fans) |

- **DoubleTap** (combiner deux bonus) : coupé avant la sortie, mais 5 bonus ont encore leurs réglages
  DoubleTap. Noms restés dans `Blur.exe` : `DoubleTap`, `ReversedDoubleTap`, `NitrousDoubleTapBalancingData`,
  `BombDoubleTapBalancingData`, `ShuntDoubleBalancingData`, `DoubleShuntReverse`, `PickupShuntDoubleSpecialFX`.
  **Mis à jour 2026-10-19 :**
  - Réglages DoubleTap (`pickups.bin`, `PickupType.DoubleTap` → `PickupLevel`) : Nitro = **faille** (RiftRadius 30 m,
    force 500–1500, 2,5 s) ; Bouclier = Lifetime **12 s** (6 normal) ; Mine = rayon 2 / zone 5 m, vie 3 s (60) ;
    Shunt = `ShotDelay` 0,5 (tir double ?) ; Shock = zone 14,5 m (14). Effets visuels propres à chaque niveau.
  - **Le code des effets est vivant** : recyclé en capacités de voitures de boss, champ `AmaxVehicle.BossAbilitySlot`
    (`Dodge_ViperGTSR_Stock_Carver` = `BossNitroRift`, `Foose_Stallion_Stock_Khan` = `BossDoubleShield`, autres boss :
    ShotgunBlindfire, RepairBonus, AdditionalBlindfireShots, FansNitroGift, AdditionalShockDomes, ShuntDamage),
    et en multijoueur `MultiplayerAbility` « Slot4 ».
  - Déclencheur d'origine (combiner deux bonus) : variables de débogage `Perks.DoubleNitrous.ForceDoubleNitrous`,
    `Perks.DoubleShield.ForceDoubleShield`, `Perks.DoubleShock.*`, `Perks.DoubleBomb.NumMines/SpreadDistance`,
    `Perks.DoubleShuntReverse.*`. Leur fichier de valeurs `debug_values.xml` / `User\debug_values.xml` a un chargeur
    (`0xD62140` → `0xD61DF0`) **jamais appelé** (code orphelin) : pas activable sans modifier l'exe.
  - `GetXtVar` / `SetXtVar` (Lua) : propriétés des éléments d'interface, pas les variables de réglage.
  - Scrambler (mod multijoueur) : tirs inversés qui bloquent les bonus adverses ; réutilise la faille du nitro
    (`scrambler_enabled_nitro_rift`).
  - **Essai « niveau DoubleTap à la place du normal » (`pickups.bin`, en jeu 2026-10-19)** : les IA utilisent les
    5 sans souci. Pour le joueur : **Bouclier OK (12 s)** ; Mine OK (vie ~3 s, mêmes dégâts) ; Shock OK (aucune
    différence visible) ; Nitro : aucun effet (réglages d'un autre type, la faille passe par `BossNitroRift`) ;
    **Shunt : plantage** (réglages DoubleTap incomplets : pas de Radius/FallRate/ECM*).
- « Reversed » = tir dans l'autre sens (vu en jeu : « Forward fire Mine »). **Fort.**
- **Shunt (2026-11-02, lu dans l'exe et `pickups.bin`, rien testé en jeu)** :
  - Réglages (`PickupLevel` #275, normal) : Delay 0,5, Radius 0,75, FallRate 1,25, dégâts 100, **ShuntTurnRateScalar
    0,3**, ECM (esquive) activée à 13 m, coupée à 20 m, alerte à 25 m. **Pas de `Speed`** (le Shunt « Reversed »
    #704, tiré vers l'arrière, a Speed 50 et HeightFromGround 0,2) : la vitesse du Shunt normal vient d'ailleurs.
  - Quand une IA tire (variables `AI.Perks.Shunt.*`, objets 0x1135354…) : cible entre **40 m** (MinRange) et
    **100 m** (MaxReverseRange), IA alignée avec le tracé (**SplineFacingDot 0,8**) et avec la cible
    (VehicleFacingDot 0,98). Tir manqué : MissDotVehicle 0,006 / MissDotProjectile 0,004.
  - **Choix de la cible (`0x44DB20`, appelé depuis `0x456065` et `0x4D7205`)** : écart entre tireur et cible
    = différence de leur **avancement sur le tour** (`véhicule + 0xF00`, fraction du tour, ramenée entre -0,5 et
    0,5 par `0x45EE90` puis multipliée par la longueur du tour) ; seules les cibles **devant** comptent. Puis,
    pour les deux voitures, le **tronçon du tracé `.aid` où elles sont** (`0x45ED80`, objet de course `0x1134D88`) :
    si les deux tronçons sont reliés, un drapeau « même chemin » est posé et change le score. Note = mélange de
    distance (plafond 2) et d'angle (en degrés), × 0,1. **Le ciblage dépend donc du `.aid`.** Confiance : **Moyenne**
    (lecture du code, noms des champs supposés).
  - **Traînée de chaque voiture (`0x441200`…)** : 31 positions passées (`véhicule + 0x190`, une nouvelle dès que la
    voiture a bougé de plus de 1 m), dessinée par `Perks.Shunt.DrawTrail`. **Hypothèse** : le Shunt suit la traînée
    de sa cible une fois proche, d'où un Shunt qui « suit » une voiture même hors du tracé.
  - Réglages de débogage : `Perks.Shunt.OverrideShuntTargetting` + `TargetVehicleIndex` (forcer la cible, lus dans
    `0x44DB20`), `Perks.Shunt.ForcePointOffset2` (10, jamais lu : reste de développement).
  - **Conséquence pour les routes inversées (Hypothèse, à tester)** : leurs `.aid` n'ont plus les raccourcis. Une
    cible sur un raccourci n'a pas de tronçon à elle (rattachée à la boucle principale) : avancement et « même chemin »
    faux, donc choix de cible et décision de tir des IA faussés. Le vol lui-même suit sans doute la traînée.

**Restes de développement (passe du 2026-10-19)** :
- **Menu de débogage des développeurs** (scripts BZUI `Screens\Debug\*`) : `DebugScreen` (menu), `DebugEventScreen`
  (lancer n'importe quelle épreuve), `DebugCarScreen` (n'importe quelle voiture), `DebugLoadReplays`,
  `DebugContentServer` (« CONTENT SERVER TEST BED »), `DebugUI`, `QuitandWin` (depuis la pause : « QUIT AND WIN »).
  Entrée : écran titre, touche Y, **si `UIGlobals.DevMode == true`** (`StartScreen` : `allow_debug_buttons`) ; la
  gâchette droite bascule « DEV MODE : DEBUG / MASTER » (`Amax.GetSetDebugDevMode`). Un plugin AMAX pourrait
  mettre `UIGlobals.DevMode = true` (non testé).
- **Triche « voiture chromée »** : dans le garage solo, `Amax.CheckChromeVehicleGarageCheat(id)` attend une séquence
  de 4 touches clavier (A–Z) devant une voiture donnée. Données `DLCCheatChromeVehicle` (« dlc pack offer e
  deployed », « walmart deployed ») : un seul enregistrement « Test » (BMW Série 1 → version chromée), code vide :
  bonus de précommande jamais finalisés. `UnlockViperCheat` (Lua) débloque la Viper.
- **Mode coupé « Motor Mash »** : textes « Motor Mash Test », « Motor Mash test bowls », champ `DisabledInMotormash`
  des bonus.
- Textes de développeurs : « [TODO] Please fill out my description in sorcery!!! », « QA - Don't test this :) »,
  « This is all debug colors and layout!!!!! », « Placeholder Results Screen », « Racing (Beta) », playlist « Debug
  earn Fans quickly », voitures « Astra Extreme (Physics Test) » / « Nemesis (Physics Test) », démo commerciale
  (« Code accepted. Thank you for playing the Demo. », « Demo Event 1 - Barcelona Oval », « … 2 - LA Downtown »),
  bêta multijoueur (« The Blur multiplayer Beta is now closed. »).
- Pistes IA sans route : `uk_brighton_5` (= Brighton 1 à 100 %, 2 954 m) et `usa_la_downtown_3` (= Downtown 4,
  3 409 m) : anciennes numérotations, **pas de tracé inédit**. Les blocs de collision `Route` 2, 3, 5 de Downtown sont
  vides. Les 4 « routes hors menu » restantes sont les arènes (`MultiplayerConfig.arenas`).
- Niveaux et routes de test : `VehicleTestScene`, `QuickExport_0..6`, `*_OBJTest`, `Graphical_1` (« Cut Scene Test »),
  `ShowRoom` ; textes « AI Test Level », « Particle Test », « Physical Object Test Scene ».
- Autres restes : toute une physique de moto (`RP_Motorbike*`, sans doute venue du moteur partagé),
  triches (`Cheats.Difficulty`, `Cheats.NumEventLaps`, `UnlockViperCheat`…), débogage (`SetupDebugRace`,
  `UseDebugHud`, `E3EnablePlayerControls`), épreuves de test (« Balancing Test 1 à 13 »,
  « Freeze Powered Up Test »…), niveaux `vehicletestscene` et `quickexport`.

---

## 5. Mémoire du jeu en course (lecture seule) — outil `blur_live.py`

### Liste des véhicules : **Confirmé** (plusieurs courses)

```
R = [[[[0x11AA04C] + 0xC90] + 0x30] + 0xA10]     gestionnaire des véhicules de la course
[R + 0x1A0]           nombre de véhicules
[R + 0x64 + i*0x10]   handle du véhicule i (PAS un pointeur)
[R + 0x68 + i*0x10]   objet du véhicule i
octet [R + 0x2EC]     index du véhicule du joueur (0 dans toutes nos courses)
```

Trouvé via la fonction Lua `GetPlayerVehicleIndex` (`0xC31F30` → `0xB824A0` → `0x49B310`).

### Objet véhicule

| Donnée | Offset | Confiance | Comment c'est validé |
|---|---|---|---|
| Position (m, Y = hauteur) | +0x130 / +0x134 / +0x138 | Confirmé | copies en +0xF0, +0x1CC, +0x5B0 |
| Vitesse (m/s, ×3,6 = km/h) | +0x13C / +0x140 / +0x144 | Confirmé | rapport 1,006 avec le déplacement mesuré |
| Vecteur avant (unitaire) | +0x124 (copie +0xE4) | Fort | aligné à 99,7 % avec la vitesse |
| Vecteur latéral (unitaire) | +0x10C (copie +0xCC) | Fort | perpendiculaire à l'avant |
| Nom de la fiche physique | [+0x2A8] → chaîne | Fort | parfois invalide (`?`) : mémoire réutilisée |
| Objet physique | [+0x238], masse en +0x1D4 | Confirmé | 20/20 masses identiques aux fichiers |
| Chrono `+0x638` | +0x638 | Hypothèse | même valeur pour toutes les voitures, ~0,98 s/s, remis à 0 pour une voiture : temps au tour ? |
| `+0x1FC` | +0x1FC | — | suit les virages mais n'est PAS une vitesse angulaire en rad/s |
| Accélération, vitesse angulaire | — | — | non stockées ici : à calculer depuis la vitesse et la rotation |

### Pilotes : **Fort**

`[0x1134DCC]` = vecteur `{données, capacité, nombre}` des objets pilote ; objet pilote +0xC = objet véhicule.

### Profils IA en course : **Confirmé** (2 courses de carrière, épisodes différents)

```
X = [[0x1134DC0] + 0x2C]        (vtable 0xEC3B94)
[X + 0x48] = tableau de 20 entrées {paliers, capacité, n}   (une par colonne du CSV, même ordre que les véhicules)
palier = 0x20 octets, 10 par voiture :
  +0x00 i32   +0x04 f32 (ligne CSV « 0,400,3,5… »)   +0x08 f32 (ligne « 1,0.95,0.91… »)
  +0x10 i32 (ligne « 1,1,0… »)   +0x18 hash AIPerkSkillz   +0x1C hash AIPerkPrefs
Listes chargées : [0x1134E9C] × [0x1134EA4] AIPerkSkillz ; [0x1134E84] × [0x1134E8C] AIPerkPrefs
  enregistrement en mémoire : +0x10 nom, +0x14 hash, +0x18 Index
```

Exemples vérifiés : Hummer = « T4 Drayke Skills 400 » (boss Drayke) ; les deux Skyline R34 =
« T7 Ayumi/Harumi Skills 700 » (les jumelles). Le CSV est lu par le « RaceDirectorSystem » (`0x4C5E20`),
la préparation de l'épreuve est en `0xBC1E70`.

### Caractéristiques de l'IA : inventaire (2026-10-19)

Trois couches :

1. **Profils** (`air.bin`) : `AIPerkSkillz` (50 : par bonus Offensive / Defensive / Avoidance, plus Racing,
   Aggression, Blocking, Slamming, Mistakes ; « Difficulty 1..10 » = Index 50..59, « Tier 0..10 Skills »),
   `AIPerkPrefs` (33 : préférence par bonus), `AISkillz` (32 : BackwardFiring, ForwardFiring, Defensive, Offensive,
   Racing, Aggression, Blocking, Slamming, Mistakes), `AISteering` (6 : PID de direction, ForwardsDist,
   SteeringRate…), `AI` (2 : `Air_Default` = BrakingCoefficient 1.0, FrictionCoefficient 1.212, Block ;
   `DEBUG_Easy`). Chaque `RaceBookCharacter` (pilote) a un `AITemplate` (Air_Default pour les boss).
2. **Race Director** (`RaceDirectorSystem`, `RubberbandingAI`, `air.rubberbanding`) : fichiers
   `events/<épreuve>_easy|medium|hard.csv` (course perso : `multiplayer_*.csv`, écran partagé :
   `splitscreen_*.csv`). En-tête (1.0, 10 paliers, 20 voitures), puis par palier 7 lignes × 20 colonnes :
   i32, f32 distances (`0,-3,3,5,35…`), f32 facteurs (`1, 0.84…0.87`), f32 (`0.55`), i32 (`1,1,1,1,0…`), i32,
   Index `AIPerkSkillz`, Index `AIPerkPrefs`. Sens exact des lignes chiffrées : **à établir** (rattrapage ?).
   **Les profils « Difficulty 1..10 » (Index 50..59) utilisés par `multiplayer_hard.csv` sont identiques** (même
   valeurs, nom et Index mis à part) : en Hard, toutes les IA ont le même profil moyen. Profils forts :
   `Tier 10 Skills` (70) et `T9 Shannon` (900), 1,0 partout en attaque et défense.
   Référence mesurée (Brighton 1, 3 tours, 19 IA Hard, classement officiel) : 1er 2'41"15, médiane 2'56"87,
   dernier 3'03"63. Le chrono officiel ≈ temps entre le 1er et le 4e passage de ligne (la grille est derrière
   la ligne).
   **Essai 1 (Tier 10 Skills pour toutes les IA, tous les paliers)** : 1er 2'42"14, médiane 2'57"05, dernier
   3'04"12 → **mêmes temps** (< 1 s), alors que le joueur a roulé autrement (3'04 contre 4'37). Le profil
   d'habileté règle l'usage des bonus, pas le rythme ; **le rythme est imposé par le Race Director** (**Fort**),
   cohérent avec l'observation « freinage juste après un nitro ».
   Décodeur (`0x4C5E20`) : ligne distances → palier +4 ; ligne facteurs → +8 = facteur − X[+0x44], au moins
   X[+0x48] (X = objet lié à la difficulté) ; ligne 0.55 → +0xC. Les variables `AmaxAI.DebugCar.Player.
   BrakeTrackSpeedPercentage{,Easy,Medium,Hard}` (0x1134C30/68/A0, défaut 0,95 / 1 / 1) concernent l'aide au
   freinage du **joueur**. **Essai 2 (facteurs à 1,2 pour toutes les IA)** : 1er 2'35"39 (−5,8 s), médiane
   2'43"86 (−13,0 s), dernier 2'48"93 (−14,7 s), écart 1er–dernier 13,5 s au lieu de 22,5 s. **La ligne des
   facteurs est le plafond de vitesse de chaque IA (Confirmé)** : original 1,0 pour les 4 premières IA, 0,84–0,87
   pour les autres (d'où le freinage après un nitro).
   **Essai 3 (facteurs 1,5)** : 1er 2'30"38, médiane 2'45"77, dernier 2'51"24 → médiane et dernier comme à 1,2
   (±2 s de variation d'une course à l'autre), seul le 1er gagne encore 5 s : **au-delà de ~1,2 les IA sont à leur
   limite physique** (voiture, tenue de route).
3. **Aides** : variables de débogage `AmaxAI.DebugCar.CorneringBoost`, `…Player.BrakeBoost`,
   `…BrakeTrackSpeedPercentageEasy/Medium/Hard`, `AISpeed` ; rattrapage du **joueur** en multijoueur :
   `MultiplayerConfig.player_rubber_banding_settings` (maxDistanceBetweenGroupMembers 2000, minDistanceForFullBanding
   600, light 0.25 / medium 0.666, courbe d'impulsion ±100).
- **Observation joueur (2026-10-19)** : après un nitro, les IA freinent fort pour revenir à un certain niveau de
  vitesse (on le voit et on l'entend). **Hypothèse** : plafond de vitesse imposé par le Race Director (ligne de
  facteurs `1, 0.84…0.87` des CSV ?) ou `BrakeTrackSpeedPercentage*`. À vérifier sur les enregistrements
  (`trackrec.py --all`) : hausse brutale de vitesse suivie d'une chute immédiate.

### Evil Shannon (2026-10-20)

- `ShannonEvil` et `Shannon` (`finalracebook.bin`) sont **le même pilote** : même modèle 3D, même `AITemplate`, mêmes
  voitures (Mégane R26, Opel Astra Extreme à physique propre), même nom affiché ; seuls l'identifiant et
  `AvatarID` (16 / 22) diffèrent. Sa force en finale (T9E6, contre le joueur) vient du fichier de difficulté :
  aucun réglage spécial (pas de bouclier permanent, santé normale, pas de bonus offerts).
- `ShannonEvil` n'est pas référencée dans `multiplayer.bin` (l'y ajouter demande d'insérer un hash dans un index
  trié : pas encore géré par `kslfwrite`).
- Mod (copie) : avatar 22 pour `Shannon` (liste des IA de course perso) et profil `T9 Shannon` « ultime » (Racing,
  Aggression, Blocking, Slamming 1,0, Mistakes 0 : aucun profil d'origine n'a ces valeurs). Avec le Hard « sans
  bridage » (facteurs 1,2, profil 900 pour toutes les IA), toutes les IA ont ce profil. À tester.

### Mods (Mod Shop) et IA (2026-10-20)

- Mods = `MultiplayerAbility` (`multiplayer.bin`, 33) ; slots 1 à 3 pour les joueurs (`MultiplayerAbilityLoadOut`
  Default1 / Custom1..3, **joueur seulement**) ; slot 4 = pouvoirs de boss (`Boss*`).
- **Aucun champ de loadout pour les IA** dans les données : ni dans `RaceBookCharacter` (seulement `PerkLevel`), ni dans
  `air.bin`, ni dans les CSV. Le seul mod d'IA trouvé : `AmaxVehicle.BossAbilitySlot` (`amax.bin`), lié à la
  **voiture de boss** : Shannon (Mégane R26) BossAdditionalBlindfireShots, Carver BossNitroRift, Khan BossDoubleShield,
  Talon BossRepairBonus, Ayumi / Harumi BossShotgunBlindfire, Rhymer BossFansNitroGift, Natalya
  BossAdditionalShockDomes, Drayke BossShuntDamage. Modèles d'effets dédiés aux IA (`shuntbuildai`,
  `silentrunningai`…). Si les IA de course perso reçoivent des mods (rang `ai_average_mp_rank_*`) : **à établir**.
- Solo : `OpponentSetup` (`singleplayer.bin`) : `HealthOverride`, `AlwaysShields`, `OnlyAttacksPlayer`,
  `PerkSlotsOverride`, `PerkGiftTimer` / `PerkGiftTypes` (bonus offerts) ; `DifficultySettings.AIPerkUse`
  (`PerkToGrant`, `GrantTimeMin/Max`), `AIBalancingFileName` (le CSV). Rien de tel en course perso.
- **Lecture du Race Director (Hypothèse forte)** : chaque palier place un **groupe de 4 rivales** (drapeau 1,
  plafond 1,0) à ±5 m du joueur, et les 15 autres IA (plafond 0,84–0,87) à des écarts fixes (`distances`, m, positif
  = derrière le joueur). Palier 1 : toutes derrière ; dernier palier : toutes devant (−210 m). Le groupe de rivales
  change de colonnes d'un palier à l'autre : le palier suit la place du joueur.

### Essai « meute de rivales » (2026-10-20)

- Hard modifié : les 19 IA avec le drapeau de rivale (ligne 4 = 1), des distances de −18 à +18 m, un facteur de 1,2 et le
  profil 900. Mesure avec `racegaps.py` (écart de chaque IA au joueur toutes les 20 s) sur trois courses gagnées par le
  joueur : Brighton 1, LA River 3 (Concrete Basin) et Sausalito 2 (Bay Area Tour).
- Résultat : **aucun rattrapage**. Les IA restent toutes derrière ; l'écart grandit sans cesse (la meilleure IA perd
  ≈ 10 m/s ; 2,8 km après 300 s à LA River) et ne se referme jamais. Le Race Director ne sait que **ralentir** les IA (un
  plafond) ; il ne les pousse pas au-delà de leur limite physique. Le peloton reste groupé derrière (**Fort**).
- **Essai adhérence** (`Air_Default` FrictionCoefficient 1,212 → 1,6, LA River 3) : **aucun effet** (même écart, IA
  217 → 216 km/h de moyenne). Joueur 270 km/h de moyenne contre 217 pour les IA (+25 %) : l'écart vient sans doute
  des **voitures** (rang moyen des IA Hard 44, `ai_average_mp_rank_hard`), pas du pilotage. À vérifier.
  **Correction (observation de l'utilisateur en jeu, 2026-11-09)** : le boost d'adhérence a bien un effet, mais
  localisé : dans les **grands virages serrés**, les IA gardent une vitesse élevée sans perdre le contrôle, alors que
  le joueur doit lever le pied. La moyenne sur le tour ne le montre pas. Essai concerné (`AI_FRICTION` ou
  `CAREER_AI_SURFACE`) non précisé ; à mesurer par tronçon de virage (**Moyen**).
- **Profil de vitesse le long de la piste** (LA River 3, tronçons de 400 m) : dans les virages, IA ≈ joueur (96–98 %) ;
  **en ligne droite, les IA plafonnent vers 240–250 km/h** (joueur 300–370 en enchaînant les nitros). Après chaque
  nitro, une IA reperd ≈ 100 km/h en 2 à 4 s (médiane sur 207 nitros), souvent sous sa vitesse d'avant ; joueur 65.
  Ce n'est ni la voiture (Audi R8, classe A jugée moyenne), ni une physique propre aux IA (`UseAiDynamics` = false
  pour les 81 voitures), ni l'adhérence.
- **Essai facteur 2,0** : identique au facteur 1,2 (même profil, même écart). Au-delà d'environ 1,2, le facteur du
  Race Director ne bride plus : **le freinage après nitro vient du pilote IA lui-même (code)** (**Fort**). Réglages
  candidats seulement en variables de débogage (`AmaxAI.DebugCar.CorneringBoost`, `AmaxAI.Perks.General.NitroCoolDown`),
  non modifiables sans toucher à l'exe.
- **Zigzag des IA** : régulateur de direction `AISteering` (`air.bin`, 6 profils ; `AI_Steering_Controller_Default`
  pour 52 voitures sur 81) : PID P ≈ 32, D ≈ 3,7 (peu amorti), visée `ForwardsDist` ≈ 15 m, `AIOffset` désactivé.
  **Essai D 7 + visée 20 m + ligne 0,55 → 1,0** (LA River 3) : oscillation latérale mesurée (écart au tracé lissé
  sur 2 s, médiane des IA) 5,2 → 3,7 m ; **rythme inchangé** (même écart au joueur). La ligne 0,55 n'a pas d'effet
  visible sur la vitesse.
- **Code IA (lecture seule de l'exe, 2026-10-20)** : les 70 variables `AmaxAI.*` sont des objets (constructeur
  `0x4F6BA0`, valeur en +0x24) ; défauts : `NitroCoolDown` 6 s (obj `0x1134F40`, lu en `0x4BCB8B`), `CorneringBoost`
  2,25 (lu en `0x4BDFB6`), `Friction` 1,05 (`0x4C01EE`), `Torque` 0,1, `TorqueDamp` 5, `AirForce` 1000 ; contrôleur de
  direction `SteeringRate` 30 / `SteeringTimeStep` 0,03 (module `0xB05xxx`).
  Application des commandes : `0x4C28F0` (accélérateur, frein, direction bornés à [0,1] / [−1,1]). Aide au freinage du
  joueur : si vitesse (`voiture+0x134`) > **vitesse cible de piste** (`+0x36C` d'un objet de suivi) ×
  `BrakeTrackSpeedPercentage` → frein 1, accélérateur 0. La vitesse cible est écrite en `0xB0507A` : valeur de base
  (+0x40) × facteur borné à [0,2 ; 1] (`0xB04EE0`). Hypothèse : les IA freinent après un nitro parce qu'elles
  dépassent cette vitesse cible. À confirmer en lisant la mémoire pendant une course.
- **Vitesse cible des IA : confirmé en mémoire (2026-10-20, `aispeedrec.py`)**. Chaîne : gestionnaire IA `0x1134D88`,
  interface `[+0x2C]`, tableau `[I+0x4C]` ; objet de suivi = `[[tableau + 4·i] + 0x10] + 8` : `+0x134` vitesse (m/s),
  `+0x36C` vitesse cible (m/s, entière). Course LA River 3 (Hard modifié) : cible médiane 259 km/h (p90 306) ; en
  ligne droite 266–295 km/h, alors que le joueur roule à 330–360. **Nitros des IA (65)** : 232 → pic 354 km/h pour une
  cible de 266 → **retombée à 214 en 1,6 s** : la vérification de freinage s'applique aussi aux IA (**Confirmé**).
- **Origine de la cible** (`0xB04EC0`) : `octet[voiture][nœud][ligne] × échelle (+0x354)`, puis × facteur borné à
  [0,2 ; 1] (d'où l'absence d'effet des facteurs > 1 du CSV). Les tables d'octets (m/s) sont **calculées au chargement
  pour chaque voiture** (`0xB178B0`, 11 lignes, deux passes, message « SECOND : Potentially bad data ») en simulant
  sa physique (`0xB11E00`) : c'est la vitesse que la voiture peut tenir **sans nitro**. Dispersion entre voitures sur un
  même nœud ≈ 19 km/h. Pas de table dans les fichiers du niveau.
- Conséquence : un nitro d'IA est toujours « coupé » par le frein dès qu'il dépasse la vitesse sans nitro. Leviers
  possibles sans toucher à l'exe : la physique des voitures (touche aussi le joueur), ou l'échelle `+0x354`
  (origine à trouver).
- **Échelle `+0x354` de la vitesse cible = adhérence de surface vue par l'IA** (`0x4BF9F0`, écrite en `0x4C01F2` /
  `0x4C0297`). Trois sources : (1) initialisation = variable de débogage `AmaxAI.DebugCar.Friction` (1,05) ; (2) normal =
  surface sous la voiture (`0x7BC290`) : `GripScaleStatic + (GripScaleDynamic − GripScaleStatic) × min(v / GripScaleDynamicSpeed_Mph, 1)`
  (`racingphysics.bin`, `RP_SurfaceMappingList.properties` : Tarmac 1/1, Dirt et Grass 1 → 0,8 à 60…) ;
  (3) si l'épreuve a `OverrideAISurface` : `OverrideAISurfaceValue` bornée à **[0,8 ; 1,5]**, pour les IA seulement.
  Lu en course (LA River 3) : 0,80 à 1,00 selon les voitures.
- `OverrideAISurface` n'existe que dans `AmaxEvent` (**carrière**, `singleplayer.bin` : 15 épreuves sur 86 à True / 1,0 ;
  `splitscreen.bin` n'a aucune épreuve). La course perso (`MultiplayerRace`) n'a pas ce champ : **en course perso, pas
  de levier « IA seulement » sur la vitesse cible** sans toucher à l'exe ; en carrière, `OverrideAISurfaceValue` 1,5
  relèverait la cible des IA (à tester).
- Lu en course perso (2026-10-20) : la configuration lue par l'IA (`[0x111EDBC]+8`) a le drapeau +0x51 à 0 et la valeur
  +0x54 à 0 ; les IA prennent l'adhérence de la surface (0,94 à 1,0). Rien dans `MultiplayerRace` ne remplit ce
  drapeau : **pas de levier en course perso** sans écrire en mémoire ni modifier l'exe (interdits).
- **Essai carrière `OverrideAISurfaceValue` 1,5 (86 épreuves, T1E0 Barcelona Oval)** : appliqué (adhérence lue 1,5
  pour toutes les IA). Cible médiane 223 km/h (p90 236), IA 198 km/h, joueur 227. **Le freinage après nitro reste** : 78
  nitros, pic 251 pour une cible de 223 → retombée à 185. La cible en ligne droite reste la vitesse de pointe sans nitro
  (limitée par la physique, pas par l'adhérence). Gain dans les virages : non mesuré (il manque une course de
  référence sans le mod).
- Pistes restantes : la physique des IA (`AI.Air_Default` : FrictionCoefficient 1,212, BrakingCoefficient 1,0), la
  ligne 0,55 (rôle inconnu), les variables `AmaxAI.DebugCar.CorneringBoost` / `AISpeed`.

### Course perso (LAN) : Easy / Medium / Hard (2026-10-20)

- `events/multiplayer_easy|medium|hard.csv` sont **identiques sauf la ligne des facteurs** (plafond de vitesse) :
  Easy 0,8 pour les 3 premières IA, 0,60–0,62 pour les autres ; Medium 0,99 puis 0,79–0,81 ; Hard 1,0 puis 0,84–0,87.
  Mêmes distances (−210 à +200), même ligne 0,55, mêmes profils (« Difficulty 1..10 », tous identiques entre eux),
  mêmes préférences (Balanced, Defensive Rules 1, Aggressive, Short Distance, Catch Up, Nitro…).
- **La difficulté de la course perso = uniquement le plafond de vitesse des IA.**
- `multiplayer_default.csv` : 1 palier, profils par défaut, facteurs 0,75–0,90, distances 0.
- `MultiplayerConfig` : rang multijoueur moyen des IA easy 4, medium 24, hard 44 (écart 5) : sans doute leurs
  voitures et mods.

### Boss : profils et duels (2026-10-19)

- `AIPerkSkillz`, somme sur les 8 bonus (max 8) attaque / défense / esquive : **T9 Shannon (900) 8 / 8 / 8, le seul
  profil à 1,0 partout** ; Tier 10 Skills (70) 8 / 8 / 2 ; Natalya (500) 5,95 / 4,11 / 1,9 ; Drayke (400) 5,5 / 4,83 /
  1,9 ; Carver (800) 5 / 4 / 1,6 ; Khan (200) 4,95 / 3,75 / 1,7 ; Talon (600) 4,9 / 4 / 1,9 ; Rhymer (300) 4,8 / 4 /
  1,6 ; Shannon T1 (1000) 4,5 / 4 / 1,65 ; Ayumi/Harumi (700) 4,45 / 4,25 / 1,6. Versions EASY plus faibles.
- Racing 0,5 et Aggression 0,5 pour **tous** ; Blocking, Slamming, Mistakes à 0 pour tous (personne à 1,0).
- Duels `events/bossbattlet<N>_<diff>.csv` (1 IA ; 2 pour T7 les jumelles et T9) : Easy = profil EASY du boss,
  facteur 0,65–0,8 ; Medium = profil du boss, 0,75–0,97 ; **Hard = profil générique Tier 10 Skills (70) pour tous
  les boss**, facteur 0,89 (T1), 0,91 (T2), **1,0 (T3 à T8)**, 0,96 (T9 Shannon).

### Non trouvé (à faire)

- **Classement** : ni dans l'objet véhicule ni dans l'objet pilote. La structure `0x12260A8`
  (`GetVehiclePosition`, 20 cases de 0xD4 à partir de +0x10C8) est **vide pendant la course** (remplie
  à l'arrivée ?).
- **Palier IA actif**, **bonus détenus**, **tour en cours / progression**, **état accélérateur/frein**.
- Prochaine étape prévue : `deeprec.py` (enregistre aussi les objets pointés, profondeur 1) avec une
  séquence jouée et notée par l'utilisateur.

---

## 6. Adresses de `Blur.exe`

| Adresse | Rôle |
|---|---|
| 0x5871B0 / 0x5871F0 | décodage / encodage des noms KSLF |
| 0x585660 / 0x584700 / 0x5850D0 | chargement / validation / schéma KSLF |
| 0xC31F30, 0xB824A0, 0x49B310 | index du véhicule du joueur (Lua `GetPlayerVehicleIndex`) |
| 0xBBD420, 0xBBD460 | `C_MpResults` (objet fixe 0x12260A8) : place d'un véhicule / véhicule à une place (LAN, en ligne) |
| 0x4C5E20 | lecture du CSV de difficulté (RaceDirectorSystem) |
| 0xBC1E70 | préparation de l'épreuve |
| 0xBBDD80 | construction des chemins `.level` / `.aid` |
| 0xB11870 | constructeur de la classe à vtable 0xEC3A68 |
| 0xC6C4F0 / 0xC6C760 | Lua `GetCustomRaceCities` / `GetCustomRaceRoutes` (menu course perso) |
| 0x85DE70 / 0x85E530 | `AdvertManager::EnterZone_PostLoad` / initialisation (source AMAX, voir « Sources AMAX ») |
| 0x87DE10 / 0x723CF0 | données de pubs du niveau / position d'une pub par nom (source AMAX) |
| 0x41ADC0 / 0x488B20 | `C_GameWorld::UpdatePhysics` / `FakeVehicleSpeedState::Update` (source AMAX) |
| 0xBEC540 / 0xBE6200 / 0xBA6AC0 | Bolt `Trigger` / `C_PickupProjectile::CheckCollisions` / `KillPickup` (voir « Railgun ») |
| 0x4699F0 | `GetNumShotsAwarded` (3 tirs du Bolt) |
| 0xD5E170 / 0xB86D20 | `GetPrimaryProfilePicture` (vide sur PC) / `RequestRemotePicture` (source AMAX) |

Globales : `0x11AA04C` (jeu ; instance de l'application selon AMAX), `0xD44EE4` (→ +0x14 pilote D3D9), `0xDA89C8` (avatars), `0xDB4530` (joueurs du salon), `0x1134DC0` (→ profils IA), `0x1134DCC` (pilotes),
`0x1134E84` / `0x1134E9C` (listes de profils), `0x12260A8` (positions).

---

## 7. Communauté (Discord Blur / wiki AMAX)

- Pas de décodeur public des `.bin` / `.xt` connu (la page « outils » du wiki était vide en 2026-09).
  Depuis : le code source fuité (BlurRebuilt, 2026-10) contient les lecteurs et écrivains d'origine, et le Map
  Builder de Md écrit du KSLF (voir « Sources AMAX » et « Blur Map Builder »).
- « Md » a fait un éditeur de cartes (tracé 2D, objets 3D du jeu, compilation et installation, test en jeu
  avec IA), un réglage de bloom, et travaille sur le déblocage des FPS (la physique est calée sur 30 images/s).
- Un moddeur réactive le DoubleTap.
- Demande récurrente : circuits en sens inverse (« galère » selon la commu).
- 2026-10 : un joueur a fait tourner des cartes Mario Kart (.obj converti en `.level*`) avec Claude Code,
  Ghidra et des relevés **Process Monitor** filtrés sur Blur. Il joue avec les **fichiers dépaquetés**, ce qui
  appuie la règle « le fichier en clair passe avant le pak ». Son pack modifie `Blur.exe` : on ne l'utilise pas.
  TimberStalker : « ajouter des cartes, c'est dans les fichiers xt ; les fichiers de niveau sont plus durs ».
- Aib0t (créateur d'AMAX) publie ses recherches : `github.com/Aib0t/write-ups` et `github.com/Amax-Emu`. Selon lui,
  le **code source de Blur est public depuis mai 2026** et une build PS3 avec symboles circule depuis 2023. Détails dans
  « Sources AMAX ».
- Vidéo d'un moddeur (2026-10-14) : lieu « Flat Earth », circuit « Home Run v1 », lancé avec `Blur_mod.exe`
  (exe modifié) via Local Network → Custom Game.

## Audio et musique (2026-10-20)

- **Banques `.baf`** (`root.pak` `audio/*.baf` ; musiques dans `root_streaming.pak` : `ingamemusic.baf` 329 Mo,
  `ingamecustommusic.baf`, `menumusic.baf`, `vistamusic.baf`) : format « BANK » v4 décrit par vgmstream (`meta/baf.c`,
  Blur PS3 = même disposition). Entrées `WAVE` de 0x4C : codec +0x08, nom +0x0C, position absolue +0x2C, taille +0x30,
  fréquence +0x40, échantillons par canal +0x44, boucle +0x48, canaux +0x4B. Données alignées sur 0x800 dans les banques
  en streaming. **Codec 7 = ADPCM PlayStation, trames de 0x21 octets** (1 octet filtre/décalage + 64 quartets),
  entrelacées par canal ; codec 3 = PCM16. Outil : `blurbaf.py` (liste, décodage WAV ; **Confirmé** : décodage propre).
- `InGameMusic` : **24 morceaux** de course en 48 kHz stéréo (AtomicMoog, BLUR_track1..5, Bump, Coleen, Delucid,
  DemNaLikeMe, EverythingIsUnderControl, GadgetFunk, HarvestDance, LetThereBeLight, MakeItSo, Nothing2Step2, OnTheRun,
  PatPong, RedLaserBeam, Stompbox, SWAG, TeQuiero, ThatGirl, BLUR_menu). `InGameCustomMusic` = **musique adaptative déjà
  existante** : Checkpoint (`MX_Chk_Low/Med/High/Last`), Destruction (`MX_Destruct_Low/Med/High`), duels de boss
  (`MX_OOO_Boss_Lead/Neutral/Player_Leads`, intro par boss), chacun avec une piste `sync_loop` (PCM 16 Hz, repères).
- **Contrôleurs `audio/dat/*.dat`, format « JBOA »** (365 graphes : moteurs, roues, interface, ambiances, musique) :
  graphe d'objets (variables, portes, scripts, boucles, mixeurs, sorties ; constantes `ffff0000 <f32>`). Musique :
  `music_controller` (menu, chargement, jingles de circuit `VistaID`, morceaux de course `InGameMusic00..22`, fin de
  course), `music_boss`, `music_checkpoint`, `music_destruction`, `music_upmixer` (volumes, `DuckMusic`). Format
  interne : **à décoder**.
- **Entrées envoyées par le jeu aux graphes** (noms `*Input` / `*ActionIn`) : musique = `RaceStart`, `RaceFinishPass/
  Fail`, `LevelStart/Finish`, `MusicType`, `VistaID`, `BossID/Distance/RelativeSpeed`, `RacePosition`,
  `CheckpointTimeRemaining`, `DestructionTimeRemaining`. Ailleurs : `finalsubmix` = `PerkNitrousActivated`, `Wrecked`,
  tirs / impacts de chaque bonus, `CurrentHealthLevel` ; `ingameuistereo` = `MPPositionIn`, `PassedCheckpoint`,
  `HealthLow`, `Wrecked` ; `ingameui` = fans, `RaceFinished` ; `aisubmix` = bonus des IA. Piste pour une musique qui
  réagit aux actions : faire jouer des couches musicales depuis ces graphes (à condition de savoir ajouter des objets JBOA).
- **JBOA, structure (partielle)** : en-tête `JBOA`, u32 version 0x2000B, u32 taille jusqu'aux noms, u32 0, u32 nombre
  d'objets, puis objets à la suite `[u32 type][u32 nom = position dans la table de noms finale][paramètres]`.
  Références d'objet = index << 16 ; constantes = `0xFFFF` + valeur. Types vus : 1 / 32 / 40 entrées du jeu, 20
  variable, 52 variable lissée, 54 porte (seuil), 60 son en mémoire `[banque][son]`, 64 son en streaming
  `[banque][son]`, 73 mixeur, 189 script (bytecode, opcodes 0x1000–0x1317 : affecter, comparer, sauter, jouer).
- Morceaux de course : un objet par morceau (`InGameMusic00..22` → banque `InGameMusic` + nom du son) et un sélecteur
  `InGameMusicSelectorIndex` à **23 entrées** (valeur, poids 1). Ajouter un morceau = ajouter le son dans
  `ingamemusic.baf` (reconstruire la banque, données alignées sur 0x800) + un objet `InGameMusic23` + une entrée au
  sélecteur (+ mixeur si nécessaire), sans casser les index d'objets.
- **Ajout d'un morceau de course : Confirmé en jeu (2026-10-20)** avec `make_music.py` (« Shut Up And Drive » =
  `InGameMusic23`) : MP3 → ffmpeg 48 kHz stéréo → ADPCM (`blurbaf.encode_psx`, aller-retour 33 dB) → ajouté à
  `ingamemusic.baf` (entrée dans le remplissage avant 0x800, données en fin de banque, alignées sur 0x800, précédées de
  `DATA` + taille + 8) ; objet son ajouté **en fin de liste** du graphe (index 115 : aucune référence ne bouge) ;
  sélecteur 24 entrées (type 33 : `[33, nom, FFFF, 0, n]` + n × 8 mots `[FFFF, k.0, FFFF, 1.0, FFFF, 0, FFFF, 1.0]`) ;
  mixeur (type 73, n << 16 en +6, 17 mots par entrée dont `(19 << 16) | objet`) ; script de lecture (`[189, nom, long]`,
  n cas `[4887, sélecteur, k.0, 4353, cible]`, `4610`, n corps `[4096, objet, 0, 4610]`, cible = index de mot dans le
  script) ; script d'arrêt (`long | long << 16`, n × `[4096, objet, 1]`). Le morceau suivant est retiré au hasard à la
  fin du précédent (test forcé = boucle sur le même morceau, normal).
- Copie de test : `root_streaming.pak` → `.off`, ses 67 fichiers en clair dans `audio\` (le pak l'emporte sinon).
- **Volume des morceaux** (EBU R128, 60 s au milieu de chaque morceau) : originaux de −11,7 à −8,6 LUFS, médiane −10,2 ;
  `make_music.py` règle chaque ajout sur −9 LUFS (un peu au-dessus des originaux, pour passer sous les moteurs ; gain + limiteur à −1 dBFS). Morceaux entiers : originaux −12,2 à −8,7 LUFS.
- **La musique passe par `finalsubmix`** (entrée `MusicSurroundInput`, volume `MusicMixerVolume`), qui reçoit aussi les
  événements nitro, épave, tirs et impacts. Effets déjà présents : baisse de la musique sur les bonus
  (`MusicMixerPerkDuckAmount`), passe-bas pendant le nitro (`NitrousLowPass`), « bit crusher » selon les dégâts
  (`RGBBitCrusher`, `RGBMedium` / `RGBHard`). `system` : compresseur maître, fondus musique (`StartMusicFadeIn/Out`).
  C'est l'endroit où brancher une musique qui réagit aux actions.
- **Musique étouffée en épave : Confirmé en jeu (2026-10-20)** (`make_music.wreck_muffle`, `finalsubmix.dat`) : objets
  de contrôle ajoutés en fin de liste (variable `WreckMusicVariable`, courbe `WreckMusicCutOff` 0 → 0,02 / 1 → 1),
  ajoutés au minimum `PerkFilterCutOff` (type 42) qui pilote le passe-bas `PerkSurroundLowPass` du mixage final
  (musique, IA, décor ; pas la voiture du joueur) ; `WreckedInput` lance une copie de `RaceFinishedScript` qui met la
  variable à 0, `ResetLevelScript` la remet à 1. Formats : variable `[0x14, nom, f32]` ; courbe type 21 `[entrée,
  FFFF 1.0, n, x0, (FFFF y0), x1, (FFFF y1)…]` (un y peut être `(objet, 0)`) ; type 42 `(0x34 << 16) | n` + paires
  `(objet, 0)` ; scripts : `0x1004 val` empiler, `0x1002 objet<<16` affecter, `0x1000 objet<<16 arg` déclencher,
  `0x1202` fin. Des objets de contrôle placés après leurs lecteurs fonctionnent. Outil `jboadump.py`.
- Morceaux de course : 23 d'origine + 13 ajoutés (Rihanna + 12 de la sélection « BLUR reimagined » ; 8 retirés après écoute le 2026-10-21) = 36, sélecteur 18 + 18 + pile ou face. Rotation variée confirmée en jeu.
- **Sélecteur à plus de 32 entrées : défaillant (Fort)**. Avec 44 entrées, l'entrée n° 32 (« Rabbit In Your
  Headlights ») passait 3 courses sur 4 et les entrées suivantes jamais ; aucun sélecteur d'origine ne dépasse 23
  entrées. Contournement (`make_music.split_selector`) : deux sélecteurs de 22 (`InGameMusicSelectorIndex`,
  `…IndexB`) + un pile ou face (`InGameMusicGroupSelector`) tirés par `InGameLicensedMusicNextTrackScript`
  (`0x1000 objet 0` = tirer, `0x1200 script` = appeler) ; le script de lecture teste le groupe puis le bon sélecteur.
  Simulation : 44 tirages → 44 morceaux distincts. À confirmer en jeu.
- **Départ de course** : `RaceStartScript` tire lui-même le sélecteur (`0x1000 sélecteur 0`) puis appelle le script de
  lecture (`0x1200`), sans passer par `NextTrackScript` ; le morceau suivant n'est tiré qu'à la fin d'un morceau. Après
  la coupure en deux sélecteurs, seul le groupe A sortait au départ (2026-10-21 : 15 min d'originaux) ; corrigé :
  B et le pile ou face sont aussi tirés au départ (cibles de saut `0x1101` décalées de 6). Longueurs des
  instructions : `0x1000` 3, `0x1002` 2, `0x1004` 2, `0x1101` 2 (saut si vrai), `0x1200` 2, `0x1202` 1, `0x1317` 3
  (comparer) (`make_music.script_ops`).
- **Passer / couper la musique en course (2026-10-26, Fort, lu dans les données et le Lua ; pas encore testé)** :
  aucun message du moteur ne passe un morceau (`UIEnums.GameFlowMessage` n'a que `Start/StopIngameAudio` = tout
  le son). Mais `music_controller` : l'entrée `MusicType` → porte `MusicTypeGate` (seuil 0,5) →
  `MusicTypeResetScript` arrête le morceau puis, 0,5 s après, `RaceStartScript` tire un **nouveau** morceau si
  `MusicType` = 0, sinon reste muet. `MusicType` suit l'option audio « Musique » (`UIGlobals.OptionsTable.music_type`,
  appliquée par `Amax.UpdateAudioOptions(OptionsTable)`, comme `Screens\Shared\Options_Audio.lua`). Plugin
  `musicctl` : pause = option coupée, reprise = nouveau morceau (pas de reprise au même endroit), suivant =
  coupée puis remise. Entrées : toutes passent par la fonction Lua globale `MessageUpdate_Wrapper(msg, pad, …)`
  (`GuiBank.lua`) ; clavier peut-être par `UIButtons.GetKeyInput()`. Son d'indication : le Lua ne joue que des
  événements `UISystem.PlaySound(UIEnums.SoundEffect.X)` (`Forward`, `Backward`, `Toggle`…), pas un son par son nom.
  **Confirmé en jeu (2026-10-26)** : `Amax.Options()` donne la table (`UIGlobals.OptionsTable` est nil en course) ;
  morceau suivant sur **double appui L3** (message `LeftThumb` ; R3 = `RightThumb` ; la croix sert au jeu) et sur
  **ç / à** (`UIButtons.GetKeyInput()` renvoie `"CMN_9"` / `"CMN_0"`, `""` sans touche). Un appui maintenu n'envoie
  qu'un message, sans répétition ni relâchement : pas d'appui long possible. Des messages sans nom arrivent à chaque
  image (ne pas les journaliser). La pause a été retirée (la reprise tire forcément un nouveau morceau). Son : celui
  de `BossRaceLose` remplacé dans `ingameui.baf`. **Banques en mémoire** (`ingameui`, `frontendui`…) : un bloc
  `DATA` par son, dans l'ordre des entrées, collés, le dernier finit le fichier ; y ajouter des blocs alignés sur
  0x800 (méthode des banques de musique) a cassé d'autres sons en jeu : `blurbaf.replace_wave` reconstruit la banque.
  Traces Lua : `read_luamarks.py` (lecture seule de la mémoire).

## Blur Map Builder (MDPRO, v1.0.0, 2026-10-20) : ce que son code nous apprend

Source MIT lue le 2026-10-21 (zip de la page GitHub `MdPro64/blur-map-builder`, rien d'exécuté). Éditeur de circuits
complet (route, collisions, tracé IA, objets, lumière, surfaces, partage `.blurmap`).
- **Installation** : « Blur REBORN.exe » = copie de `Blur.exe` + 4 changements : **vérification de signature des paks
  coupée** (`0x8B667A` : `75` → `EB`) et `gamedata.pak` / `root.pak` lus dans `rebrn\` (chaînes `0xA668F8`,
  `0xA66628`, `0xA66978`). Il reconstruit des paks complets. Notre méthode (paks d'origine mis de côté en `.off`,
  fichiers en clair) évite toute modification de l'exe.
- **`.aid`** (complète nos notes) : point = 11 f32 `{x, hauteur, −z, largeur, a, b, c, inclinaison, d, h1, h2}` ;
  (a, −b) = direction latérale ; (c, d) = la même multipliée par le dévers, `inclinaison` = sa part verticale (= notre
  « vecteur +24 ») ; `hauteur`, h1, h2 = un « tube » où circulent IA et projectiles (mesuré sur LA River 6 : ligne IA
  route +7,8 / −2,9 / +7,8 ; Logic et portes à la hauteur de la route, sinon l'arrivée ne se déclenche pas).
  Table des liens en fin de fichier : point Logic p → points p−1..p+1 de la ligne IA et points de porte proches.
  **Longueurs de voie (échantillon +4) à 0 = gel au chargement** : la recherche de distance de freinage de l'IA
  (`0xB1A8B0`) fait le tour de la boucle à l'infini.
- **KSLF** : `kslf_write.insert_uid` ajoute une entrée **à sa place dans l'index trié** et renumérote toutes les
  références (u32 index de la section 4) et la première valeur de chaque ligne de la section 5. C'est ce qui manquait à
  notre `kslfwrite` (ajout de `ShannonEvil` dans `multiplayer.bin`).
- Divers : objets plaçables par location, limites 144 (décor, physique, animés) et 356 (cassables) ; IDs d'acteurs
  libres pris dans `0x7A000000..0x7AFFFFFF` ; plugin AMAX `quickstart` (lance une course LAN sur la carte) ; outils de
  recherche (`research/tools` : désassemblage, recherche des tours, des seuils).
- **Playlists (2026-10-21)** : `C:\Users\sanqu\Jeux_WII\Blur_musiques\<playlist>\` (hors dépôt), un dossier par
  playlist ; un dossier sans fichier audio dont le nom contient « original » = les 23 morceaux du jeu. Menu
  `Choisir la musique.bat` → `music_menu.py` → `make_music.build()` + `install()` dans la copie de test. Encodage une
  seule fois par fichier (cache `blur_extracted/music_cache`, clé = contenu + niveau visé) : première préparation
  ~1 min par morceau, ensuite ~5 s. `playlist()` construit le tirage pour n'importe quelle liste d'objets son : groupes de
  32 au plus (sélecteur du jeu + sélecteurs ajoutés + sélecteur de groupe), script de lecture réécrit, tirages ajoutés à
  `NextTrackScript` et `RaceStartScript` ; `play_targets()` simule le tirage et bloque si un morceau est inatteignable.
- **Qualité (2026-10-21)** : morceaux ajoutés en PCM 16 bits non compressé (codec 3, entrée 0x50 copiée des
  `*_sync_loop` : +0x3C fréquence, +0x40 16, +0x44 canaux, +0x48 0, +0x4C 0xFF ; `blurbaf.add_pcm_wave`) : **silence en
  jeu** pour les objets son de course (type 60) ; les seuls PCM du jeu passent par des objets type 64. Encodeur ADPCM
  avec recherche en faisceau (8) : 33,1 → 33,9 dB pour 15x plus de temps, abandonné. Plafond = ADPCM 4 bits du jeu
  (comme les originaux) ; sources actuelles MP3 192 kb/s.
- **Lecture « aléatoire en boucle » (2026-10-21)** : `make_music.shuffle_loop` : un ordre tiré à chaque préparation,
  variable `InGameMusicShuffleIndex` (type 20) ; script de lecture = cas sur la variable, chaque bloc joue son morceau
  puis range l'index suivant (`0x1004 val`, `0x1002 var`) ; `NextTrackScript` = appel du script de lecture ;
  `RaceStartScript` ne tire plus le sélecteur. `Tester le mod.bat` remélange à chaque lancement
  (`music_menu.py --remelanger`, choix mémorisé dans `Blur_musiques\derniere_selection.json`).
- **Modes d'effets audio (2026-10-23)** : `music_menu.py` propose oui / partiellement / non ;
  `make_music.build()` accepte `oui` / `partiel` / `non` et les anciens booléens. `oui` conserve les effets du jeu et
  l'étouffement en épave. `partiel` réduit de moitié la baisse des bonus, adoucit les courbes nitro (0,003 → 0,25),
  bouclier (valeurs initiale et écrites par scripts → 0,4) et épave (0,02 → 0,06), puis neutralise les effets de choc
  et le bit crusher. `non` retire le ducking des bonus, remplace `PerkFilterCutOff` par une référence vers une
  variable type 20 à 1, neutralise le ducking et le passe-haut des chocs, et fixe la profondeur du bit crusher via
  une variable type 20 à 32. Les filtres finaux affectent aussi les sons du jeu. Les graphes des trois modes ont été
  reconstruits et relus sans erreur. **Essai en jeu (2026-10-23, mode non)** : il reste un changement sonore à
  l'activation de tous les bonus sauf nitro et bouclier, et un autre quand la voiture a presque perdu toute sa vie.
  Les entrées JBOA responsables restent à identifier.
- **Mode « non » : les deux restes trouvés (2026-11-12, Fort, lu dans les graphes ; correction pas encore testée en
  jeu)**. (1) Dans `finalsubmix`, chaque bonus lance un minuteur dont la courbe (`BargeFireVolume`, `BoltHitVolume`…
  13 courbes, nitro compris) descend à `PerkVolumeViewportsDucking` (0 en solo) pendant environ 1 s ; ces courbes
  multiplient les mixeurs musique, réverb, IA, auditeur et DOPO (l'ancien correctif ne visait que la musique).
  (2) **`finalperksubmix.dat`** = second étage d'effets sur tout le mixage final (entrée `FinalSubMixSFXInput`) :
  bit crusher (bombe, choc, shunt), ring mod (barge, bolt, nitro reçu), flanger (shunt), passe-bas (réparation) et un
  passe-haut toujours actif dont la coupure = max (type 41, `HighPassFinal`) des courbes de charge des bonus et de
  **`HealthFilterCutOff`** (santé faible : `CurrentHealthPercentInput`, ~0,01 × 48 kHz). Dans les scripts,
  `0x1000 effet 0` = actif, `1` = court-circuité (`StartScript` met tout à 1). Correctif (`make_music`,
  `no_perk_volumes`, `no_perk_submix_effects`) : courbes de volume aplaties à 1 ; les 8 activations passent à 1 ;
  `HighPassFinal` = constante 0. **Essai en jeu (2026-11-13)** : plus de baisse de volume sur les bonus (Confirmé),
  mais en état critique le son devient **aigu** : c'est le passe-haut santé. `HealthFilterCutOffPercent` (sur
  `CurrentHealthPercentInput`) vaut 0,01 (≈ 480 Hz) dès 0,1, multiplié par `HealthFilterCutOffLevel` (type 55 sur
  `CurrentHealthLevelInput`) qui ne vaut 1 qu'au niveau critique. **La constante `(FFFF, 0)` comme unique terme de
  `HighPassFinal` (type 41) n'a pas pris en jeu** ; correctif : l'entrée de coupure du filtre `PerkSurroundHighPass`
  `(HighPassFinal, 1.0)` → `(FFFF, 0)`, même forme que `CollisionSurroundHighPass` : **Confirmé en jeu (2026-11-13)**, plus de son aigu. Effet de bord constaté : le battement de cœur de santé critique ne s'entend plus non plus (cause non établie, `ingameuistereo` est d'origine) ; accepté par l'utilisateur. Le battement
  `HUD_HealthLow` (`ingameuistereo`, 0,6 s, ~82 Hz, chaque seconde en état critique) n'était pas en cause : gardé.
- **Termes des objets min / max / produit (types 42 / 41 / 37)** : paires `(objet, 0)` avec l'index **brut** de
  l'objet, ou constante `(FFFF, valeur)` (ex. `PerkHitRingModDry` = `(28, 0) (FFFF, 1.0)`). La forme `objet << 16`
  ne sert que dans les scripts : l'ancien mode « non » l'utilisait à tort pour `PerkFilterCutOff` et
  `RGBBitCrusherDepthFinal`, remplacée par une constante (`make_music.set_terms`).
- **Russian Hill Route 1 Reverse (2026-10-21)** : `USA_SanFran_RussianHill_R` (nom ≤ 25 car. : plus long emplacement
  d'image libre `USA_LA_Downtown_FigureOf8`, n° 121 ; plus aucun emplacement libre ensuite pour ce format), texte
  `CRN_ROUTE_1_REVERSE` (partagé avec Brighton). La route a un raccourci (bloc `Carpark` + `JunctionCarpark`) : retirés du
  tracé IA avant l'inversion (`make_reverse.load_aid(drop=…)`) ; les IA ne prennent plus le parking, le joueur oui.
  Longueurs de voie nulles : 33, comme l'original (nœuds 0, 689, 690 = jonction de la boucle). À tester en jeu.
- **New York à l'envers (2026-10-22)** : `USA_NY_Dumbo2R` (« Route 2 Reverse », `CRN_ROUTE_2_REVERSE`) et
  `USA_NY_Dumbo_3R` (« East River Run », `CRN_NY_DUMBO_4`, nom de route prévu et jamais utilisé ; `CRN_NY_DUMBO_1`
  « Fulton Loop » est aussi libre). Tous les chemins alternatifs retirés du tracé IA (4 sur Dumbo 2, 6 sur Dumbo 3).
  Images dans les deux derniers emplacements de réutilisation (`USA_Amboy_Bowl`, 14 car. ; `USA_LA_LongBeachDocks_2`,
  23 car.). Un rebuild BPR avec ajout d'entrées a depuis été implémenté et validé hors jeu (voir 3.6 bis).
- **Test en jeu du premier lot inversé (2026-10-24)** : toutes les vignettes des routes inversées affichent un écran
  blanc ; Tokyo Bayshore Reverse laisse la voiture tomber à travers le sol ; le texte de la grille est à l'envers ;
  les bonus ne sont pas orientés dans le sens inverse. Le comportement des IA n'est pas encore évalué ; ne pas
  modifier leurs trajectoires avant cette vérification et la discussion prévue avec Claude.
- **Tokyo Bayshore Reverse, diagnostic de grille (2026-10-24)** : `RouteNumber=2` est conservé et correspond au 3e
  bloc Route de `levelphysics` ; la liste solo et la liste multi clonées ont chacune 20 UID uniques, sans UID partagé
  avec le pack source. Les grilles originales sont ~0,7 m (solo) et ~0,5 m (multi) sous les hauteurs des lignes du
  `MainLoop`; les anciens clones étaient ~4,5 m et ~6,1 m sous ces lignes. Correction candidate installée : interpoler
  la hauteur sur les 11 lignes du `MainLoop` en conservant l'écart original ; les 40 places ressortent à +0,34..+0,97 m.
  **L'utilisateur confirme en jeu que Tokyo est corrigé.** Le bloc de collision Route 2 commence par un objet type 2,
  non géré par `bmb_levelphysics.py`; hauteur réelle pas mesurée avec `trackrec.py`.
- **Sausalito inversé (2026-10-24)** : `USA_SanFran_Sausalito_1R` fonctionne en jeu ; `USA_SanFran_Sausalito_2R`
  fait tomber la voiture dans le vide avant le départ. Le reverse conserve `RouteNumber=2` et le bloc Route 2 est présent dans
  `Level.levelphysics` ; les UID des listes solo/multi clonées sont uniques et sans collision avec le pack source.
  Les places de la grille multi reverse sont proches du `MainLoop`; en solo, StartNumber 13/15 sont à environ 28 m/21 m
  des lignes, contre 12 m/6 m dans la grille solo source. La grille multi est à 1,5–1,8 m horizontalement du
  `MainLoop`, avec y relatif -1,5 à +1,2 m. Le mesh Route 2 type 0 lu par `bmb_levelphysics` n'a que 8 sommets / 12
  triangles et ne fournit aucun sol sous les grilles ; il ne mesure donc pas la vraie surface. Vérifier quelle liste
  le Custom Game sélectionne ; mesurer le sol au spawn avec `trackrec.py` si nécessaire. Cause non confirmée.
- **Trajectoire IA du Map Builder** : il ne touche pas aux 11 lignes ; il rétrécit le couloir de la ligne IA (position
  et largeur des nœuds de `Main`) à ~12 m autour d'une trajectoire qui coupe l'intérieur des virages (rayon ≤ 70 m =
  corde complète, lissage ±40 m). Piste pour améliorer nos routes inversées (à mesurer).
- **Rampe invisible (2026-10-23, Confirmé en jeu)** : East River Run (Dumbo 3 inversé) bloquait sur un quai (marche
  d'environ 2 m, à descendre dans le sens d'origine). `addramp.py` ajoute à `Level.levelphysics` un petit maillage
  de type route (copie du modèle d'objet de LA River : en-tête, table des surfaces, nœud racine, groupe, fin de 84
  octets), **inséré en premier objet** du flux `Main` (après `Head` + version), sans toucher aux objets du niveau
  (types 0, 2, 6, 7 selon les niveaux). Lecteur repris du Map Builder (`bmb_levelphysics.py`, MIT). Réglage final :
  45 m de large, 40 m avant la marche à 5 m sur le quai, départ enfoui sous la route (y 3,2), profil en S sur
  12 bandes (plat aux deux bouts : les IA ne décollent plus). Mesures prises en longeant la marche
  (`trackrec.py`).
- **Sons jamais utilisés (2026-10-26)** : 78 sons sur 2 732 ne sont référencés par aucun graphe `audio/dat/*.dat`
  (liste complète : [SONS_INUTILISES.md](SONS_INUTILISES.md), `unused_sounds.py`).
  Notables : `HUD_PlayerSecond` / `HUD_PlayerThird` / `HUD_RaceEndCountDown*` / `HUD_RGBMedium` / `HUD_PerksCountdown`
  (`ingameui`), `FE_Left` / `FE_Right` / `FE_Move` / `FE_EnrouteToNextEvent` (`frontendui`), `NitroDoubleWhine`,
  `NitroBackwardFireLFE`, `BargePickup` (`pickups` : restes du DoubleTap), `ROUT_002-OLD` / `ROUT_023-OLD` (anciennes
  voix), ambiances `amb_Shutoko_*_intro` (20 s), `amb_Amboy_*_air`, flaques `puddle_01..06`, alarmes de voiture,
  portes en bois, 19 impacts (`car_collisions`), quelques sons moteur ; `BLUR_menu` (402 s) dans `ingamemusic`.

### Map Builder 2.5.0 (scan du 2026-11-16, lecture seule, rien exécuté)

- Depuis la 2.0.0 (31/10/2026), réécrit en **C#** (`csharp/src` : `Bmb.Core`, `Bmb.App`, `Bmb.Cli`, ~40 000 lignes) ;
  une release tous les 2 à 4 jours (2.1 skins, 2.2 skins sur peinture unie, 2.3 paysage, 2.4 aperçu de l'éclairage et
  sons moteur, 2.5 murs et remplacement de voiture). Le README dit encore « plain Python » (partie développeurs).
- `Blur REBORN.exe` : 7 changements (`Setup.cs`) : signature des paks coupée (`0x8B667A`), `gamedata.pak`, `root.pak`
  **et `gamedata_boot.pak`** lus dans `rebrn\`, plus `0x72D54A` `74 12` → `EB 12` (rôle non commenté). Empreinte
  SHA-256 attendue = celle de notre `Blur.exe` (`dba0264b…`) : l'outil marche sur notre version.
- **`.aid`, drapeaux de route d'après le code source** (`mercury/library/ai/air/include/trackdata/trackdata.h`,
  `AITrackDataRoutes::ROUTE_FLAGS`) : 1 bouclé, 2 départ, 4 arrivée, 8 / 16 intermédiaires, 32 zone logique,
  64 embranchement, **128 embranchement dynamique**, **256 réapparition permise**, **512 nitro permis**,
  **1024 priorité de largage**. `GenAid.cs` n'écrit que 2, 4, 8, 16 et 64. Lecture du fichier : `amax/game/AI/AI_Amax.cpp`
  (vers les lignes 1680-1990) : après les noms de route d'entrée et de sortie et les drapeaux, si le bit 128 est mis,
  un numéro de règle (1 à 9) suivi de ses valeurs. Règles (`JunctionRule1..9`, appliquées dans
  `racedirector/cracedirector.cpp`) : ouvert / fermé fixe (1), selon une autre route (2, 3, 4, avec position `t`),
  alternance dans le temps (5), selon le tour du joueur (6 : tour égal, 7 : jusqu'au tour N, 8 : trois tours), après
  N voitures puis remise à zéro (9). **Pour Md et pour le projet G** (choix des chemins par les IA) : c'est ainsi que
  les circuits d'origine ouvrent ou ferment les raccourcis. **Fort** (code source), pas essayé en jeu.
- **Lecteur `.aid` d'origine** : `AmaxAIR::LoadVersionSix` (`AI_Amax.cpp`, version float 6.0). Par route : nom,
  route d'entrée, route de sortie (chaînes avec longueur), drapeaux, règle si bit 128 ; puis `noSamples` points :
  `x, y, z, width, tangentX, tangentZ, tangentXYZ (3), minY, maxY` (= nos 11 f32) ; puis `noLines` lignes par point :
  `curvature, distance, pointFlags, height, offset, surfaceFlags, yangle` ; enfin un cache de données (index + noms de
  route). Le jeu force un pas de 4 m (`SetStepSize(4.0f)`, comme Md), recalcule une partie de la courbure (« les données
  exportées ne sont pas exactes »), et **désactive les routes à embranchement dynamique au chargement** (une règle doit
  les ouvrir). **Fort** (code source).
- **Outils internes de Bizarre Creations dans la fuite** (`code/tools`, `code/amax/tools`) : `actor_studio` (éditeur de
  niveaux, export `XtBuildLevelPack.cpp`), `ai_converter` (enveloppe de Nexus), `scene_converter` / `model_converter`
  (`ExportGameScene.cpp` : écriture de `.level` / `.levelphysics`), `bizpak` (création et extraction de paks),
  `texture_converter`, `tex_atlas`, `maya_plugins` (`MayaToSorcery`, `CameraExportPlugin`), `LuaDebugger`. Référence
  pour les formats que le Map Builder écrit.
- **Lecture des outils (2026-11-16), Fort (code source, rien essayé en jeu)** :
  - `scene_converter/.../ExportGameScene.cpp` écrit trois fichiers : `Level.level` (blocs `Level` > `Header`
    (version S32 = 0) + `MdlDat`), `Level.levelphysics` (export du moteur physique **Gravity**) et `Level.levelrender`
    (`Render` : données de rendu, points d'échantillonnage de lumière, liste des lumières). Les blocs `NavDat` /
    `Advert` du `.level` sont donc ajoutés par une autre étape (non trouvée).
  - `.levelphysics` (lecteur : `mercury/library/physics/gravity/source/importer/Importer.cpp`) : `Head`, version,
    puis une suite de formes terminée par `0x0FFFFFFF`. Numéros de type = `E_ImportShapeType`
    (`narrowphase/Shape.h`) : 0 maillage de triangles, 1 maillage KD, **2 boîte**, 3 enveloppe convexe, 4 sphère,
    5 capsule, **6 cylindre**, **7 composite**, 8 contrôleur de personnage, 10 maillage instancié, 11 base de maillage,
    14 plan, 15 cône… Explique les types 0, 2, 6, 7 vus dans les niveaux et le « type 2 non géré » de
    `bmb_levelphysics.py` (Sausalito / Tokyo) : c'est une **boîte**.
  - **Signature des paks** (`amax/game/GameSystems.cpp`) : seul `cache/gamedata.pak` est vérifié (RSA 1024, clé
    publique `g_amax_publicKey`, `cache/gamedata.sig`) ; `root.pak`, `models.pak`, `shaders-speed.pak` et
    `root_streaming.pak` (sons en flux : musiques, ambiances) sont montés **sans vérification** ; `gamedata_boot.pak`
    n'est signé que sur console. `bizpak` peut aussi produire un hachage SHA-1 de 20 octets (`.hash`).
  - Limite d'acteurs du jeu (corrigé le 2026-11-16) : `kMaxNoActors = 512` (`GameActorList.cpp`) est déclarée mais
    **jamais utilisée** ; le monde est créé avec `MAX_NUM_ACTORS = 10000` (`GameWorld.cpp` l. 619,
    `RaceLogicCore/Data/RLDefinitions.h`), cohérent avec les 8 199 acteurs de Hackney. `MAX_NO_ACTORS = 6000`
    (`ActorDeclare.h`) sert au système d'acteurs générique. La limite pratique est la mémoire, non mesurée.
  - Attention : la branche `master` de BlurRebuilt contient déjà des retouches d'uKER (commentaires `[Blur2PC]`) ;
    « fuite intacte » n'est donc pas tout à fait exact.
  - Non lus en détail : `actor_studio` (110 000 lignes), `converter_shared` (16 000).
- Skins (`PlainSkin.cs`) : Md note que « la table des numéros d'images des matériaux est inconnue » ; à chercher dans
  `mercury/library/graphics` (`fx`, `vehicle`, `TextureResource`) du code source.
- Le remplacement de voiture (2.5) annonce « votre voiture visible en ligne » : seulement chez le joueur, avec des paks
  modifiés ; compatibilité avec AMAX à faire confirmer par Md.

### Map Builder 2.6.0 à 2.7.1 (notes de version + source au commit `bdff03ec`, lu le 2026-11-23, rien exécuté)

Releases : 2.6.0 (16/11), 2.6.1 (17/11), 2.6.2 (18/11), 2.7.0 (19/11), 2.7.1 (21/11). Fichiers : `Blur.Map.Builder.exe`
(~62 Mo) et `Blur.Map.Tester.exe` (inchangé depuis la 2.5.0). Niveau de confiance : **Fort** pour ce qui vient du code,
**Annoncé** pour ce qui vient des seules notes de version ; rien essayé chez nous.
- **Partage (2.6.0)** : fichiers `.blurmap` (carte + objets, paysage, surfaces, modèles importés, éclairage et ciel du
  lieu), `.blurcar` (carrosserie, sons, logo), `.blurskin` (tous les skins d'une voiture), `.blurpowerups` (2.6.2).
  « Build + install » choisit ce qu'il installe (cartes, voitures, skins).
- **Voitures perso** : tous les sons de conduite remplaçables (compresseur, turbo, rapports, retours de flamme,
  pneus, freins…), import mp3 / m4a / flac converti en wav ; flammes d'échappement placées à la main ; largeur avant
  et arrière séparée ; logo perso ; **export d'une voiture du jeu en `.glb`** (2.6.2 : une pièce par objet avec les
  noms du jeu : capot, portes, rétros, pare-chocs, feux, vitres, et par roue pneu / jante / disque / étrier).
  2.7.x : vitres vraiment transparentes sur les carrosseries importées, intérieurs peu réfléchissants (d'après le nom
  ou le matériau des pièces), badges à transparence posés sur la couleur voisine ; peinture des carrosseries
  importées désactivée (en cours). Voitures perso en ligne (2.6.1) : chaque voiture reçoit un **numéro fixe** pour
  que le jeu de l'autre joueur retrouve la même (sinon « Downloadable Content »), les deux joueurs doivent avoir le
  même `.blurcar`.
- **Onglet « Game tweaks » (2.6.1, Blur REBORN seulement)**, `GameTweaks.cs` :
  - Plus d'IA : `MultiplayerConfig.max_ai_per_console` (dans `multiplayer.bin` du pak de REBORN) passé de 6 à 19.
    Même levier que notre essai (plus haut : 49 → le jeu coupe à 20 voitures) ; Md vise directement 19. Son
    commentaire : nombre d'IA = le plus petit de (places libres, réglage « Add AI », joueurs × `max_ai_per_console`).
    En réseau, chaque jeu conduit une partie des IA : tous les joueurs doivent avoir les mêmes réglages.
  - IA plus dures : réécrit `gamedata/events/multiplayer_hard.csv` (sections de 9 lignes : vitesse max de piste à
    1,0, vitesse min ≥ 0,65, modèle de compétence = **70**, celui du boss le plus dur `bossbattlet5_hard`).
  - **IA avec mods** (patch de `Blur REBORN.exe`) : l'appel `OfflineValues` du réglage des IA (fichier `0x7F9502`)
    renvoie vers du code posé dans un trou d'`int3` (VA `0xDF3B20`) qui donne à chaque IA Front Runner + un mod parmi
    Splash Damage / Decoy Drop / Shielding Efficiency + un parmi Silent Running / Mastermine / ECM, tiré d'une table
    fixe par numéro d'IA (même résultat sur chaque PC). Compteurs et réglages dans de la mémoire libre après le modèle
    TLS (VA `0x1259F00..`). Un mode « Drifter » (2 IA qui dérapent : coup de frein à main en virage via l'appel
    d'aide de braquage à VA `0x4C2B7A`, voiture remplacée par la voiture drift de sa classe) est écrit mais **en
    attente** (son code compare le numéro d'IA à 0 au lieu de 2). Utile pour notre projet IA : points d'entrée du
    réglage et de la conduite des IA.
    **Posé chez nous le 2026-11-23** dans `Jeux_WII\Blur_test_hud\Blur REBORN.exe` (sha256 d'origine `3dad11a7…`,
    les 7 zones avaient bien les anciens octets ; sauvegarde `Blur REBORN.exe.avant_aimods`) avec
    `ai_mods_patch.py` (octets lus dans `vendor/GameTweaks.cs`, `check` / `on` / `off`). **Pas encore essayé en jeu.**
    - **Version DLL pour le pack LAN (2026-11-28, construite, pas testée en jeu)** : `natif/aimods/aimods.dll`
      applique en mémoire les 2 premières zones (appel VA 0xBFA102 → code de réglage VA 0xDF3B20) après vérification
      des octets ; le `Blur.exe` d'AMAX 1.2 a les mêmes octets aux 7 zones. Numéros des mods du jeu vendu (table
      valeur → nom vers 0x10F92xx, différente de l'énumération de la source) : 0 IronFist, 1 JumpTheGun, 2 FrontRunner,
      3 Drifter, 4 TitaniumArmour, 5 ShowyFlourish, 6 StableFrame, 7 BatteringRam, 8 DecoyDrop, 9 RoadSweeper (Magnetic
      Field), 10 Scrambler, 11 SplashDamage, 12 ShieldingEfficiency, 13 SafetyNet (Adaptive Shielding), 14
      ShieldedBoosters (Safety Net), 15 ShieldedBay, 16 ECM, 17 VampiricWreck, 18 Bribe, 19 FanFavourite, 20
      LaserSight, 21 SilentRunning, 22 LastGasp, 23 Mastermine ; **AdvancedRadar n'existe plus dans le jeu vendu**.
      Choix de l'utilisateur : emplacement 1 {0 1 2 4 6 7}, 2 {8..15}, 3 {16 17 18 21 22 23} (Drifter écarté : les
      IA ne dérapent pas). Emplacement 1 : la constante de Md (Front Runner) et son bloc Drifter mort (31 octets)
      remplacés par une lecture de table (VA 0xDF3BE8). Tables par numéro d'IA, tirage fixe. Test
      `test_aimods.c` (octets du vrai exe placés à leurs adresses) : 7 vérifications OK. Dans le pack avec la licence
      MIT de Md (`LICENSE_aimods.txt`), crédit dans le LISEZMOI.
    - **Largage des bonus par l'IA (source `VLC_Pickups_AI.cpp`, Fort)** : `EvaluatePickupChange`, emplacements
      pleins et un bonus sous les roues : lâche (sur la piste) une réparation si vie pleine, prend une réparation
      si blessée, prend un bonus préféré, pose sa mine. `DropPickups` : loin de tout humain, efface (sans le
      lâcher) son bonus à intervalle aléatoire (sauf un Shock à portée d'un humain), si
      `Perks.AI.DropWhenOutOfRangeOfHuman` (Debug::Bool 0x112C60C, vrai, constructeur 0x4F69E0 avec `Persist`, lu en
      0x47116F). Rien ne fait jeter un Shock « inutile » au 1er : l'IA le tire. Demande de l'utilisateur (Decoy
      Drop : que rien ne disparaisse) : `aimods.dll` met cette variable à faux au lancement (fil qui attend la
      construction, vtable + nom vérifiés). Pas testé en jeu.
    - **Plantage au départ (2026-11-28, City Breach R, 2 fois)** : vidages `Blur.exe.26544/26740.dmp` identiques,
      lecture de [0+0x4C] en 0x434E11 : `0x434E00(i)` demande l'entrée i du système de caméras (0x111B558, 4 entrées
      = une par écran) pour une voiture, reçoit 0. Chemin : 0x47283C → 0x46FA10 (remise en place d'une voiture,
      appelle 0x42B6E0 comme le réglage des mods) → 0x469DC0 (`[esi+0xA4]` = caméra de la voiture `[esi+0x28]`,
      seulement si 0x855650 rend un objet). Compteurs du patch de Md dans le vidage : 19 IA réglées, 19 équipées.
      Hypothèse : un mod de la liste de l'utilisateur fait passer une IA par du code prévu pour un joueur
      (caméra). `aimods.txt` : `Preset=player` / `md` / `off` pour trouver le mod en cause sans recompiler.
      Piste de l'utilisateur : Jump The Gun (géré par Hand of God, qui remet les voitures en place : vitesse à la
      remise en piste) ; retiré de l'emplacement 1 ({0 2 4 6 7}). À réessayer en jeu.
      **3e plantage (2026-11-28, `Blur.exe.17320.dmp`, même endroit, 22 min de course : remise en piste d'une IA)**.
      `edx` = `[esi+0x28]` = voiture en cause : 8, 16, puis 4 = Battering Ram / Titanium Armour / Stable Frame en
      emplacement 1 (aucune n'avait Front Runner ; sans mods : aucun plantage, utilisateur). `OnActivateSpecialFX`
      (`multiplayer.bin`) : ces mods (et Iron Fist, Scrambler, Shielded Bay, Last Gasp, Silent Running, Vampiric
      Wreck, Laser Sight, Drifter) ont un effet d'activation dont les versions Local / Internal se dessinent dans
      la vue de la voiture : pour une IA, pas de vue. **Fort** (corrélation 3 / 3 + mécanisme). Pack : seulement les
      mods sans effet : emplacement 1 Front Runner ; 2 Decoy Drop, Magnetic Field, Splash Damage, Shielding
      Efficiency, Adaptive Shielding, Safety Net ; 3 ECM, Bribe, Mastermine. Pas encore testé en jeu.
- **Zip du pack LAN v1 (2026-11-28)** : `Jeux_WII\Blur_Reverse_LAN_v1.zip` (30 Mo, 87 entrées : `Installer.bat`,
  `Desinstaller.bat`, `install.ps1`, LISEZMOI, `files` du build `reverse_studio16` + `aimods`). Reverses vérifiées
  en jeu par l'utilisateur ; mods des IA « sans effet » pas encore essayés en course.
  - Jonctions : sans règle du tout, les IA ne prenaient toujours pas City Breach R `AltThree` (le shunt si). La
    règle 9 est remise, état de départ « ouvert » (b = 1) sur les jonctions de `OPEN_JUNCTIONS` (hypothèse : règle
    de répartition qui bascule après N voitures pendant T s). Build `reverse_studio16`. Installé dans Blur_test, `lan_pack/files`
    rempli (77 fichiers, `aimods.dll` / `.txt` / licence compris).
- **Distribution publique « Reversed Maps » (2026-11-30, testé hors jeu, pas publié)** : même forme que Blur music.
  Dépôt public prévu `Ov3r-MAG1STR4L/blur-reversed-maps` (préparé en local dans `Jeux_WII\blur-reversed-maps` :
  README EN / FR = didacticiel débutant à confirmé, CHANGELOG), zip en release construit par `lan_pack/make_zip.py`
  (dossier `Blur_Reversed_Maps` sans version, dates fixes → même zip, même SHA-256 ; version `X.Y` dans
  `lan_pack/VERSION.txt`, X = `make_reverse.PACK_VERSION` vérifié). Installateur revu : sauvegarde **à côté de
  `Blur.exe`** (`Blur_Reversed_Maps_backup`, survit au remplacement du dossier du pack ; l'ancien `pack_backup` d'un
  essai v1 y est déplacé), réinstaller = remettre le jeu puis installer (mise à jour), messages FR / EN selon la
  langue de Windows, plus d'auto-élévation (comme Blur music : l'antivirus), refus clair sans AMAX / sans droit
  d'écriture / hors du dossier de Blur, `Check for updates.bat` (API GitHub releases/latest, rien téléchargé).
  **Le pack LAN écrivait `plugins.lua` avec BOM** (`Set-Content -Encoding UTF8`, PS 5) : même panne AMAX que
  drone_pack, corrigé (UTF-8 sans BOM, BOM d'origine retiré). Testé sur un faux dossier `Fake (x86)\Blur(TM)` :
  installation, réinstallation, désinstallation à l'identique (51 fichiers, lecture seule comprise), reprise d'une
  sauvegarde v1, avis de mise à jour (essayé contre blur-music-pack). Defender : aucune menace.
  **Contrairement à Blur music, le zip contient des fichiers du jeu modifiés** (49 sur 77 : `.bin`, `.loc`, `.csv`,
  `actorpack.xt`, `ui_frontend.bpr` 46 Mo…) et une DLL compilée (`aimods.dll`, MIT de Md) : à faire valider par
  l'utilisateur avant publication.
- **Limite des 20 voitures : pourquoi elle tient (code source, 2026-11-23, Fort)**. 20 est une constante de
  compilation, pas une donnée : `RaceLogic::MAX_VEHICLES` = 20 (`RLDefinitions.h`, 31 fichiers), `MAX_RACELOGIC_VEHICLES`,
  `MAX_LEVELSTATE_CARS`, `MAX_LEVELRESULT_CARS`, `MAX_NUMBER_AUDIO_CARS`, `PickupPositionActor::MAX_VEHICLES` = 20,
  `MP_CUSTOM_RACE_MAX_PLAYERS` = 20 (`CustomRace.cpp`). Elle fixe la taille de tableaux dans des structures et des
  statiques : état de course, résultats, journal envoyé au serveur (`GameLoggingManager`), états réseau compressés et
  en-têtes des replays, sons de proximité (8 tableaux), colonnes de lumière, classement (`VLC_PlayerRubberBanding`,
  `RaceModeDestruction`). S'y ajoutent les 20 places de départ des niveaux et les 20 colonnes des CSV de difficulté.
  `MAX_MULTIPLAYER_VEHICLES` = 50 ne concerne que le garage. Conséquence : passer à plus de 20 dans `Blur.exe` voudrait dire
  déplacer et agrandir des dizaines de tableaux et réécrire tous les accès (décalages compilés) : impraticable par
  patch. Voies réalistes : **recompiler** (BlurRebuilt d'uKER, constantes à changer, et alors plus compatible avec le
  multi AMAX) ; en données, ajouter des places de départ aux niveaux et des colonnes aux CSV. Le réglage
  `max_ai_per_console` ne sert à rien au-delà de 19 (déjà testé : coupé à 20).
  - Icônes de bonus perso (2.6.2, `PowerupIcons.cs`) : image rendue en blanc pur, teintée par le jeu, Bolt en 3
    variantes (3, 2, 1 tirs) ; **mises en attente** dans le code dès la 2.6.1 (« mal affichées en jeu »).
  - Textures nettes au loin (2.7.0) : Blur n'active jamais le filtrage anisotrope ; Md installe `aniso_fix.dll`
    (source `assets\aniso_fix.c`) dans `amax\dlls` (chargé par AMAX dans Blur **et** REBORN), Anisotropy 16. Activé
    par défaut, purement local. La DLL vérifie le code du jeu et ne fait rien sur un exe inconnu.
  - Sauter les vidéos de démarrage (2.7.1) : renomme `UI\movies\atvi.bik` et `BizarreSplash.bik` en `*.bmb_off` ; le
    jeu saute une vidéo qu'il ne peut pas ouvrir. **Touche aussi le Blur normal** (même dossier) : à ne pas activer
    dans notre dossier d'origine.
- **Objets animés (2.7.0)**, `AnimExport.cs` : uniquement des pièces que les villes du jeu utilisent déjà, types
  ajoutés au pack d'acteurs (copie de celui de Haruna) depuis les packs des villes :
  `DynamicObjActor` + `SplineMovementComponent` (métro de NY, bateaux de Long Beach), `TriggerRegion` →
  `ActivateMessage` → `MessageScript` → `MovementSplineMessage` (voitures de police de LA Downtown),
  `SpinnerMovementComponent` + `MovementSpinUpYAxis` (gyrophares de LA River). Constats de Md en jeu (2026-11-19) :
  le déplaceur sur chemin avance **par l'arrière** de l'objet (+180° à ajouter) ; un objet avec `EnableRespawn` 1 /
  `AnimStartTimer` 0,3 (les cônes de Haruna) ignore le message de départ tant qu'une voiture ne l'a pas touché (les 47
  objets mobiles des 7 villes ont 0 / 0,0) ; un script lancé par une zone a `RestartWhenFinished` = 0 (la boucle se
  fait avec deux scripts qui se relancent) ; la position d'une `TriggerRegion` est son coin bas, son centre =
  position + demi-taille. Tangentes des chemins : Catmull-Rom × 0,6 comme le jeu.
- **Route (2.7.0)** : texture d'asphalte 1K (au lieu de 256), route et sol plus auto-éclairés (lumière du lieu),
  image d'asphalte et de rustines perso.
- **Tests** : démarrage rapide (plugin de quick start) corrigé en 2.7.1 ; Play et Build ne regardent que le Blur de
  leur propre dossier (deux copies du jeu sur un PC marchent, 2.6.1).
- **Voitures perso : limites lues dans la source 2.7.1 (2026-11-24, `CarPanel.cs`, `Cars.cs`, `Ui.cs`, Fort ; rien essayé
  en jeu)**. 2.7.1 = dernière release (aucun commit après `bdff03ec`), installée le 2026-11-24 dans `Blur_test_hud`
  (exe sha256 `6063569e…`, ancienne 1.x et `maps` sauvegardées dans `_bmb_v1_backup`).
  - Deux modes : **nouvelle voiture** (« No - add it as a new car » : fiche `AmaxVehicle` clonée, classe A-D, stats
    libres dans la fourchette de la classe et sous un **budget de points = moyenne des stats de la classe** ; maniement
    de départ = la voiture « Body » de la classe ; 2 échappements au plus) ou **remplacement** d'une voiture du jeu
    (carrosserie, roues, son ; stats, classe et maniement de la voiture remplacée ; visible seulement chez soi en ligne).
  - **Limite principale : la place dans le `.model` de la voiture « conteneur »**. La carrosserie `.glb` est écrite
    dans les maillages existants de cette voiture, sans les agrandir : place = somme des sommets (V) et des index (I) de
    ses maillages. Accepté si V ≥ 1,1 × points soudés (UV comprises) et I ≥ 2,3 × triangles. Exemples des captures :
    Bowler Nemesis 16 128 points, Opel Astra Extreme 10 570. Un modèle d'hypercar (100 000+ triangles) doit être réduit
    (Decimate) à quelques milliers de triangles, sinon des pièces manquent en jeu. Outil générique (2026-11-25,
    Confirmé hors jeu sur un maillage d'essai : 251 904 → 6 000 triangles, 19 → 0,46 Mo) : `glb_reduce_blender.py`
    (glb/gltf/fbx/obj → `.glb` ~6 000 triangles, textures ramenées à 1024 px). Multipla « 1000tipla » de Sketchfab
    (JimiHadrix) : 2,3 M triangles et **non téléchargeable** (2026-11-25).
  - **Réduire une voiture (2026-11-25, Confirmé sur rendu Blender, pas en jeu)** : souder chaque pièce **seule**
    (coutures d'UV) et retirer ses faces en double (surfaces « deux côtés »). Sans soudure, Decimate bute sur les
    îlots (1000tipla : 24 000 au lieu de 6 000). Soudée avec ses voisines (autocollants sur la peinture), une pièce a
    des arêtes à 3 faces et Decimate s'arrête (10 600). Pièce par pièce : 6 170. Une grille en nid d'abeille
    (13 000 triangles, trouée) ne se réduit pas : à retirer. Un OBJ ouvert par un chemin relatif perd ses textures
    (`.glb` sans image).
  - **Voitures Assetto Corsa : `kn5.py`** (`.kn5` v6 → OBJ + MTL + PNG). En-tête `sc6969`, version, un entier en plus
    si version > 5 ; textures (nom, PNG/DDS) ; matériaux (shader, propriétés : nom + 9 flottants, échantillonneurs) ;
    arbre de nœuds : 1 = repère (matrice 4x4 en lignes), 2 = maillage (sommet 44 o : position, normale, UV, tangente ;
    index u16), 3 = maillage à os (76 o). Repère : y haut, z avant. Lecture contrôlée jusqu'au dernier octet.
    Groupes à retirer : `COCKPIT_HR` (habitacle détaillé), `WHEEL_*`, `SUSP_*` ; une partie de l'habitacle est
    rangée dans la carrosserie (à trier au cas par cas : la 1000tipla a un toit noir rangé comme un ciel de toit).
  - **1000tipla pour Assetto Corsa** (`Jeux_WII/tipla_src`, usage perso, auteur inconnu, « YI Design ») :
    667 000 triangles ; carrosserie sans habitacle 341 000 → `1000tipla_6000.glb` (6 170) et `_9000` (9 133).
    Sons (`sfx/*.bank`, FMOD, FSB5 Vorbis, 86 sons) : enregistrements de **Corvette C6 Z06** (`c6z*`) et de
    **Ferrari 458**, pas de la vraie 1000tipla. Map Builder prend un son moteur enregistré à un régime donné
    (`sound_rpm`, 3 000 par défaut) et des sons d'appoint (`OwnSound.Kinds` : turbo, rapports, pétarades, pneus).
  - **Sons extraits (2026-11-25)** : vgmstream r2168 (release officielle, `Jeux_WII/tools/vgmstream`),
    `vgmstream-cli -S 0 -o "?n.wav" x.bank` → 86 `.wav` 48 kHz dans `tipla_src/sfx`. Sélection renommée par type
    Map Builder dans `tipla_src/map_builder_sons` (moteur `c6zextaccmid`, turbo, rapports, pétarades `corvette2stepext`,
    dérapage). **Régime d'enregistrement non trouvé** : le `.bank` ne le donne pas lisiblement et la mesure de hauteur
    (FFT, autocorrélation, comparaison au ralenti) accroche des sous-harmoniques ; à régler à l'oreille dans Map Builder.
  - **Reconstruction au lieu de réduction : `retopo_bake_blender.py`** (2026-11-25, Confirmé sur rendu, pas en jeu) :
    carrosserie épaissie (Solidify 1,8 cm) + remaillage voxel 1,2 cm (835 000 triangles), faces cachées retirées
    (rayons, 13 directions), Decimate sur cette surface propre → coque de 5 098 triangles lisse, sans déchirure ;
    Smart UV + cuisson Cycles de la couleur du modèle détaillé (2048 px, ~3,5 min CPU) : livrée et autocollants nets.
    Vitres à part (400 triangles, matériau `glass`). Défauts restants : montants d'aileron anguleux, feux arrière
    flous, envers des tôles visible par les vitres. `1000tipla_rebuild.glb` dans `tipla_src/glb`.
  - **Essais pour garder les creux (2026-11-25, rendus Blender)** : Map Builder **ne lit pas les normal maps**
    (`ModelImport.cs` : « bump map (NOT read) ») ; le relief fin ne peut passer que par la couleur (occlusion cuite,
    gardée : `AO_MIN` 0,25, portée 25 cm) ou par des triangles. Échecs : groupe de sommets « détail » sur Decimate
    (les sommets à poids faible sont figés : 32 000 triangles quel que soit le facteur, tôles cabossées « comme
    après un train ») ; voxels de 8 mm (4 échappements visibles mais Decimate froisse les tôles, cuisson du capot
    abîmée) ; **Instant Meshes** (wjakob, `Jeux_WII/tools/instant-meshes`, option `--instant`) sur la tôle épaissie :
    coque en lambeaux (deux faces à 1 cm, arêtes visées de 5 cm), il lui faut un volume plein. Meilleur résultat
    automatique : voxels 12 mm + Decimate + occlusion + lissage 25° → `1000tipla_rebuild4.glb` (5 098 + 400).
    Pour aller plus loin : retouche à la main dans Blender, ou plus de triangles si Map Builder les accepte.
  - **Étude sur une pièce (2026-11-25, Confirmé sur rendu et mesure, pas en jeu)** : `docs/ETUDE_RECONSTRUCTION_1000TIPLA.md`.
    Méthode retenue **D2** (`etude_reconstruction/method_D_blender.py --normales`) : pièces et textures d'origine,
    budget **par surface** et non par densité, normales recalculées → 1,8 mm de formes perdues en moyenne contre
    27 à 32 mm pour Decimate uniforme, Instant Meshes et MeshLab au même budget. Une partie des « cabossages » vus
    avant venait des normales d'origine figées après réduction (ombrage), pas de la forme. pymeshlab installé
    (`pip --user`, 2025.7) ; lancer les scripts sans `python -I` (sinon le paquet utilisateur n'est pas vu).
  - **Voiture entière en D2 (2026-11-25, Confirmé sur rendu, pas validé, pas en jeu)** : `reduce_d2_blender.py`
    (budgets 6 000 / 7 000 / 8 000 en un passage, cache par pièce), contrôle `glb_check.py`, vues
    `render_views_blender.py` (avant vers −Y, flanc gauche vers +X). Rapport : `docs/etude_reconstruction/RAPPORT_D2_COMPLET.md`.
    Leçons : un plancher fixe ne suffit pas (baguettes chromées `Circle.026`, 12 008 tri. pour 361 cm², tombées à 8
    triangles étirés sur 3 m) → plancher par pièce selon l'écart (2 cm demande ~9 700 triangles, 3 cm ~4 300) ; une
    pièce trouée (calandre) bloque Decimate → « carte » (plaque fermée, couleur cuite) ; ne jamais donner à une pièce
    plus que ses triangles d'origine ; **l'export glTF coupe les noms d'images au point** : deux images
    `Circle.015_carte` / `Circle.027_carte` fusionnées en une (noms sans point désormais).
  - **Audit des détails de D2 8000 (2026-11-25, mesures + gros plans, rien reconstruit)** :
    `docs/etude_reconstruction/audit_details/RAPPORT_AUDIT.md`. Toutes les pièces présentes, matériaux / UV / textures
    gardés, aucune face retournée, aucune face double à l'origine : les pertes sont **géométriques**. Cause : tolérance
    absolue de 3 cm trop large pour les pièces fines ou petites (contours de vitres 23 628 → 245 tri., rétros
    3 808 → 54, feux 59 788 → 348, baguettes chromées 17 360 → 362) sans déclencher d'alerte ; montants d'aileron
    passés en carte à tort (512 tri. suffisent à 5 mm). Tout à 5 mm = 27 702 triangles ; détails visibles à 5 mm
    dans 8 000 sauf la moitié des feux (~8 600 pour tous les feux, ~9 900 avec les baguettes). Méthode proposée :
    tolérance relative à la taille, planchers par catégorie, carte seulement au-delà de ~2 000 tri. à 5 mm.
  - **D2 restaurée à 8 600 (2026-11-25, Confirmé sur rendu et audit, pas en jeu)** : `docs/etude_reconstruction/restauration/`.
    `reduce_d2_blender.py` accepte `--planchers`, `--plafonds`, `--cartes` ; 8 597 triangles, intègre ; détails
    (vitres, rétros, feux, échappements, montants d'aileron) tous sous 5 mm. **Faces retournées** : une réduction forte
    replie des triangles des pièces fines (jusqu'à 29 % retournés, invisibles dans Blur) → refusée au-delà de 1 % de la
    surface (+50 % de triangles). Le pare-brise `Fiat_Multipla_65` contient les lentilles des phares du pied de
    pare-brise : à traiter comme un détail.
  - **Étude jusqu'à 16 000 triangles (2026-11-25, chiffrée, rien reconstruit)** : `docs/etude_reconstruction/etude_16k/ETUDE_16K.md`,
    courbes de coût par pièce (`cost_curve_blender.py`). Tout à 5 mm = ~11 200 triangles, tout à 3 mm ~19 000. Une
    répartition **par tolérance** (proportionnelle à la taille, bornée 1 mm / plafond) bat la répartition par surface :
    à 8 600, plus rien au-delà de 7 mm (D2R : 23 mm sur la carrosserie). 12 000 = toutes les pièces ≤ 5 mm ;
    16 000 = ≤ 4 mm ; rendements décroissants au-delà de 12 000. Calandre : ~13 300 tri. en géométrie → carte.
  - **V8600 / V12000 / V16000 construites (2026-11-25, contrôlées en rendu, pas en jeu)** :
    `docs/etude_reconstruction/comparatif_16k/RAPPORT_COMPARATIF.md`. 8 466 / 11 794 / 15 745 triangles, intègres,
    127 pièces, aucune face retournée, détails de D2R protégés. Écart moyen pondéré 8,6 / 5,5 / 2,5 mm (D2R 9,4) ;
    pire pièce 15,5 / 10,4 / 4,0 mm. V16000 : **bande sombre de lissage sur la portière avant** (bord enroulé fondu
    par le lissage à 30°), à corriger avant essai. Les estimations des courbes sont justes à quelques mm près.
  - **Encadrements de fenêtres (2026-11-25, relevé par rayons + gros plans, rien modifié)** :
    `docs/etude_reconstruction/audit_fenetres/RAPPORT_FENETRES.md`. Ils manquent dans **toutes** les reconstructions
    depuis la première conversion : le tri « habitacle » (pièce entièrement dans le volume de l'habitacle) a retiré
    `Fiat_Multipla_96` (51 050 tri., joints et cadres noirs des vitres), `94.002/94.003` (montants) et `_135`, qui se
    voient de l'extérieur (5 652 cm² vus de côté). V16000 reproduit fidèlement sa base (mêmes boucles de bord, aucun
    trou). Restauration à 4 mm : ~1 780 triangles. Leçon : trier l'habitacle par **visibilité depuis l'extérieur**
    (rayons), pas par boîte englobante.
  - **V16000 + encadrements (2026-11-26, contrôlée en rendu, pas en jeu)** : `docs/etude_reconstruction/fenetres_16k/RAPPORT_CADRES.md`.
    15 644 triangles, 131 pièces, intègre. Faces gardées par visibilité réelle (`visible_faces_blender.py`, 72 caméras,
    côté avant, vitres transparentes) + 2 rangées, découpe et fusion (`trim_merge_blender.py`). Cadres 1 753 tri.
    à 5 mm, 1 854 pris aux autres pièces (tôles 4 → 5,8 mm). Fenêtres : 5 652 → 154 cm² manquants. **Découper une
    pièce la rend plus chère à réduire** (bords de coupe : `_96` 2 168 contre 1 386 tri. à 4 mm). **L'export OBJ de
    Blender change les espaces des noms en « _ »** : planchers ignorés en silence → `reduce_d2_blender.py` s'arrête
    sur un nom inconnu.
  - **La vraie limite de Map Builder est en POINTS, pas en triangles (2026-11-26, source `Ui.cs` `Fits`, Fort)** :
    place en points de la Bowler (16 128) ≥ 1,1 × points soudés du `.glb` (position à 0,1 mm et UV à 1e-5 près, coutures
    d'UV comprises : `CarGlb.WeldUv`) **et** place en index ≥ 2,3 × triangles. Donc ~14 660 points au plus. La 1000tipla
    avec cadres (15 644 tri.) en a 14 698 pour Map Builder → refusée de 37 points ; V16000 sans cadres (14 165 points
    comptés) passe. Le conseil « to about N triangles » du message est faux (formule sans le facteur 1,1 : il propose
    plus de triangles qu'il n'y en a). `glb_check.py` compte ces points (~0,5 % sous Map Builder, alerte avec 1 % de marge).
  - **Version avec cadres conforme (2026-11-26)** : `docs/etude_reconstruction/fenetres_points/RAPPORT.md`,
    `tipla_src/D2_fenetres_points/glb/1000tipla_cadres_15386.glb` : 15 386 triangles, 14 406 points comptés
    (≈ 14 475 pour Map Builder), intègre, 131 pièces ; 258 triangles pris surtout aux chromes (sans perte mesurée).
    À essayer dans Map Builder.
  - Vitres : posées dans les maillages `e_headlightcover*` (`veh_glass`) s'ils ont assez de place, sinon ancienne vitre.
    Peinture : triangles placés dans `e_exterior` (`veh_paint_b_c`) ; grisée en 2.7.1 pour les carrosseries importées.
  - **Piste pour lever la limite** (Hypothèse) : `blurmodel_write.py` écrit déjà des `.model` de taille libre ; agrandir
    les maillages du conteneur (jusqu'à 65 504 sommets par maillage, limite 16 bits) avant que Map Builder y écrive la
    carrosserie. Idée à proposer à Md.
  - **Dégâts localisés (source 2.7.1, `CarGlb.GlbModel` / `Place`, Fort ; pas vu en jeu)** : le conteneur est toujours la
    Bowler Nemesis (`Container`). Avant d'écrire la carrosserie, `Place(clear)` **vide tous les maillages sauf roues et
    pneus** (index ramenés à un seul sommet), puis écrit tout le `.glb` dans `e_exterior` et `e_interior` (pièces fixes).
    Une voiture importée n'a donc **ni pièces qui tombent ni pièces qui se déforment** à elle (capot, coffre, portes,
    rétros vides) ; seule la vitre reprend les coordonnées de dégâts du pare-brise. Pièces de la Bowler (noms lus dans
    `bowler_nemesis_stock.model`) : `e_bonnet`, `e_boot`, `e_door_left/right`, `e_mirror_frontleft/right`,
    `e_window_front/frontleft/frontright`, phares et feux, plaques ; os de déformation `m_Bonnet_Bone0-2Z`,
    `m_Bootlid_Bone0-2`, `m_Bumper_Front_Bone0-2`, `m_Wing_Left/Right_Bone0-2`. Piste : découper le `.glb` en pièces
    à ces noms et écrire chaque pièce dans l'élément du même nom (fonction à proposer à Md, ou écriture maison).
    Poids d'os donnés aux sommets importés : non lu.

## Voitures de NFS Most Wanted (2005) vers Blur : `mwgeom.py` (2026-11-24, Confirmé hors jeu sur la Ryback Vulcan)

Source : conversion « Split/Second Ryback Vulcan » pour NFS MW (Dynamitechips, Paradoz ; export Split/Second d'Elysium ;
redistribution interdite : usage perso/LAN seulement, rien dans le dépôt). Fichiers dans `Jeux_WII/firestorm_src`.
- `GEOMETRY.BIN` (écrit par NFS-CarToolkit) : conteneur `0x80134000`, table `0x00134004` (24 o : hachage, position,
  taille compressée, taille), une pièce (« solid ») par bloc **JDLZ** (LZ maison de Black Box, décodé dans `mwgeom.jdlz`).
  Pièce : `0x134011` (nom à +0xA0), `0x134012` (hachages de textures, 8 o chacun), `0x134B02` (groupes de 104 o après
  bourrage 0x11 : boîte, emplacement de texture à +24, 1er index à +68, nombre d'index à +92), `0x134B01` (sommets de
  36 o : position 3f, normale 3f, couleur u32, UV 2f), `0x134B03` (index u16 en liste de triangles). **Pièges** : les
  index d'un groupe pointent dans tout le tampon de la pièce, et `0x134B03` commence par un bourrage `11 11` (lu
  comme l'index 4369 = triangles en « spaghetti »).
- `TEXTURES.BIN` (TPK compressé) : table `0x33310003` (24 o), chaque texture = bloc JDLZ (ou HUFF, pas décodé) avec ses
  pixels puis une fiche de 0x9C o à la fin : nom à +12 (24 car.), hachage +36, taille +56, largeur/hauteur +68, format
  aux 12 derniers octets (`DXT1/3/5` ou 21 = A8R8G8B8). Hachage des noms = `h = h*33 + c` depuis 0xFFFFFFFF.
- Textures absentes du TPK = textures globales du jeu : `VULCAN_SKIN1` (peinture), `WINDOW_FRONT` (vitres).
- Les noms des pièces ne disent pas leur contenu (la Vulcan met pare-chocs et portes dans `LEFT_SIDE_MIRROR`,
  `RIGHT_SIDE_MIRROR` = copie de `BODY`, `HOOD` ≈ `LEFT_BRAKELIGHT` + le capot peint). Carrosserie complète : 95 000
  triangles.
- `mw2glb_blender.py` (Blender en ligne de commande) : garde les pièces choisies (`NOM:paint` = seulement la peinture),
  matériaux `paint` / `glass` / `interior` (noms reconnus par Map Builder), réduit (Decimate) et exporte des `.glb` de
  6 000, 9 000 et 13 000 triangles pour « Import body ». Pas encore essayé dans Map Builder ni en jeu.
- **Découpe par pièces de Blur** (`--split`, 2026-11-24, vérifiée sur rendu, pas en jeu) : composantes connexes classées
  par boîte englobante (réglée sur la Vulcan) en `e_bonnet` (2 334 tri.), `e_boot` (capot moteur arrière, 652),
  `e_door_left/right` (3 140), `e_mirror_frontleft/right` (1 808), reste `e_exterior` / `e_interior`. La conversion NFS
  **double** des pièces (même forme en peinture et en noir `DOOR_HANDLE`) : doublons noirs retirés (−7 500 tri.).
  `ryback_vulcan_13k_pieces.glb` = objets à ces noms ; Map Builder 2.7.1 les fusionne encore dans `e_exterior`.
  Ajout le 2026-11-24 : feux et vitres (`e_HeadLight_FrontLeft/Right`, `e_HeadLightCover_frontLeft/Right`,
  `e_BrakeLight_Left/Right`, `e_RearLight_Left/Right`, `e_window_front`, `e_window_frontleft/right`). **Bug corrigé** :
  renommer les matériaux en parcourant `bpy.data.materials` les retrie, certains repassaient et devenaient
  `black_trim` (textures perdues dans les premiers `.glb`) ; parcours sur `list(...)`.
- **Phares et vitres dans Map Builder 2.7.1 (source, Fort)** : vitre = matériau à transmission > 0,05, ou `BLEND` avec
  alpha < 0,95, ou nom contenant « glass » (pas « mask ») ; posée dans les verres de phares de la Bowler
  (`e_headlightcover*`, `veh_glass`) s'ils ont la place. `HideLights` **enterre tous les feux de la Bowler** (20 m sous
  le sol, boîtes des traînées comprises) : une voiture importée n'a ni phares allumés, ni feux stop, ni traînées.
- **Fichier `.blurcar`** = zip : `body/<glb>`, `logo/<png>`, `car.json`, `info.json`. Champs de `car.json` : `name`,
  `class` (0 = A), `base`, `icon`, `stats` (speed, acceleration, drift, grip, strength), `paint`, `net_id`,
  `body_glb`, `glb_fit` (turn, size, fwd, up, wb, track, track_r), `exhaust` (points x, y, z), `logo`, `wheels`,
  `sound`, `sound_own` / `sounds` / `sound_rpm`, `mini_icon`, `replace`, et des options cachées : **`paint_body`**
  (peinture du joueur sur les triangles de matériau « paint », désactivée dans l'interface « en cours »),
  `decal_alpha`, `clear_glass`. Les stats ne sont ramenées dans la fourchette de la classe (`Fair`) que sur une
  modification dans l'interface ; la tenue de route est interpolée par stat entre les voitures de la classe
  (`Handling`, sans borne : une stat hors fourchette serait extrapolée, non essayé).
- **« Classe S » (2026-11-24, construit, pas essayé en jeu)** : pas de vraie classe en plus (Map Builder et le jeu ne
  connaissent que A à D, `class` 0 à 3) ; voiture de classe A aux stats au-delà de la classe. `Handling` place chaque
  champ physique entre le min et le max des voitures de la classe selon t = (stat − min) / (max − min), **sans borne** :
  vitesse → `friction.airFriction`, `gears.finalRatio` ; accélération → couple / kg ; adhérence → grip avant / arrière,
  `downforce` ; glisse → 6 champs du train arrière. Vitesse max affichée et `GameplayTopSpeed` extrapolées pareil
  (`TopSpeed`). `strength` ne touche que la barre du menu (`UiStrength`). `Fair` (remise dans la fourchette) ne
  s'applique que sur une modification des stats dans l'interface, ou si la voiture « Body » ne correspond plus.
  Fichier : `Ryback Vulkan S.blurcar` (vitesse 12, accélération 12, glisse 3, adhérence 6, solidité 5). Fourchettes de
  la classe A (`blur_voitures.csv`, voitures utilisables) : vitesse 8-10, accélération 9-10, glisse 0-5,
  adhérence 1-5, 188-246 mph.
- **1er essai en jeu de la Vulcan (2026-11-24, retour de l'utilisateur)** : installée (REBORN). Défauts d'affichage
  sur la carrosserie (cause probable : doublons NFS peinture/noir gardés dans les `.glb` non découpés, surfaces
  superposées), **phares invisibles, seuls leurs halos** (texture à transparence : Map Builder n'en garde rien sur une
  carrosserie importée), **la voiture recule quand on accélère** (voiture concernée à confirmer). Corrigé dans
  `mw2glb_blender.py` : doublons toujours retirés, transparence gardée seulement pour `neon` / `sidelight`.
  Simulation de `Handling` sur `blur_voitures.csv` (10 voitures A utilisables) : aucune valeur négative pour la S
  (rapport final 5,72, frottement de l'air 0,82, couple/kg 1,70) ; mais la pente de la classe A est **positive** pour
  le frottement de l'air et le rapport final : monter la stat « vitesse » au-delà raccourcit la boîte et freine plus
  dans l'air. La liste exacte de Map Builder (`Pick`) peut différer du CSV.
  **Cause de la marche arrière (confirmée, lue dans `rebrn/gamedata.pak` construit)** : `RP_CarDynamics`
  `BMB_Ryback_Vulkan_S_physics` a `gears.finalRatio` = **−0,77** (Vulkan normale, vitesse 9 : 3,5575). Avec la liste
  de Map Builder, chaque point de « vitesse » au-dessus de 9 fait −1,4425 sur le rapport final et +0,1325 sur
  `friction.airFriction` (0,4925 → 0,89 à 12) : la stat vitesse ne peut pas dépasser 10 (rapport 2,115 ; 11 donne 0,673).
  L'accélération extrapole sans danger (couple `engineTorque_Rpm.yScale` 1 137 → 2 471 à 12). Nouvelle S :
  `Ryback Vulkan S v2.blurcar` (vitesse 10, accélération 12, glisse 3, adhérence 6). Pour dépasser la vitesse de pointe
  de la classe, il faudrait réécrire après Map Builder `GameplayTopSpeed` (`amax.bin`), `finalRatio` et `airFriction`
  (`racingphysics.bin`) dans le pak de REBORN.
- **`boost_car.py` (2026-11-24, essayé hors jeu sur une copie du pak, posé dans `Blur_test_hud`, pas encore en jeu)** :
  après un Build de Map Builder, réécrit dans `rebrn\gamedata.pak` `GameplayTopSpeed` / `UiMaxSpeed` (`amax.bin`) et
  `gears.finalRatio` / `friction.airFriction` (`racingphysics.bin`) d'une voiture perso. Méthode de `Pak.ReplaceFiles`
  de Map Builder : fichier recompressé ajouté à la fin (zlib si entrées de 64 o, sinon morceaux deflate de 64 Ko),
  entrée : +12 taille, +24 page (u64), +32 somme des ~crc32 par bloc de 32 Ko, +36 taille compressée, +44 SHA-1 du
  compressé (entrées de 64 o). Vérifié : les 591 fichiers du pak restent lisibles. Vulkan S : 260 mph, rapport final
  2,33 (estimé d'après la CCXR : 7 600 tr/min, rapports 0,59 × 4,2 = 221 mph ; la Vulkan a 7 800 tr/min et une 6e à
  0,93), air 0,40. Lanceur `Jeux_WII\Booster la Vulkan S.bat` (sauvegarde `gamedata.pak.avant_boost`). Un nouveau
  Build de Map Builder efface la modification.
- **2e essai en jeu (2026-11-24, captures de l'utilisateur)** : la S avance. Défauts : grands triangles noirs qui
  vont et viennent sur la carrosserie, phares avant sombres et non allumés, beaucoup de glisse, son moteur décalé.
  - Triangles noirs : le journal de Map Builder dit « 8734 triangles placés dans 12 trim parts », toute la place de
    la Bowler, **pièces d'habitacle (`e_interior`) comprises** ; hypothèse forte : la carrosserie qui déborde dans
    l'habitacle est dessinée avec l'éclairage de l'intérieur. Cause dans notre outil : après le renommage en
    `e_interior`, l'allègement de l'intérieur (×0,35) ne s'appliquait plus. Corrigé (×0,12 ; intérieur 686 tri.) ;
    6k installé à la place du 9k dans `Blur_test_hud`. Faces aussi réorientées vers l'extérieur (`outward`,
    6 arêtes à l'envers sur 10 000), au cas où.
  - Map Builder (`OneTexture`) gère les UV qui débordent (décalage par triangle) et les couleurs unies (pastilles de
    32 px dans un atlas de 1024) : pas en cause.
  - `boost_car.py` étendu : `HealthGroup` (Low), boîte de la CCXR `gearRatios` 2,62 / 1,94 / 1,47 / 1,14 / 0,74 /
    0,59 (la S a le son de la CCXR : le régime suit la vitesse comme le son l'attend), rapport final 3,285 pour
    ~290 mph, air 0,32, grip et adhérence latérale ×1,3, `rearTyres.forwardsGripScale` 1,6, appui 2,0. Repart toujours
    du pak de Map Builder (`.avant_boost`) ; empreinte `.boost` du pak écrit pour reconnaître un nouveau Build.
    Le pak est verrouillé tant que Blur REBORN tourne.
  - **Pilote sous la voiture** (capture du 2026-11-24, S cabrée) : voulu par Map Builder, `DriverOffset.vy` =
    celui de la Bowler − `DriverDown` (1,5 m) pour toute carrosserie importée (Vulkan : −1,253) ; il se voit dès que la
    voiture se lève. Références : Bowler (−0,007 ; 0,247 ; 0,147), CCXR (0,093 ; −0,247 ; 0,22), Opel (0,056 ;
    −0,183 ; −0,10). `boost_car.py --driver vx,vy,vz` pour le replacer (pas de valeur sûre pour la Vulcan).
  - Cabrage attribué au couple extrapolé (2 471) : `--torque` 1 700 par défaut. Appliqué le 2026-11-24 à 23 h 03 sur
    le Build de 22 h 37 (la carrosserie 6k attend encore un Build).
- Map Builder 2.7.1 dans une copie aux paks renommés `.off` : il exige `cache\gamedata.pak` et `root.pak` (sinon
  « A game file is missing ») et écrit `amax\plugins\plugins.lua` (refus si le fichier est en lecture seule).


## Projet J : circuit de NFS Hot Pursuit Wii vers Blur (2026-10-26, premier test hors jeu)

**Ce qui s'extrait de Hot Pursuit Wii** (Confirmé hors jeu, `stm2obj.py`). Chaque lieu est un fichier
`Data/Environments/LocationN/locationNM.stm` (~48 Mo, un par variante de lieu) : en-tête `STME`, `0x0101010F`,
`WI01`, nombre d'entrées (1 295 pour `location11`), puis entrées de 64 o (u32 type, nom 28 o, 8 u32 dont offset @+8
et taille @+12, big-endian). Types : 1 `.pvs` (visibilité), 2/3 `KDMetaData1.dat` / `kd1_0_0.dat` (6,7 Mo, arbre
spatial, sans doute collision), 4/5 textures `.tex` / `.mp1` (239 paires), 6/7/8 maillages en 3 niveaux de détail
(`.1f1`/`.011`, `.1f2`/`.012`, `.1f3`), un `.0` par objet (`Objt_Gen1_StartLineFlag_00`…).
- **La route est séparée du décor** : maillages `ROAD*` (278 pour Dubaï), décor `PVS*`, `bldg_*`, `arc_*`…
- Maillage : u32 0x18, f32 1.0, centre, u32 offset du bloc sommets @0x14, boîte (centre + demi-tailles) @0x28,
  nœuds de 0x38 o dès 0x40 (+8 = offset de liste GX). Listes GX Wii (`0x98` bande, `0x90` triangles), 3 index par
  sommet (position, normale, UV), sur 1 octet ou 2 selon 3 octets drapeaux après les 3 offsets du bloc sommets.
  Positions s16 x3 × **échelle par axe fixe pour le lieu** : x 1/17,565, y 1/76,8, z 1/18,818 (lieu ≈ 3 730 × 853 ×
  3 480 m, mesuré par les boîtes ; le rond-point sort rond). Normales s8 x3, UV s16 x2 (échelle 1/1024 supposée).
- Résultat sur `location11` (Dubaï) : réseau routier complet, 21 976 sommets (5 maillages sur 278 ignorés,
  index mal lus) ; lieu entier 599 316 sommets. Hors dépôt : `nfs_extracted/stm_work/loc11_*.obj`.
- Pas encore : textures liées aux maillages (champ `0x00A20000` des nœuds ? format `.tex` Wii = CMPR/I8 déjà lu
  par les outils NFS), tracé de course / IA (sans doute hors `.stm` ou dans `kd1_0_0.dat`), instances d'objets.

**Ce qu'accepte Blur Map Builder** (lu dans le zip 1.0.0, rien d'exécuté). **Aucun import de maillage** (pas d'OBJ,
FBX…). Entrée = `map.json` dans un `.blurmap` (zip) : ligne centrale `points` `{x, z, corner}`, largeur, ponts
automatiques, bonus, tours, décor de SON catalogue, caméras. Il fabrique tout le reste lui-même : morceaux de route
(clones de modèles du jeu réécrits, `cpmodel.make_mesh` : au plus autant de sommets / index que le modèle donneur),
collision plate + boîtes / tabliers (`physics/write_flat.py`), `.aid` (`gen_aid.py`), `actorpack.xt`, ville et route
clonées dans `amax.bin` (LA River 805, Haruna 1 395), entrée `multiplayer.bin`, noms `.loc`, minicarte, vignette,
dossier de niveau copié d'un niveau existant. Il produit des paks complets pour « Blur REBORN » ; ses fichiers se
posent en clair dans `Blur_test` (méthode de PASSATION).

**Chaîne réaliste ?** En deux niveaux :
1. **Tracé seul** (réaliste, court) : ligne centrale d'un circuit Hot Pursuit (milieu des maillages `ROAD`, ou du
   tracé de course quand il sera trouvé) → `map.json` → Map Builder → circuit au plan de Hot Pursuit, avec la route,
   le décor et la collision **de Map Builder** (sol plat, reliefs limités aux ponts).
2. **Géométrie Hot Pursuit visible** (gros travail) : il faut écrire des CPModel neufs (taille libre, textures DXT1)
   ou découper en morceaux dans des modèles donneurs, plus une collision `levelphysics` de la vraie route (notre
   `addramp.py` sait déjà insérer un maillage de type route). Les hauteurs de Hot Pursuit (y) seraient alors gardées.

**Prochaine étape concrète** : choisir un circuit de Dubaï (carte `HudMaps/route_N.twi`), extraire sa ligne centrale
des maillages `ROAD`, écrire le `.blurmap`, le construire avec Map Builder lancé en Python dans une copie séparée
(`setup_game.py` télécharge le lecteur de modèles BlurImportExport : demander d'abord), puis poser ses fichiers
dans `Blur_test` (à coordonner avec la session des routes inversées). Aucun circuit chargé en jeu à ce stade.
- **Circuit Hot Pursuit construit et installé (2026-10-26, à tester en jeu)** : route 1 de Dubaï. Ligne centrale =
  carte HUD `route_1.twi` recalée sur les maillages `ROAD` (corrélation FFT, échelle 4,3 m/pixel, 79 % des pixels
  sur la route), 90 points recentrés sur la route (moyenne des sommets à < 20 m), 4,2 km. Trou d'environ 600 m dans
  les maillages `ROAD` le long de l'autoroute du bas (tracé HUD seul à cet endroit). `world.json` : lieu « NFS Dubai »,
  route « Dubai Loop », largeur 24 m. Map Builder lancé en Python dans un dossier de jeu séparé `Jeux_WII\bmb_game`
  (copies de `Blur.exe`, paks, `levels\showroom` ; ni Blur REBORN ni plugin Amax ; `Construire NFS Dubai.bat`) :
  préparation lourde (catalogue d'objets 1,4 Go, mémoire saturée chez l'utilisateur), puis build OK.
  Il produit 45 fichiers neufs, le dossier `levels\flat_earth` (le 1er lieu garde ce nom de dossier, uids
  `FFFFFF20/21`, route `Flat_Earth_1`) et change 6 fichiers : `ui.bin`, `racingphysics.bin` (d'origine dans
  Blur_test) et `amax.bin`, `multiplayer.bin`, `cityandroutenames.loc`, `ui_frontend.bpr` (déjà moddés).
  **Fusion** : on remplace sa base (`base/unpacked/gamedata/xt`) par les fichiers de Blur_test et on relance
  `build.py --no-root` : ses ajouts se font par-dessus nos mods (100 → 101 routes dans `amax.bin`, 60 → 61 dans
  `MultiplayerConfig.routes`, aucune perdue). Vignette : son entrée ajoutée à NOTRE bpr (`blurbpr.rebuild`, 256 → 257
  images, les 256 identiques). `make_nfs_map.py` extrait le tout dans `blur_extracted\mods\nfs_dubai\files` ;
  installé dans Blur_test (sauvegarde des 6 fichiers remplacés dans `mods\nfs_dubai\backup_blur_test`).
  **Attention** : une réinstallation des routes inversées écrase ces 4 fichiers : relancer alors la fusion.
- **Matériaux et textures Hot Pursuit (2026-10-27, Confirmé hors jeu)** : sous-maillages = entrées de 16 o
  `(0, mat << 16, offset liste GX, n)` dans les nœuds ; une liste GX va jusqu'à la suivante, avec bourrage `0x00`
  (NOP) entre primitives (le 1er essai s'arrêtait au bourrage : bâtiments en morceaux). Matériau `mat` ≥ 0x8D =
  (mat − 0x8D)-ième entrée `.mp1` du lieu (routes → `road_*`, bâtiments → `bldg_*`, parkings → voitures) ; < 0x8D =
  table commune non trouvée (beaucoup de murs d'immeubles). Texture : en-tête 0x60 (u32 l, h, f32 l, h, mips,
  format @0x14, taille palette @0x1C, offset pixels @0x24, offset palette @0x28). Formats : `0xFB` CMPR (converti
  en DXT1 sans perte : tuiles 8x8, couleurs big-endian, index inversés) et `5` C8 (tuiles 8x4, palette RGB5A3).
  `stm2obj.texture_image`, `mesh(b, mat)`. Échelle confirmée par le portique de départ (24,7 x 5,8 m) ; « PVS_burj »
  = l'île Palm (Y), pas la tour.
- **`.model` de taille libre (2026-10-27, Confirmé hors jeu, à tester en jeu)** : `blurmodel_write.py` part du
  gabarit `sign_wetfloor.model` et remplace sommets, index (liste de triangles) et texture couleur de taille libre,
  puis corrige les longueurs des sections qui les contiennent (section = titre 8 o + u32 longueur + drapeaux ;
  données alignées sur pos % 16 == 12). Relu par le lecteur BlurImportExport : cube, et 3 000 sommets + 256x256 ;
  chaîne des sections cohérente. Limites : 1 matériau, ≤ 65 535 sommets, shader du gabarit, lumière propre
  (VERT de la texture matériau) car le niveau Map Builder n'éclaire pas les objets.
- **Premier bâtiment HP dans Blur (2026-10-27, à tester en jeu)** : repère HP = repère Blur en x/z (morceaux de route
  Map Builder à 3-4 m de notre ligne centrale), y + 324,8 (route HP à −323,8, sol Map Builder à 1). Emplacements
  uniques de Map Builder : arche de tour (`F1E20005`, à la ligne) et 11 morceaux de route (`F1A72101..15`). Le
  modèle `arch_lap.model` est remplacé par l'immeuble « en vague » (`PVS9992`, matériau `bldg_dub1_waveshaped`,
  864 sommets, faces doublées) exprimé dans le repère de l'arche (`make_nfs_map.hp_model`) : il doit apparaître à
  sa vraie place, ~130 m de la ligne. Original Map Builder gardé dans `nfs_models\arch_lap_mapbuilder.model`.
  **Confirmé en jeu (2026-10-27)** : le modèle se charge sans plantage et s'affiche à sa place (socle et dalle de
  toit visibles), très clair : texture surtout blanche + lumière propre (VERT 160) à baisser. Décor Map Builder
  coupé (`scenery` à faux sauf feux et arche) : il remplit alors ses listes de copies cachées sous le sol (y −299).
- **Collision de la vraie route HP (2026-10-27, à tester en jeu)** : `make_nfs_map.road_collision` prend les
  triangles des maillages `ROAD` à moins de 40 m de la ligne centrale (16 065), hauteur HP + 324,8, en 63 objets
  de type route (≤ 255 triangles / 256 sommets) insérés en tête du flux `Main` (`addramp.insert_objects`,
  `addramp.mesh_object` : gabarit = 1er objet du niveau Map Builder, dont la table de surfaces est petite ; celui
  de LA River copie 25 540 entrées, 100 Ko par objet). Le sol plat de Map Builder (y = 1) reste dessous en secours.
  Profil de la route 1 : 0 à 3 m, quelques pointes (ponts au-dessus). Le `.aid` reste plat pour l'instant. **Confirmé en jeu** : la voiture suit les bosses de la route HP.
- **Plafond de taille d'un `.model` (2026-10-27, en jeu)** : 11 modèles de route de 846 à 17 439 sommets →
  crash au chargement (aussi avec textures carrées 256 et < 32 767 index) ; seuls les 6 de 1 353 sommets ou moins
  → charge. Plafond supposé : 65 535 o de sommets (3 276 à 20 o). Route refaite en sommets partagés et morceaux
  ≤ 3 000 sommets : asphalte x4, terre x2, glissières, flèches, lignes, bandes rugueuses, sable dans les 11
  emplacements (manquent talus, panneaux, bordures…). Mips : jusqu'au grand côté (gabarit 32x128 : 8 niveaux).
  Face avant = cross(b − a, c − a) du côté de la normale (36/36 sur le gabarit). Murs lumineux Map Builder
  (`edgewall01.model`) remplacés par un triangle minuscule sous le sol (leur collision reste).
- **Cause réelle du crash au chargement (2026-10-27, Confirmé en jeu)** : pas la taille seule. Les 5 crashes ont
  lieu au même endroit, `Blur.exe` 0x6DB2EB (lecteur de la structure « ARCH » d'un modèle : octet de type 0/3/autre
  puis objet), `0xC0000005`. Nos modèles issus d'un même gabarit gardaient ses identifiants internes avec des
  tailles différentes. **Correctif qui marche** : identifiants de texture uniques (`cpmodel.new_texture_ids`, sel
  par modèle) + **tous les modèles d'un même gabarit à la même taille** (1 500 sommets, 3 213 index, texture
  256x256, compléments = sommet répété / triangles vides) - comme Map Builder (ses clones font tous 132 670 o).
  Résultat : route HP visible (asphalte, lignes, flèches) + immeuble, chargement OK, la voiture roule dessus.
  Reste : murs manquants par endroits, défauts de texture, terre / glissières / bordures faute d'emplacements.
  Le plafond de 1 500 sommets n'est peut-être plus nécessaire (non retesté). 3 000 sommets : OK en jeu.
- **Vraie table des matériaux HP (2026-10-27)** : dans l'entrée `.pvs` du `.stm`, fiches de 0x160 o (nom 0x40,
  en-tête 0x20 souvent `00 00 41 1C DC DD`, 4 emplacements de 0x40 : nom du `.tex` sans sa 1re lettre + paramètres).
  Matériau m ≥ 0x9D = fiche (m − 0x9D) ; sa texture = 1er emplacement (le nom de fiche est souvent celui du
  matériau voisin : se fier à la texture). Validé par l'orientation : asphalte → road_plaintarmac, verticales →
  murs de tunnel / glissières, bas-côtés → sable, trottoirs → pavés. m < 0x9D : autre table, pas trouvée (murs
  d'immeubles). L'ancienne règle « m − 0x8D-ième .mp1 » était fausse (l'« immeuble en vague » = panneaux).
- **Tracé de Dubai Loop (2026-10-27)** : recentré sur l'asphalte HP (point / 10 m, milieu des bords, 3 m max par
  passe pour ne pas sauter sur une route voisine), guidé par le dessin de l'utilisateur sur le plan des routes
  (trait vert extrait de l'image, 89 % sur une route sans recalage) ; 432 points, 4,35 km. Départ au portique HP
  (`Objt_Gen1_StartLineFlag`, −571 ; −282) via `start_m`. Sens de course HP pas encore confirmé.
- **Décor HP en jeu (2026-10-27, Confirmé en jeu)** : 110 modèles de décor + 12 de route, **10 000 sommets
  chacun : chargement OK** (le plafond de taille n'existait pas : seule comptait l'unicité des identifiants +
  même taille). Map Builder (copie `bmb_game`) patché : `build.py` lit `NFS_COUNT` et ajoute des entrées
  `tower_nfsKKK` (GameModel `F1E40000 + 2k`, DynamicObjDef `+ 1`), `road_layout.py` pose un acteur par entrée à
  l'origine. `make_nfs_map.rebuild_all` refait tout.
- **Textures du décor : encore fausses (2026-10-27)**. Table des textures du `.pvs` : 255 noms complets de 36 o.
  Matériaux < 0x9D : hypothèse « index direct dans cette table » non prouvée (test d'orientation sans signal net).
  Matériaux ≥ 0x9D : beaucoup de fiches « Material #… » portent dans leurs emplacements le nom de texture de la
  fiche précédente (reste d'export : des immeubles se retrouvent avec des panneaux de virage). Le vrai lien
  matériau → texture reste à trouver (paramètres des emplacements, en-tête de fiche : champ 2 à +0x54 ?).
  Vu au passage dans le `.pvs` : sections `main_1`, `shortcut_1a`, `shortcut_1b` (vers 0x3889C) = sans doute
  les tracés de course HP, et `sfx_reverb_*`.
- **Ça rame (2026-10-27, retour de l'utilisateur)** : nos modèles sont tous posés à l'origine avec une boîte
  englobante de toute la ville et une distance d'affichage de 5 000 m : le moteur ne peut rien écarter. À faire :
  découper le décor **par zone** (et non seulement par texture), poser chaque acteur au centre de sa zone (boîte
  serrée), baisser `DrawDistance`, et utiliser les niveaux de détail HP (`.1f2` / `.1f3`) pour le lointain.
  Blur fait déjà l'élimination de ce qui n'est pas vu, à condition que les boîtes soient petites.
- **Reprise : textures du décor (méthode demandée par l'utilisateur, 2026-10-27)**. Ne pas toucher à l'attribution
  actuelle tant que la correspondance n'est pas démontrée ; scripts de diagnostic séparés :
  1. planche de contact de toutes les textures extraites (identifiant réel, nom, dimensions, format), décodage vérifié ;
  2. audit CSV des 122 modèles : sous-maillages, matériaux, champs numériques des fiches (avec offsets binaires),
     textures utilisées aujourd'hui ;
  3. test visuel automatisé : un immeuble reconnaissable, une route connue, un panneau ; mêmes géométrie et UV,
     textures candidates, planche de comparaison ;
  4. analyse binaire : fiches à texture connue contre fiches fausses ; aucun champ n'est un index sans preuve ;
  5. diagnostic séparé des 4 causes : référence de texture, UV, décodage, paramètres du matériau / shader ;
  6. validation sur plusieurs matériaux et modèles, preuves et incertitudes notées ; corriger seulement ensuite.
  Puis les performances (découpage par zone, boîtes serrées, distance d'affichage, niveaux de détail HP).
- **Diagnostic des textures du décor (2026-10-27, scripts `nfs_diag/`, sorties hors dépôt dans
  `nfs_extracted\stm_work\diag`)** :
  - `d1_textures.py` : planche + CSV des 255 textures ; décodage CMPR / C8 sans erreur (2 textures vraiment unies).
  - `d4_dolphin.py` : comparaison au dump Dolphin existant (`Dump\Textures\SNHE69`, 13 417 images du 19/09) :
    **239/255 identiques** (écart < 8/255), les 16 autres sont des textures à transparence (arbres, grillages,
    herbe) comparées en RGB seul. **Cause « mauvais décodage » écartée.**
  - `d2_materiaux.py` : `materiaux.csv` (266 matériaux utilisés, 0x0E..0x187, champs de fiche + offsets) et
    `sousmaillages.csv` (41 528).
  - **Fiches de matériaux (Confirmé)** : la table compte 0x18A = 394 fiches (compteur juste avant elle, la 1re fiche
    est sans nom) ; une fiche n'a de texture que si l'octet 0 de son emplacement est la vraie 1re lettre du nom
    (`road…`) et que le dernier u32 de l'en-tête vaut le nombre de textures (1). Les fiches « Material #… » ont 0
    texture (octet 0 = 00, nom = reste de la fiche précédente) : surface de couleur unie (en-tête ff 95 95 95…).
    C'était la cause des panneaux sur les immeubles.
  - Échelle verticale : vérifiée (m par pixel de texture sur les murs, largeur / hauteur = 0,88).
  - Reste inconnu : matériaux < 0x9C (hors table). Piste suivante : capture FIFO Dolphin d'une image à Dubaï.
  - **RÉSOLU par capture FIFO Dolphin (2026-10-27, `d5_fifo.py`)** : Hot Pursuit recopie ses listes GX dans le
    flux (pas de CALL_DL) ; chaque dessin du flux est retrouvé octet pour octet dans un sous-maillage du `.stm`
    (224 puis 442 dessins), et la texture active (BP 0x94 = adresse >> 5, 0x88 = taille / format) dans une
    entrée `.tex` (223 / 441). Règle prouvée : **matériau m = fiche n° m − 1**, en comptant depuis la fiche sans
    nom qui précède la 1re fiche à signature (table de 0x18A = 394 fiches, tous les matériaux 0x0E..0x187 y sont ;
    l'idée « fiches à partir de 0x9D » était fausse, décalée de 155). Texture visible = dernier emplacement utilisé
    qui n'est pas `envmap.tex` (reflet des vitres, 2e couche). Fiches à 0 texture : couleur unie (en-tête +0x0B :
    R, G, B). Accord avec le jeu : 55/61 matériaux sur la capture 1 (ayant servi à trouver la règle), **63/71 sur
    la capture 2** (contrôle). Écarts restants : variantes a/b (panneaux, entrepôts) et lignes de route en
    plusieurs couches (seule la texture 0 du GX est lue). La table de 255 noms du `.pvs` n'est PAS un index de
    matériau (ordre de 1re utilisation).
- **NFS Studio (2026-10-27)** : `nfs_web.py` + `web/index.html` (three.js, serveur local 127.0.0.1:8765,
  `NFS Studio.bat`) : lieu texturé en 3D, tracé / chemins / largeurs éditables, hitbox, bonus, ambiance Blur
  (préréglages Map Builder), décor Map Builder optionnel, bonus par rangée (valeur globale, ou par rangée : clic sur un
  cube bleu -> champs `n` 1-9 et `type` Nitro / Shield / Repair / Shunt / Barge / Bolt / Shock / Mine de la rangée,
  lus par `road_layout.row_size` et `pickup_spots` ; sans `type` = mélange `AUTO_PATTERN`, confiance : lecture du
  code Map Builder, pas encore vu en jeu), construction (`nfs_atlas.rebuild`) et
  installation. Problèmes ouverts : (1) fiches à 2 textures : la 2e est la bonne pour les panneaux (FIFO), mais
  les palmiers reçoivent l'écorce sur les palmes -> règle à affiner avec une capture FIFO ; (2) traînées sur des
  toits (UV en limite de texture : peut-être des textures en « clamp » côté Wii) ; (3) lieux autres que Dubaï :
  table des matériaux non vérifiée (FIFO à faire par ville) ; (4) dévers : la collision HP le donne déjà à la
  voiture, mais le `.aid` de Map Builder reste à plat (inclinaison du couloir IA à écrire depuis la pente HP) ;
  (5) ciel HP non branché. Une seule carte installée à la fois (dossier flat_earth).
- **UV des lieux HP (2026-10-27, PROUVÉ par FIFO)** : s16 avec **11 bits fractionnaires** (u / 2048), lu dans le VAT
  TEX0 des captures Dubaï et Las Vegas (les 30 maillages de lieu reconnus : tous 11 ; des dessins hors lieu sont en 12).
  L'ancienne échelle supposée 1/1024 répétait chaque texture 2×2 (panneaux « en x4 »). `stm2obj.UV_SCALE` corrigé ;
  vider `stm_work/web_cache` et reconstruire les modèles.
- **Shaders de Blur (2026-10-27, lecture des fichiers)** : les `.model` d'objets n'utilisent qu'une poignée de
  shaders : `default_NB_NL_NV.fx` (643 modèles, dont notre gabarit), `default_NB_NL_NM_NV` (357), `LightFlare` (51),
  `HighVis_NB_NL_NV`, `AnimatedNeon_NL_NV` (12), `MeshEffect`, `HighVisBarrier_NL_NV`, `default_NL_NV` (2),
  `ScrollUVNeon_NV`, `Puddle_NL_NV`, `Water_NL_NV` (1 chacun). Les shaders des circuits (`default_LN_NB_NM_NV` 3 367 fois
  dans les `level.levelrender`, `Road_LN_*`, `RoadTwoSpec*`, `SpeedTree*`, `Foliage*`, `Puddle_LN_NV`, `Racification*`)
  n'apparaissent que dans `levels/*/level.levelrender`. Suffixes probables (non vérifié) : N = « sans » (NB bump,
  NL, NM, NV couleurs de sommets ?), LN = variante de niveau.
- **Transparence et collision des plantes (2026-10-27, hors jeu ; à vérifier en jeu)** : le noir en jeu venait de
  l'atlas converti en RGB (alpha jeté) puis encodé en DXT1 opaque. Désormais l'atlas reste RGBA et
  `blurmodel_write._dxt1_alpha` encode le DXT1 en mode 1 bit (bloc avec transparent : c0 <= c1, index 3 = transparent),
  comme les plantes et grillages de Blur (`dynamictreebranch.model` : DXT1 seul). Textures opaques : encodeur Map
  Builder inchangé. Inconnue : notre shader (`default_NB_NL_NV`) fait-il le test d'alpha ? Les plantes de Blur utilisent
  surtout `default_NB_NL_NM_NV`. Collision (`make_nfs_map.see_through`) : matériaux à texture transparente à 50 % ou
  plus exclus (touffes, palmiers, haies, barbelés), sauf grillages / barrières / bornes / pylônes / glissières ;
  Location45 : 453 862 -> 411 561 triangles.
- **Essai en jeu du 2026-10-28** : (1) le DXT1 1 bit ne suffit pas, le shader `default_NB_NL_NV` du gabarit affiche
  le transparent en noir (arbres « à contours noirs ») -> un modèle à texture transparente prend désormais
  `default_NB_NL_NM_NV.fx` (shader des plantes et grillages de Blur ; nom présent 2 fois dans le gabarit, liste des
  shaders + matériau, précédé de sa longueur u32), à vérifier en jeu ; (2) voiture « en vol » au bord de la rivière :
  `set_heights` coupait à 0 les hauteurs sous le sol de référence (5e percentile de la route HP), Map Builder posait
  donc sa route invisible et sa collision jusqu'à 28,8 m au-dessus de la route HP. Désormais `HP_GROUND` est abaissé
  jusqu'au point le plus bas du tracé (toute la carte remonte d'autant).
- **Essai en jeu du 2026-10-28 (2)** : jeu très lent, décors / textures manquants, carte entièrement noire (seuls les
  bonus éclairés). Constats hors jeu : 83 modèles sur 178 étaient passés sur `default_NB_NL_NM_NV` (cause probable du
  noir : ce shader n'utilise sans doute pas la lumière propre du gabarit) ; 391 Mo de modèles (chacun gonflé à
  65 000 sommets + atlas 1024x1024 = 2,6 Mo) et 24 Mo de collision. Corrections (non testées en jeu) : retour au shader
  du gabarit ; nature (matériaux transparents à 50 % et plus, hors grillages / barrières) retirée du décor ; taille
  commune des modèles = celle du plus gros réel (x 1,25) au lieu de 65 000 sommets ; collision limitée à 40 m du tracé.
- **Las Vegas (2026-10-27, 3 captures FIFO)** : la variante jouée est `Location42.stm` (856 dessins reconnus
  contre 21 à 548 pour les autres variantes). Règle « matériau m = fiche m − 1 » : 43/53, 56/73 et 31/38 matériaux
  identiques au jeu (environ 80 %), donc **elle vaut aussi hors de Dubaï**. Écarts : variantes de panneaux (gauche /
  droite, noms de lieux), lignes de route en plusieurs couches, `traffic_taxi_vegas` (voitures du trafic dessinées
  avec des listes qui commencent pareil), `terr_dirt_cliff2` / `terr_dirt1`, palmier `tree_veg1_twall01` /
  `prop_palmsm`. Prochaine étape : choisir la texture visible d'une fiche à 2 textures selon le jeu (tables d'écarts
  `stm_work/diag/lv*_42.csv`).
  **Analyse des écarts (5 captures, Dubaï + Las Vegas)** : fiches à 2 textures distinctes : la 2e est vue 14 fois,
  la 1re seule jamais (22 fois les deux identiques) ; avec `envmap` : la 1re, 34 fois sur 34. **La règle actuelle
  (dernière hors envmap) est donc juste.** Les 43 écarts restants sont des fiches à 1 seule texture où le jeu
  montre une variante voisine (werehousea / werehouseb2, whitea / whiteb, lignes de route, panneaux gauche /
  droite) : objets de même géométrie, dont les listes GX commencent par les mêmes octets ; `d5_fifo` ne peut pas
  les départager (limite de la mesure, pas de la règle). À vérifier autrement : palmes avec écorce (alpha / UV ?).
- **Voitures : roues, phares, transparence (2026-10-28, lecture des chaînes des 81 `root/models/vehicles/*.model`,
  pas vérifié en jeu)** :
  - **Jantes = fichier séparé par voiture** : `models/vehicles/wheels/<voiture>.model` (60 fichiers, ~80 Ko,
    élément `M_Alloy`, shader `veh_Alloy_*`, DXT1/DXT5). Le modèle de la voiture porte les points d'attache
    `e_wheel_frontleft…`, `E_AlloyRim_*`, et contient lui-même pneus (`E_Tyre_*`, textures `tyretred` / `tyrewall`),
    disques et étriers (`e_BrakeDisc_*`, `e_BrakeCaliper_*`). Jantes perso = probablement fournir son propre
    `wheels/<voiture>.model`.
  - **Phares = éléments nommés** dans le modèle : `e_HeadLight_*`, `e_HeadLightCover_*`, `e_BrakeLight_*`,
    `e_RearLight_*`, `e_ReverseLight_*`, `e_RearAndBrakeLight_*` (casse et suffixes variables d'une voiture à
    l'autre). Shaders `veh_Light*` (71 voitures), `veh_Neon*` ; paramètres `g_sOnTexture` / `g_sOffTexture`
    (+ `…Damage`) : texture allumée / éteinte. `LightFlare` n'apparaît pas dans les voitures (shader d'objets).
  - **Transparence** : shaders dédiés `veh_Alpha*` (31 voitures, ex. texture `audir8_alpha`) et `veh_Glass*`
    (vitres). Le shader opaque `veh_Default*` ne doit pas gérer l'alpha.
  - Autres éléments : `m_CollisionMesh`, `m_ShadowCaster` (`veh_Shadow`), os de déformation `m_Bonnet_Front_Bone0..2`,
    `g_DentTexture` / `g_ScratchTexture` (dégâts). Suffixes `_a_b_c_f_h` des shaders : options non décodées.

### Reproductibilité de la construction NFS (2026-11-02, étape 0)

- [F] La construction de Dubaï (`location11`, `rebuild(auto_pickups=False)`) est **déterministe** : deux
  constructions successives donnent les mêmes 139 fichiers octet par octet ; une troisième avec `config.py` aussi.
- [F] Map Builder utilisé = zip 1.0.0 (sha256 `cc7425bd…d171`) + `vendor/map_builder/nfs_studio.patch`
  (3 fichiers de `flat_earth/`, tout conditionné à des variables `NFS_*`). Vérifié sur un dossier vierge.
- [F] `bmb_game\Blur Map Builder\base\unpacked\gamedata\xt\amax.bin` et `multiplayer.bin` ne sont plus ceux
  de Blur_test : la fusion manuelle est périmée.
- [F] Une construction écrit exactement 9 fichiers dans `bmb_game` (`maps\world.json`, 6 dans `work`,
  `levels\flat_earth\level.levelphysics` / `.levelrender`).
- [H] Le `MemoryError` vu une fois dans `pak.add_aliases` vient de la RAM libre (3,8 Go sur 15,5) :
  Map Builder recopie le pak par concaténations de `bytes`.
- Procédure, dépendances et problèmes restants : `docs/NFS_STUDIO_REPRO.md`.

### Diagnostic P1 : lieux abîmés dans NFS Studio (2026-11-02, Dubaï `location11`)

Outils : `nfs_diag/p1_diag.py` (comptes sur le décodage `stm2obj`) et `nfs_diag/p1_studio.py` (copie du studio en
lecture seule sur le port 8799, `web/index.html` modifié à la volée seulement : `?alpha=0`, `?side=front`,
`?color=mat`, `?logdepth=1`, `?near=N`). Le studio affiche le `.stm` décodé (`web_cache`), PAS les fichiers
exportés ; studio et export lisent la même géométrie (`stm2obj.mesh`).

- [F] Décodage propre : 279 maillages, aucun abandonné, aucune liste GX coupée, aucun index hors limites,
  884 719 triangles ; 26 triangles longs et fins seulement (car park, PVS_arab, PVS7006).
- [F] **Grillage / bâtiments transparents = `alphaTest: 0.3` du studio sur les textures de vitres.** 420 882
  triangles (48 %) ont une texture trouée par ce seuil, dont 171 570 sur des fiches à `envmap.tex` (vitres :
  alpha à 45-95 %). Preuve visuelle : même vue avec `?alpha=0`, les tours redeviennent pleines. Mais les grues,
  grillages et plantes deviennent des panneaux noirs : leur alpha est une vraie découpe.
- [H] Sur les fiches à `envmap.tex`, l'alpha de la texture est le masque du reflet (vitre opaque en jeu HP), pas
  une transparence.
- [F] **Même défaut à l'export** : `make_nfs_map.see_through` retire du décor 179 819 triangles, dont 163 295 sur
  des fiches à envmap (façades vitrées : marina, college_window*, bldg_dub1_*glass…). En jeu, ces façades
  devraient manquer (à confirmer).
- [F] **Pâtés absents (studio et export)** : 8 morceaux n'existent qu'en LOD (`.1f2` type 7 / `.1f3` type 8) :
  `PVS4002-4006`, `PVS4009`, `PVS4010` (immeubles, x -1700 à -730, z -630 à -125) et `PVS8011` (palmiers),
  environ 22 000 triangles en `.1f2`. Studio et export ne lisent que le type 6.
- [F] Ni l'orientation des faces (`?side=front` : bâtiments pleins) ni la profondeur (`?logdepth=1` : image
  identique) ne sont en cause dans les vues testées.
- [F] Les noms des fiches matériau sont décalés d'un rang par rapport à leurs textures (fiche « water » →
  `road_curb.tex`, « Terr_grass1 » → `water.tex`). Sans effet sur l'affichage (les textures suivent le n° de
  matériau, prouvé FIFO) ; seuls les noms affichés ou journalisés sont faux.
- [?] Vide bleu sous les îlots : la mer du `.stm` est faite de plaques (`water.tex`, `terr_surf.tex`) ; on ne sait
  pas si HP dessine en plus un plan d'eau ou un horizon hors du `.stm`.
- [?] Rendu en jeu : non vérifié (aucune construction de Dubaï installée ; `mods\nfs_dubai` vient d'un autre lieu).
- [F] Phase A (2026-11-02) : `web_cache/<lieu>/index.json` reçoit `envmap` (booléen par texture, vrai si au moins un matériau à `envmap.tex` l'utilise ; 1 texture mixte à Dubaï, 2 à Rio) ; la page met `alphaTest` à 0 pour ces textures, 0,3 pour les autres. Vérifié dans le studio (Dubaï : tours de la marina, Burj, vue d'ensemble ; Rio) : tours pleines, grues / palmiers toujours découpés. Export inchangé. Avant / après : `nfs_diag/p1_studio.py`, `?old=1`.

### P1 phase B : `see_through` à l'export (2026-11-03, diagnostic, rien de modifié)

Outil : `nfs_diag/pb_see_through.py STM WORLD [simuler]` (lecture seule).
- [F] `make_nfs_map.see_through(d, m)` : décision **par matériau** m, calculée sur **la texture** seule
  (`material_name`), mise en cache par texture (`_SEE`) : part des pixels d'alpha < 128 ≥ 50 %, sauf si le nom de la
  texture contient fence / barrier / bollard / pylon / guard. Aucune prise en compte de `envmap.tex`. Utilisée à
  2 endroits : `nfs_atlas.jobs` (décor : tous les triangles du matériau retirés) et `road_collision` (collision).
- [F] Retiré du décor : Dubaï 179 819 triangles (vitres à reflet 163 295, autres 14 738, grues 1 754, végétation 32) ;
  Rio 25 750 (vitres 20 169, végétation 1 992, autres 2 623, grues 530, grillage 436). Vrais éléments ajourés :
  lampadaires `objt_dub1_gatealamp_00` (9 152), écume `terr_surf` (2 570), barques, grues, palmiers, chaises de plage.
- [F] Textures mixtes : `bldg_dub1_palace_00` (Dubaï), `bldg_rio1_apartmenta_00`, `bldg_rio1_hotela_00` (Rio : 150
  triangles sans reflet). La décision doit se prendre par matériau (reflet ou non), pas par texture.
- [F] Une vitre gardée telle quelle serait **noire en jeu** : l'atlas garde l'alpha, `blurmodel_write` encode alors
  en DXT1 1 bit et le shader du gabarit rend le transparent en noir (essai du 2026-10-28). Il faut une case d'atlas
  opaque pour les matériaux à reflet.
- [F] Simulation de `jobs` (vitres à reflet gardées) : Dubaï 85 -> 91 modèles (97 -> 103 acteurs sur 144),
  sommets max 52 427 -> 52 785 (limite 65 535), taille commune déjà au plafond (65 000 sommets) ; Rio 61 modèles
  inchangés, sommets max 51 479 -> 51 642.

### Visibilité dans Blur (2026-11-03, lecture de `Blur_test`, rien de modifié)

- [F] Chaînes de `Blur.exe` : PVS (`Graphics.SceneGraph.Static.UsePvs`, `Graphics.WorldRender.PVS.ForceCell /
  LoadSamplePoints / ShowCellIndex`, `RenderingData.Streaming.Debug.ShowPvsCellsAbove_Mb`, `PvsBits`), portails
  (`Graphics.SceneGraph.Static.UsePortals`, `Graphics.Portal.*` : rooms, portals, blockers, `PortalBits`,
  `E_IF_PortalBlocker`), `RenderingData::CullNode`, `BoundsCulling`, requêtes d'occlusion (lumières, publicités) ;
  distances : `ActorDebug.Actors.DynamicObjectActor.DrawDistanceFactor`, `PhysicalObjects.DefaultDrawDistance`,
  `Amax.Views.Main.(Model)InstanceDrawDistanceScaleMin/Max`, `Graphics.SceneGraph.DrawDistanceScale`.
- [F] Fichiers : `Level.levelrender` contient un chunk `PVSData` (format des chunks : nom[8], u32 taille, u16 0,
  u16 0x41 ; contenu = archive ARCH) : LA River 5,9 Mo, Tokyo 4,4 Mo, showroom 129 Ko. `Level.levelstream` contient
  les `CullNode` (81 LA River, 96 Tokyo, 4 showroom). `Level.level` : drapeau d'export `DoNotPvs` (PVS calculé hors
  ligne par l'outil d'export de Bizarre, avec des « sample points »).
- [H] `PVSData` : u32 nombre de cellules (1 005 LA River, 928 Tokyo, 36 showroom) puis des matrices 4x4 (échelle
  1/16, 1/4, 1/16 + translation : cellules de 16 x 4 x 16 m ?), puis sans doute les ensembles visibles (bits de
  `CullNode`). À décoder.
- [F] `flat_earth` (nos cartes) = `levelrender` / `levelstream` du showroom (mêmes tailles), décor statique caché
  (`hide_scenery`, plage de distance 0..0). Son PVS est celui du showroom (36 cellules autour de (-11, -23)).
- [H] fort : nos modèles NFS sont des **acteurs** (`actorpack`, DynamicObjActor, `DrawDistance` = `NFS_DRAW`,
  700 m) et ne passent pas par le PVS ni les portails (réservés au décor statique : `SceneGraph.Static.*`).
  Indice : les routes de Map Builder (acteurs aussi) s'affichent sur toute la carte, hors des 36 cellules.
  Conséquence : garder des triangles ne demande aucune mise à jour du PVS ; la visibilité de nos modèles dépend de
  la distance à l'acteur (centre de zone) et sans doute du cadrage (`BoundsCulling`). À vérifier en jeu.
- [?] Le `.pvs` de Hot Pursuit (table des matériaux, sections `main_1`, `shortcut_1a`…) est propre à HP Wii : rien
  n'en est repris.

### P1 phase B : correction `see_through` (2026-11-03, export modifié, non essayé en jeu)

- [F] `make_nfs_map.has_envmap(d, m)` : vrai si la fiche du matériau cite `envmap.tex`. `nfs_atlas.jobs` garde ces
  matériaux même si `see_through` est vrai, sous la clé d'atlas `opaque:<texture>` (case distincte des usages
  découpés de la même texture) ; `atlas()` force l'alpha de ces cases à 255. `see_through` et `road_collision`
  inchangés : collision (`level.levelphysics`) identique octet pour octet sur Dubaï, Rio et Location45.
- [F] Comptes exacts de `jobs` (avant -> après) : Dubaï 85 -> 91 modèles, 994 475 -> 1 147 869 triangles, 1 611 ->
  1 767 cases dont 204 opaques, sommets max 52 427 -> 52 785, taille commune 65 000 (plafond, marge x1,231 sur le
  plus gros, < 65 535), index 255 306 -> 255 960, 103 acteurs sur 144. Rio : 61 modèles, 471 575 -> 499 754
  triangles, 1 039 -> 1 122 cases dont 85 opaques, sommets max 51 479 -> 51 642, taille 64 351 -> 64 555 sommets.
  Location45 : aucun matériau à reflet, tout identique (119 modèles possibles, 103 écrits, liste d'acteurs pleine).
- [F] Mémoire : Dubaï .model 234 -> 249 Mo (91 x 2 518 351 o) ; Rio 61 x 2 434 307 -> 2 439 323 o.
- [F] Les usages sans reflet des textures mixtes (`bldg_dub1_palace_00`, `bldg_rio1_apartmenta_00`,
  `bldg_rio1_hotela_00`) sont `see_through` et restent retirés : aucune texture n'occupe à la fois une case opaque
  et une case découpée sur ces cartes (le mécanisme le permet).
- [F] Écart de reproductibilité préexistant : Map Builder ne réécrit `LSData` / `LSTree` de `level.levelrender`
  que si `object_light` est actif (Dubaï) ; Rio et Location45 gardent ceux de la construction précédente.
  Le résultat dépend donc de l'ordre des constructions (seule différence de Location45 avant/après). Non corrigé.

## Chat vocal (2026-11-03, chaînes de `Blur.exe` PC)

- [F] Le binaire PC contient le gadget HUD `UIMultiplayerSpeaking` (source `...\Ui\Game\Gadgets\Hud\UIMultiplayerSpeaking.cpp`),
  calque HUD `MP_SPEAKING` (à côté de `MP_DATA`), paramètres `icon_scale`, `colour_icon`, `mult_gap_x`, `max_to_show` :
  icônes « joueur qui parle », héritées des versions console (chat vocal Xbox 360 / PS3).
- [M] Aucune capture micro ni VoIP trouvée côté PC (pas de chaîne voip/headset/microphone) : le gadget existe sans source audio,
  probablement jamais affiché. Non vérifié en jeu. Les autres « voice » sont la voix off (`VoiceMail`, `UIOptions_VoiceVolume`).

### Essai en jeu de Dubaï phase B (2026-11-03) et diagnostic (rien de corrigé)

Essai (utilisateur, Blur_test) : chargement sans crash, vitres à reflet texturées, grues / lampadaires / découpes
et textures mixtes corrects. Problèmes : lignes blanches entre textures, collision défectueuse (murs sans
collision, murs irréguliers, réactions anormales), fluidité inférieure aux circuits d'origine, zones non affichées.
Outil : `nfs_diag/pc_diag.py STM WORLD SPOTS LEVELPHYSICS_ORIGINAL` (lecture seule).
- [F] Lignes blanches, 2 mécanismes : (a) `tile_split` coupe 12 % des triangles gardés (82 231) sur les lignes
  entières des UV ; 25 227 arêtes partagées (2,8 %) sont coupées différemment des deux côtés (couture UV, même
  texture le plus souvent : `terr_armcoplain`, `terr_concretegeneric2`, `bldg_cons_square`…) -> sommets en T,
  fentes d'un pixel qui laissent voir le fond. (b) atlas sans marge réelle : INSET 1 % = 1,28 px au mip 0, 0,64 px
  au mip 1, < 0,2 px dès le mip 3 ; mips calculés sur l'atlas entier (11 niveaux) -> une case déborde sur sa
  voisine à chaque bord de répétition. [H] (a) donne des lignes claires qui scintillent, (b) des liserés de la
  couleur voisine, stables. Le DXT1 ne fait que du noir (transparence 1 bit), pas du blanc.
- [F] Collision (`road_collision` -> `addramp.mesh_object`) : source = maillages **visuels** LOD0 de HP (pas le
  `kd1_0_0.dat`), triangles dont le **centre** est à < 40 m du tracé : 164 908 (sol 74 276, murs 73 783, pentes
  16 849), 48 099 de moins de 0,05 m2, 85 % issus du décor `PVS*` (rebords, fenêtres, détails). Aucun mur à
  < 15 m n'est perdu par la règle des 40 m. Vitres à reflet et autres `see_through` à < 15 m : 785 triangles
  affichés (638 vitres depuis la phase B) **jamais solides**.
- [F] `mesh_object` retourne chaque triangle pour que sa normale monte : pour un mur le sens devient arbitraire
  (56 533 murs à |ny| < 0,02) ; 35 971 murs sur 73 783 ont leur normale **dos au tracé**. Un seul groupe
  (383, 0, 1, 0) et un seul nœud de 255 triangles par objet.
- [F] Collision d'origine (LA River, 1er objet) : 31 860 triangles dont 6 % de murs, 8 293 nœuds (≈ 7,7
  triangles par feuille), 6 420 groupes ; murs surtout en groupe (383, 0, 2, 0), sols en 1 / 2 / 4 / 6
  (3e champ = type de surface ?). [H] fort : normale dos au tracé = mur traversé ou voiture repoussée du mauvais
  côté ; type de surface « sol » sur les murs + micro-triangles = réactions anormales. À vérifier en jeu.
- [F] Performances : 1 147 869 triangles exportés, faces doublées (6 index / triangle), LOD0 seul jusqu'à 700 m,
  91 acteurs de 65 000 sommets réservés chacun, 103 atlas 1024 x 1024 ; 31 à 40 acteurs à portée en tout point du
  tracé. Circuits d'origine : décor statique dans `levelstream` (245 Mo pour LA River) avec PVS, portails, LOD ;
  nombre de triangles d'origine non mesuré (format non décodé).
- [F] Visibilité : 22 % du décor LOD0 (195 723 triangles, dont 30 311 à plus de 30 m de haut) est à plus de
  300 m du tracé et **n'est pas exporté** ; les zones dont l'acteur (centre de zone de 200 m) est à plus de 700 m
  disparaissent. Aucun acteur hors de portée de tout le tracé. Le PVS / les portails / CullNode ne sont pas en cause
  [H] (acteurs). Zones vues absentes en jeu : non localisées (captures nécessaires).
- [F] Rio (`Location2/Location21.stm`) : `world_location21.json` = lieu « NFS Location21 », circuit « NFS Loop ».
  Toutes nos cartes utilisent le même niveau `flat_earth` et la même route : installer Rio remplace Dubaï.
- [F] Rio (« Rio » / « Rio Loop », `nfs_rioiles`, 134 fichiers) installé dans Blur_test le 2026-11-03 :
  **crash au chargement**, `Blur.exe` + 0x2DB2EB (= 0x6DB2EB, lecteur de modèles, même adresse que les crashs du
  2026-10-27), `0xC0000005`. Première fois qu'un Rio de cette chaîne est chargé en jeu. Vérifié hors jeu : les 93
  modèles du gabarit (61 décor + 31 morceaux de route cachés + arche) ont la même taille (2 439 323 o) et des
  identifiants de texture uniques ; `amax.bin` ne référence que road_21_00..30 et nfs_000..060. Restes d'anciennes
  constructions dans Blur_test (nfs_061..109, road_21_31..40, autres tailles) non référencés, déjà présents quand
  Dubaï chargeait. Différences propres à Rio : 3 embranchements (`branches`), 31 morceaux de route (Dubaï 11),
  taille commune non plafonnée (64 555 sommets, les cartes qui chargent : 65 000). Cause non identifiée.
- [F] Rio essai 1 (restes déplacés en quarantaine) : crash, mais joué après qu'une autre session a installé
  Reverse dans Blur_test (2026-11-04 00:27 : amax.bin, multiplayer.bin, cityandroutenames.loc…) -> non concluant.
  Essai 2 (taille commune forcée à 65 000 sommets, fichiers de Rio remis, restes toujours en quarantaine) :
  **Rio charge et se joue**. Cause du crash : taille commune 64 555 ou restes (pas séparé) [H] taille.
- [F] Rendu de Rio : image surexposée (blanc), grands aplats violets (vide / mer). `world_location21.json` a un
  éclairage propre (`preset` Mount Haruna, `sky_intensity` -1, `exposure_max` -0,5) que Dubaï n'a pas (éclairage
  par défaut, `object_light`) ; Rio garde aussi les points de lumière LSData/LSTree de la construction précédente.
  [H] cause de la surexposition : ce préréglage (pas encore isolé).

## Routes inversées : raccourcis, exclusions, flèches, minimap de course (2026-11-05)
- **Raccourcis IA sur toutes les routes** : le joueur tombe dans le vide sur plusieurs cartes (dont les deux NY), cause inconnue (grilles identiques). Retour aux raccourcis sur Tokyo 2 / 4 seulement (`KEEP_BRANCHES`). Confiance : constaté en jeu.
- **Routes retirées des reverse** (choix de l'utilisateur) : Cargo Run (`USA_LA_LongBeachDocks_3R`), Pacific Reach (`_2R`), Seafront Strip (`UK_Brighton_2R`), Shoreditch Sweep (`UK_London_Hackney_1R`), Badlands Traverse (`USA_Amboy_3R`). 25 reverse restent.
- **Respawn** : demi-tour ou accident = rappel sur la route ; aucun réglage trouvé dans les tables (`EnableRespawn` des actorpacks = 537 objets de décor de Tokyo, tous à false). Probablement dans `Blur.exe`. Mode « visite » abandonné (patch d'exe jugé dangereux).
  - **Correction (2026-11-07)** : le respawn est réglable dans les données. `rldatabase.bin`, `HandOfGodParameters` (#5 et #24) : `StuckTimer` 1,0, `MovingBackwardsTimer` 0,5, `OffSplineTimer` 1,5, `FlippedTimer` 0,3, `TumblingTimer` 0,2, `ResetTimer`, `WaitTime`, `ForwardResetDot` 0,3, `MinimumSpeedInMPH` 15. [H] secondes passées dans l'état avant le rappel. `edits/norespawn.py` met Stuck/MovingBackwards à 9999 dans Blur_test (`--undo` pour revenir). Construit, **pas encore testé en jeu** ; #5 / #24 non identifiés (joueur / IA ?), les deux sont modifiés.
- **Flèches** : les gros chevrons lumineux de Tokyo ne sont pas des objets nommés « Arrow/Chevron » ; seule la lumière qui clignote vient d'objets (`Light*`, `Beam*`, `Corner1Script*` de la liste #63, référencée par aucune route = chargée pour toute la ville). Les panneaux `Ext_TempArrowSignA` (41 sur Tokyo, dont 14 dans #188 = route 2 et 1 dans #109 = route 4, 26 dans #55 commune) sont mis en miroir sur les reverse (`is_sign`, sans effet visible constaté). Confiance : moyenne (le modèle des chevrons n'est pas identifié).
- **Minimap de course** `<city>_game.ipf` : autre format de forme que `_ui.ipf` (non décodé), mais chaque route = formes `<route>` et `<route>_alt` (raccourcis), dernières filles du `<group>` qui finit le fichier. Copier ces octets sous le nom de la reverse et augmenter le compte du groupe suffit (`bluripf.add_reversed_game`). **Validé en jeu** (studio9).
- **Correction (2026-11-05, plus tard)** : les gros chevrons de Tokyo SONT des objets : les `Light*` / `Beam*` de la liste #63 utilisent des SpecialFX (#281, #58, #792, #886, #90) faits de `models\SpecialFX\Corner_Arrows.model` + lumière + projecteur (animés). #63 n'est référencée par aucune route (chargée pour tout le niveau). Essai studio10 (non vérifié en jeu) : `IsCommented` à 1 sur les acteurs de #63, une copie identique ajoutée aux routes d'origine (hash route+7), une copie tournée de 180° à chaque reverse (route+6). Hypothèse testée : une liste commentée/non référencée n'est plus affichée et une liste ajoutée aux `ActorLists` l'est.
- **Résultat en jeu studio10 (2026-11-05)** : échec. Chevrons inchangés (`IsCommented` = 1 ne masque pas les acteurs de #63, ou la liste est chargée autrement) et chute dans le vide sur les cartes de Tokyo (cause probable : `append_to_array` sur les `ActorLists` des routes, non éclaircie). Essai désactivé (`CORNER_ARROWS = {}`), studio9 réinstallé.

## Difficulté Hardcore en course perso (2026-11-05, construit, à tester en jeu)

- Il y a 3 niveaux d'IA en course perso, et chacun a son fichier nommé dans `Blur.exe` : `Multiplayer_Easy/_Medium/_Hard.csv` (MpAI Off/Easy/Medium/Hard).
  Pour monter d'un cran sans toucher à l'exe (`make_reverse.py`, étape 6b) :
  - Easy reçoit le Medium d'origine, et Medium reçoit le Hard d'origine.
  - Hard reçoit la version renforcée (`AI_ROWS`).
  - `ai_average_mp_rank_easy/medium/hard` passent de 4/24/44 à 24/44/50.
  - Libellés `MP_CUSTOM_RACE_*` : FR « Normal / Difficile / Hardcore ».
- Le menu affiche donc Sans IA | Normal | Difficile | Hardcore, et le vrai Facile disparaît.
- Piège : `open(f, "wb").write(XT(f)...)` vide le fichier avant de le lire. Toujours lire d'abord.
- **Écran partagé (2026-11-26, construit, à tester en jeu)** : il a ses propres fichiers, nommés dans `Blur.exe`
  (`splitscreen_easy/_medium/_hard.csv`, plus `SplitScreen_Default.csv`), même format que `multiplayer_*.csv` mais
  d'autres valeurs (59 lignes sur 93 diffèrent) : le Hardcore du LAN ne s'y appliquait pas. Même décalage ajouté
  (Easy ← Medium, Medium ← Hard, Hard ← Hard + `AI_ROWS`). Pas de `ai_average_mp_rank` pour l'écran partagé ;
  nombre d'IA = `number_of_ai_players` (19 / 8 / 5 / 4), non modifié. Choix de l'utilisateur : IA renforcée en LAN
  et en écran partagé, pas en carrière. Reste commun à tous les modes : `AI_STEERING` (`air.bin`).

## Chemins secondaires et shunt (2026-11-05, constaté)

- Sur les routes reverse, hors Tokyo (`KEEP_BRANCHES`), les embranchements ne sont pas reconstruits.
- Conséquence : les IA ne prennent pas les raccourcis, et le shunt se perd dedans (il suit le réseau `.aid`).
- Correction prévue map par map avec `_reverse_junction` en `routes_only`, puis `maplock`.

- **Raccourcis IA rendus aux reverse (2026-11-27, construit, à tester en jeu)** : `make_reverse` `branches=True`
  (`load_aid`) sur toutes les routes sauf Tokyo 2 / 4 (inchangées, validées). Gardé : chaque tronçon qu'une
  jonction quitte depuis la boucle. Retiré : `Altjump` / `Junctionjump` de LA River 3 / 6 (saut à sens unique,
  `JUMPS`), le parking de Russian Hill (déjà dans `drop`), les jonctions qui partent d'un raccourci (Oval 1
  `JunctionTwo`, River `JunctionsSwerve`, Sausalito 2 `EdgeJunction` : non gérées par `aidreverse`), et les tronçons
  qu'aucune jonction n'atteint (`Catch*`, `Rescue*`, `resetter`, `river_reset`, `StartVolume`…). Fulton Loop
  (Dumbo 2 R) reprend ses 4 raccourcis.
  - Objets près des raccourcis (rayon 12 m, à plus de 10 m de la boucle, noms jump / ramp / barrier / fence…) :
    glissières (`Ext_BarrierD`, `Ext_Road_Barrier`), bornes, clôtures en bois cassables d'Observatory, portes
    `Ext_Dynamic_SteelFenceDoor` sur le seul `Altjump` de River. Rien qui bloque un seul sens. **Moyen** (les
    marches et bordures sans objet nommé passent inaperçues).
  - Hauteurs des `.aid` : les lignes des raccourcis sont souvent aplaties (0,0 m sur Dumbo, 3,5 m sous la boucle
    au même endroit) ; c'est pareil dans l'original. Cause des chutes du 2026-11-03 toujours inconnue : test carte
    par carte, retour à `main_only` pour une carte qui fait tomber.

## Tuile LAN « Reversed Maps » (2026-11-27, construit, à tester en jeu)

- `make_reverse.py OUT --lan` : seulement les reverses sans mur ni rampe (23), plus la tuile.
- `multiplayer.bin` : copie de l'événement « Course ultime » (`0x016e57fb`, `misc` avec `abilities`) en
  `0xFFFFA100`, une copie de la course Powered-up toutes classes de la route d'origine par reverse (`0xFFFFA000+i`,
  tours gardés ; Promenade Loop n'en a pas → course d'Oval 1, 3 tours). Hashes au-dessus de tous les autres :
  index trié sans `resort_index` (les noms `#735` restent valables pour la suite). Tableau `races` raccourci par
  `kslfwrite.set_array_refs` (éléments en trop laissés dans leur chunk). Ajout à `system_link_playlists` sur le
  fichier relu (`append_to_array` lit ses décalages dans le fichier : un 2e tableau du même enregistrement après
  un 1er ajout serait faux).
- `name` / `desc` d'un `MultiplayerEvent` = hash de clé de `multiplayer.loc` (u32, pas une référence) :
  `0xB1E40010` « Reversed Maps v1 », `0xB1E40011` « Votre GPS fonctionne bien pourtant... » (EN « Your GPS works
  fine, though... »).
- Images des tuiles : `ui_frontend.bpr`, `PL_*`, **512 × 512 DXT1, 2 mips** (vignettes de route : 512 × 256,
  villes 256 × 256). Image de l'utilisateur : `edits/tiles/PL_reversed_maps_512.png` → `PL_Reversed_Maps`.
- Installé dans Blur_test (`reverse_studio13`, sauvegardes `.avant_lan13`, collision de Dumbo d'origine).
  `lan_pack/files` rempli, `REVERSE_PACK_VERSION.txt` = `make_reverse.PACK_VERSION`.

## Murs invisibles et néons ajoutés à une carte existante (2026-11-05, Confirmé en jeu sur Route 66 reverse)

- **Murs** : `addramp.wall_object` crée une boîte fermée de 1 m d'épaisseur, avec les deux faces, insérée dans la collision (`Level.levelphysics`).
  - La position vient du jeu, en lecture seule (`blur_live`). Tracé enregistré : `edits/rec_path.py`.
  - Si un respawn survient pendant l'enregistrement (saut de plus de 6 m), on coupe le tracé à cet endroit.
  - Le tracé est lissé (moyenne sur 7 points, un point tous les 3 m), sinon la voiture réagit bizarrement.
  - Limite : 255 triangles par objet, donc 31 points par morceau.
  - Hauteur : 1 m se franchit d'un saut, 2,5 m est trop haut. Valeur retenue : 1,75 m au-dessus de la route.
- **Repères** : les coordonnées du jeu sont celles de l'`actorpack`. Dans le `.aid`, z est inversé.
- **Rampe** : un bout plat empêche de décoller (profil `kicker` = u², le plus raide en haut).
  - Une rampe de biais par rapport au mur laisse un rebord : il faut l'arrivée droite, face au mur.
- **Ajouter des objets visibles (`neon.py`, Confirmé : les objets s'affichent)** :
  - Modèle `blurmodel_write`, avec la même taille pour tous les modèles issus d'un même gabarit.
  - `GameModel` et `DynamicObjDef` sont clonés dans `amax.bin` avec `kslf_write.clone_object_any` (méthode de Map Builder). Uid 0xFFFFFE00 et plus : les blocs de route utilisent 0xffffXX00.
  - Les `DynamicObjActor` sont ajoutés dans les seules listes clonées de la route reverse :
    - nouveau morceau (structure copiée d'un acteur existant) ;
    - pointeurs ajoutés à `LevelActors` (`append_to_array` accepte une liste) ;
    - nom ajouté aux chaînes de l'enregistrement ;
    - `DynamicObjType` = slot externe de notre définition, avec un hash supérieur à tous ceux de l'actorpack.
  - La carte se charge et les 53 autres listes restent identiques.
- **Piège** : `open(f, "wb").write(lire(f))` vide le fichier avant de le lire (vu deux fois).

## Collision propre à une route reverse : bloc `Route` dédié (2026-11-26, construit, à tester en jeu)

- Problème : murs et rampes insérés dans `Main` (collision commune à la ville) apparaissaient aussi sur les circuits
  normaux d'Amboy et de Dumbo.
- `Level.levelphysics` : `Routes` = conteneur (compteur d'enfants = u16 à +12 de son en-tête) de blocs `Route`, un
  par `RouteNumber`, **par position**. Chaque bloc a le format de `Main` (« Head », version 10, objets jusqu'à
  0x0FFFFFFF). Amboy : blocs 0 et 2 vides (32 o), 1 et 3 pleins ; Dumbo : 0 et 1 vides, 2 et 3 pleins. Les routes
  de test `*_OBJTest` ont `RouteNumber` 5 (bloc absent) : le jeu tolère un numéro hors liste. **Fort.**
- `addramp.add_route(d, copy, obj)` : ajoute en fin de `Routes` une copie du bloc `copy` avec nos objets en tête,
  met à jour les tailles et le compteur, renvoie le nouveau numéro. `make_reverse` (étape 2b) : `WALLS` / `RAMPS`
  sont rangés par route reverse ; une route qui en a reçoit son bloc (n° 4 pour `USA_Amboy_1R` et
  `USA_NY_Dumbo_3R`) et ce `RouteNumber`. `Main` et les blocs 0 à 3 restent identiques à l'octet.
- À vérifier en jeu : murs / rampe présents sur la reverse, absents des routes d'origine, route roulable (le bloc
  copié porte aussi les barrières de la route d'origine).

- **Résultat en jeu (2026-11-26, Confirmé)** :
  - bloc 4 + 3 murs (Route 66 R) : chute à travers la route, écran noir ;
  - bloc 4 = copie **exacte** du bloc 1 : la route porte la voiture (le jeu lit bien un 5e bloc), **mais le décor
    propre à la route disparaît** (le tremplin qui bloquait Route 66 R n'est plus là) ; East River Run en bloc 4 :
    décor de Brooklyn absent aussi. **`RouteNumber` choisit aussi le décor de la route** (où : inconnu ; ni
    `levelrender` ni `levelstream` n'ont de bloc nommé `Route`) ;
  - rampe insérée dans le bloc 3 existant (East River Run, `RouteNumber` 3) : route et décor OK.
  - Retenu : `addramp.insert_in_route` (bloc de la route d'origine, numéro inchangé). Les objets touchent aussi la
    route normale correspondante, plus les autres routes de la ville. `add_route` gardé mais pas utilisé.
  - Hypothèse à vérifier : limite de taille d'un bloc `Route` (~1 Mo ?) ; Route 66 R + 3 murs = 1,23 Mo, installé
    pour le savoir. Si ça tombe : alléger les murs (gabarit à petite table de surfaces).
- **Décor propre à une route (2026-11-26, constaté par l'utilisateur)** : avec `RouteNumber` 4 (bloc `Route` copie
  exacte du 1), la barrière basse à damier noir et blanc d'Amboy et le tremplin disparaissent, **à l'image et à la
  collision** (on passe là où le tremplin bloquait). Ce décor n'est ni dans les objets (`actorpack`, aucun modèle
  de ce type dans `models/objects`), ni dans le bloc `Route`, ni dans la fiche `City` (une seule liste,
  `global`). **Hypothèse** : un masque « routes » sur les éléments du rendu (`levelrender`, `RenderingData::CullNode`)
  et de la collision commune (`Main`). Si c'est ça : cocher la reverse (n° neuf) sur tout le décor de sa route
  d'origine, décocher un obstacle (tremplin) au lieu d'ajouter un mur, réutiliser le décor pour de nouveaux circuits.
- **`levelstream` par route (2026-11-26, Fort)** : Amboy contient `lightmap_route01_000..007` et
  `lightmap_route03_000..006` (éclairages précalculés **par route**, numéros = les blocs `Route` pleins d'Amboy).
  Le décor propre à une route serait donc rangé par route dans `levelstream` : avec `RouteNumber` 4, aucun
  ensemble « route 04 » → décor absent. `levelrender` n'a aucun nom de route. `Blur.exe` contient
  `EnableLevelRouteMessage` / `DisableLevelRouteMessage`, `ROUTE_` / `_ROUTE`, `PvsBits` (non étudiés).
- **Textures de `levelstream`** (lues à la main) : nom (u32 longueur + texte), `RA `, …, u32 0x1C, u32 hauteur,
  u32 largeur, u32 1, u32 mips, `DXT1`/`DXT5`, `ff ff ff ff`, u32 3, `RA  `, u32 taille des données, u32 0x10,
  8 zéros, données (`blurmodel.scan_textures` ne les trouve pas). **La barrière à damier noir et blanc** =
  `wackymagicarmco_diff` (DXT1 128 × 16, répétée ; variante `wackymagicarmcosortingfix_diff` DXT5). Les
  `barrierwhite/grey/broken_diff` de `levelrender` sont des murets en béton.
- **Structure de `levelstream` (2026-11-26, Fort sauf mention)** :
  - suite de petites archives `ARCH` (u32 1, 0, `ARCH`, 0, u32 compte…) chargées à la demande : 423 sur Amboy
    (début de chaque archive aligné sur 0x800), en sérialisation à marqueurs `RA` (classes en clair :
    `RenderingData::CullNode`, `RenderingData::RenderListNode_Common`, seules vraies classes du fichier) ;
  - décor **commun + par route**, visible aux noms d'éclairage : Amboy `lightmap_main` (81) + `route01` (8) +
    `route03` (7) ; Dumbo `main` + `route02` + `route03` ; Haruna `main` seul. Les numéros = les blocs `Route`
    pleins de `levelphysics`. Sur Amboy, 37 archives portent un nom d'éclairage : 25 main, 7 route01, 5 route03 ;
  - **table des cellules dans `levelrender`** (Amboy : à partir de ~0x565000, fiches de ~220 o) : numéro de
    cellule, 8 sous-références (u32 numéro, u32 0..9), puis `RA`, 0, `RA`, 0, **position** et **taille** de
    l'archive dans `levelstream`, une 3e valeur, `RA `, boîte englobante (6 f32), `00 00 80 fe 00 00 80 7e`,
    u32 compte (0x0a / 0x1e)… ;
  - **non trouvé** : le champ qui rattache une cellule à une route (comparé sur 12 fiches : rien d'évident ; la
    valeur lue d'abord comme « parent » est le numéro de la cellule). Pistes : décoder la fiche entière (champs
    avant le numéro), le reste de `levelrender` (`LNScene`), ou le code de `Blur.exe` qui lit `RouteNumber` au
    chargement (`EnableLevelRouteMessage`).
- **Décor et collision par route : le code (2026-11-26, Confirmé par le code source fuité BlurRebuilt)** :
  - `AmaxWorldLayer.cpp` : `new GameResource::C_LevelInstance(..., 1 << routeNumber, filter)` : au départ, le masque
    des routes = le seul bit de `LevelState.mRouteNumber` ;
  - `LevelSceneManager.cpp` (`C_LevelInstance`) : deux masques, `m_RenderRoutes` et `m_CollisionRoutes`.
    `EnableRoute(n)` / `DisableRoute(n)` allument / éteignent le bit n **des deux** (plusieurs routes possibles à la
    fois). Collision : `Main` toujours + chaque bloc `Route` dont le bit est allumé (`CreatePhysicsRoutes`, refait
    dès que le masque change). Debug `Gamesys.Level.RouteOverride` (hors version GOLD seulement) ;
  - rendu (`world_render/Scene.cpp`, `scenegraph/StaticScene.cpp`, `renderingdata/streamdata.cpp`) : le masque
    devient le `groupMask` ; un morceau de `levelstream` est chargé si son vecteur de bits `m_groups` croise le
    masque (vecteur vide = toujours : le décor commun) ; un `CullNode` est affiché si son `GroupIndex` vaut -1 ou si
    son bit est allumé. D'où le décor manquant avec `RouteNumber` 4 ;
  - message `EnableLevelRouteMessage` / `DisableLevelRouteMessage` (champ `RouteNumber`, type XT déclaré dans
    `DynamicObjectMessages.cpp`), traité par `MessageSenderActor` et `CutSceneProxyActor` →
    `levelinstance->EnableRoute(n)`. Les scripts de cinématique d'Amboy en envoient déjà (`{"RouteNumber": 1}`).
  - **Conséquence (plan)** : la reverse garde `RouteNumber` 1 (décor complet) ; un bloc `Route` n° 4 ne contient
    que nos murs ; un acteur placé dans les **seules** listes de la reverse envoie `EnableLevelRouteMessage(4)` au
    départ → murs seulement sur la reverse, route d'origine intacte. À construire (déclencheur ou script cloné).
- **Piste (idée de l'utilisateur)** : trouver quel décor appartient à quelle route ; on pourrait retirer un obstacle
  (tremplin) au lieu d'ajouter murs et plateformes, et créer de nouveaux circuits sur les maps.

## Obstacle solide propre à une route reverse : objets `Fixed` (2026-11-26, Confirmé en jeu)

- `DynamicObjDef.PhysType` : Dynamic 748, Kinematic 24, None 22, **Fixed 6** (poteaux télégraphiques de Gràcia
  A-D, `RustyTruck01` d'Amboy `#1559` hash `0x4B65B08F`, chariot élévateur des docks).
- Test : 10 `RustyTruck01` (tous les 4 m sur 40 m du tracé `edits/route66r_path1.json`) ajoutés comme
  `DynamicObjActor` aux **seules** listes clonées de Route 66 R (`0xffff0c01` solo, `0xffff0c04` multi), collision
  d'Amboy d'origine. **Résultat (utilisateur)** : les camions bloquent sur Route 66 R et sont absents de Route 66.
  Le modèle s'affiche alors qu'il n'est posé nulle part ailleurs sur Amboy.
- Méthode : `neon.add_actors` modifié (script du 2026-11-26) : le hash de la définition est plus petit que le max de
  l'index de l'actorpack → `add_external` puis `kslfwrite.resort_index()`.
- **Piège** : `neon.LISTS = ["#354", "#357"]` désigne les listes par numéro de slot ; après un `resort_index`
  elles deviennent `#355` / `#358`. Désigner les listes par **hash** (`0xffff0c01` / `0xffff0c04`).
- Conséquence : les murs / rampes d'une reverse peuvent être des objets de ses listes, sans toucher à la collision
  (ni aux routes d'origine). Reste à savoir d'où vient la collision d'un `.model` (pour un mur à nous) et si un
  objet peut servir de **rampe** (surface roulable).

## Grilles reverse cassées par Map Builder (2026-11-26, Fort)

- Symptôme : sur les reverse, voitures hors route, empilées, chute au départ.
- Cause : `Blur_test\gamedata\xt\amax.bin` (et `multiplayer.bin`, `cityandroutenames.loc`) réécrits le
  2026-11-24 19:50, en même temps que `levels\flat_earth` (installation Map Builder), depuis une ancienne copie à
  30 reverse : les 25 routes pointaient vers les listes d'**origine** (grilles dans l'ancien sens) au lieu des
  clones `@ffff…` des actorpacks installés (studio12).
- Correction : 94 références d'`ActorLists` / `MultiplayerActorLists` remises comme dans `reverse_studio12`
  (`kslfwrite.set_array_ref`), 25 fiches changées, les ~400 fiches de Map Builder gardées. Sauvegardes
  `*.avant_20261126`. Noms et `Index` laissés (cohérents avec le `.loc` installé). `multiplayer.bin` non vérifié.
- **Leçon** : après une installation Map Builder dans `Blur_test`, vérifier les fiches reverse d'`amax.bin`.
- **Plantage au lancement (2026-11-26, Confirmé par l'utilisateur)** : la 1re correction ajoutait 53 entrées externes
  (`@ffff0004`…) **en fin d'index**, après celles de Map Builder (jusqu'à `0xffffff7d`) : index non trié → le jeu
  plante tout de suite (recherche par hash). `kslfwrite.resort_index()` retrie l'index et renumérote chaque slot
  (slot propre de chaque fiche = `item.idx`, et toute référence `low == 5`, en ligne, en tableau ou via pointeur
  interne). Contrôle : relu, toutes les fiches ont les mêmes valeurs, types et hashes (seuls les noms `#slot` des
  fiches sans nom bougent). **Règle** : `add_external` avec un hash plus petit que le max → `resort_index()`.
- Promenade Loop : `uk_brighton_1.aid` d'origine remis (le `.aid` de `lap2aid` gardé en `.aid.lap2aid`).

## Pack LAN pour les autres joueurs (2026-11-05)
- `lan_pack/` : `make_pack.sh <build>` copie un build Reverse Studio dans `lan_pack/files` sans les parties propres à
  l'utilisateur (`plugins.lua`, plugin `musicctl`, `audio/`). `Installer.bat` / `Desinstaller.bat` (relance en
  administrateur, Blur étant dans Program Files) → `install.ps1` : sauvegarde chaque fichier remplacé dans
  `pack_backup\`, liste les ajouts au fil de l'eau (`added.txt`), ôte la lecture seule, AJOUTE ses `require` au
  `plugins.lua` du joueur (jamais remplacé). Désinstallation : restaure, supprime les ajouts et les dossiers vides.
- Testé hors jeu sur des copies factices (2026-11-05) : installation puis désinstallation = fichiers et dossiers
  identiques à l'avant (sha1). Piège trouvé : `plugins.lua` d'origine en lecture seule. Pas encore essayé sur le PC
  d'un autre joueur ni en partie LAN.
- Suite prévue : difficulté Hardcore au-dessus de Difficile, onglet « Reverse » dans le menu multi.

## Pack musique pour la communauté (2026-11-13)
- `music_pack/` : `make_zip.py` → `Jeux_WII\Blur_Music.zip` (26 Ko, en anglais) : `Choose music.bat`, `Launch Blur.bat`,
  `Uninstall.bat`, `README.txt` (tutoriel), `Music\` (dossier « original » + une playlist vide), `tools\` (`pack.py` +
  `make_music.py`, `blurbaf.py`, `blurpak.py`, `musicctl.lua` du dépôt). Aucun fichier du jeu ni morceau dedans.
- Le dossier `Blur_Music` se pose à côté de `Blur.exe`. Premier lancement (`pack.py`) : `cache
oot.pak` → racine du
  jeu et `root_streaming.pak` → `audio\`, extraits **depuis les paks du joueur** (fichiers en clair déjà présents
  gardés), puis paks (et `.sig`) renommés `.off` ; originaux utiles gardés dans `tools\data` (variable
  d'environnement `BLUR_MUSIC_E` lue par `make_music`) ; son de la touche (`make_music.music_key_sounds`, déplacé de
  `make_reverse`) ; plugin `musicctl` + `require` ajouté au `plugins.lua` du joueur. Tout est noté dans `<jeu>\Blur_Music_backup\` (hors du dossier du pack depuis le 2026-11-13 : un testeur a remplacé `Blur_Music` par une nouvelle version et perdu la sauvegarde de l'installation interrompue ; récupération manuelle décrite dans le README)
  (fichiers ajoutés, paks renommés, fichiers remplacés sauvegardés) : `Uninstall.bat` remet le jeu à l'identique.
- Python 3 + ffmpeg à installer par le joueur (liens dans le README) ; numpy + numba installés par pip depuis `Choose music.bat`. **Version « douce » (2026-11-13)** : l'antivirus d'un testeur a bloqué le pack (« virus detected », fausse alerte : Defender ne détecte rien) ; les `.bat` ne se relancent plus en administrateur et n'installent plus rien par winget ; `pack.py` teste l'écriture dans le dossier du jeu et demande « Exécuter en tant qu'administrateur » si besoin. **Détection identifiée (2026-11-13)** : `Trojan:Script/Wacatac.B!ml` (Defender, modèle « !ml » du cloud, pas une signature), au téléchargement du zip depuis une pièce jointe Discord (`cdn.discordapp.com`), chez le testeur et chez l'utilisateur (Opera, Chrome), y compris sur la version douce (`202c08d`). Le même zip, scanné localement par `MpCmdRun` même avec une marque Zone.Identifier Discord, ne déclenche rien : verdict de réputation (fichier inconnu + hébergeur Discord), pas un fichier précis du pack. Pistes : déclarer le faux positif à Microsoft (soumission WDSI, à refaire pour chaque nouveau zip), héberger ailleurs (release GitHub…), « Autoriser » dans Sécurité Windows.
- **Publication (2026-11-13)** : dépôt public `Ov3r-MAG1STR4L/blur-music-pack` (local `Jeux_WIIlur-music-pack`, commits avec l'adresse noreply GitHub, pas l'e-mail perso) = un `README.md` de présentation (avertissement Wacatac compris) ; le zip est attaché aux releases (`v1.0`). Nouvelle version : `python music_pack/make_zip.py`, puis dans `blur-music-pack` : `gh release create vX.Y ../Blur_Music.zip --title ... --notes ...`. Le dépôt `blur-re` reste privé. Pas de lanceur : les joueurs
  démarrent Blur par d'autres outils (TextMod…). **Départ aléatoire dans le jeu (2026-11-13, simulé, à confirmer en
  jeu)** : l'index du mélange repartait de 0 à chaque lancement (même ordre à chaque session sans reconstruction).
  `make_music.random_start` : script `MusicShuffleStartScript` ; si `MusicShuffleStarted` (type 20) vaut 0, il le met
  à 1, tire le sélecteur d'origine `InGameMusicSelectorIndex` (inutilisé par le mélange, réécrit avec min(n, 32)
  entrées) et fixe l'index selon la valeur tirée, puis appelle la lecture ; ensuite il appelle seulement la lecture.
  Les deux appels `0x1200 lecture` (NextTrack, RaceStart) passent par lui. `jboadump.py` ne lit pas
  `music_controller.dat` (noms d'ondes dans la table des noms).
- **Testé hors jeu (2026-11-13)** sur un faux dossier de jeu (paks réels) : installation, menu, remélange,
  désinstallation = fichiers identiques à l'avant (sha1, lecture seule de `plugins.lua` comprise) ; fichiers produits
  identiques à ceux validés en jeu dans `Blur_test`. **Pas testés** : les `.bat` (élévation, winget), une vraie
  installation de Blur, et le jeu **en ligne** avec les paks `root` / `root_streaming` en clair.

## Étude : popup « morceau en cours » en course (2026-11-13, lecture des 144 scripts BZUI, rien testé en jeu)
Demande de la communauté : afficher le titre quand la musique change. Deux questions.
- **Afficher un texte en course : Probable.** Le HUD (`Screens\Ingame\HUD.lua`) crée ses éléments avec
  `UIButtons.CloneXtGadgetByName(contexte, gabarit)` puis `FindChildByName`, `SetActive`, `ChangePosition`, et le texte
  avec `ChangeText(id, texte)` (UIButtons ou Amax). Gabarits texte candidats : `ProgressMessage`, `FanMsg_Main_RB`,
  `Points_Title`. `UIScreen.AddMessageNow(UIEnums.GameMessage.X)` envoie des messages au moteur, pas du texte.
  **Le texte passé à `ChangeText` est une clé** : nombre = `UIText.X` (entrée `.loc`), chaîne = clé aussi
  (`'HUD_' .. n .. '_POS_NUM'` dans `hud.loc` ; `'PROFILE_PAD' .. n .. '_NAME'` absente des `.loc` : valeur fournie par
  le moteur). Les popups (`Popups\TheCustomPopup`, `SCUI_Popup`) distinguent `text_id` (nombre) et `text_string`
  (chaîne). Pas de fonction « texte libre » trouvée. `SetXtVar` règle des propriétés graphiques (`render_state…`),
  pas du texte. **Voie la plus sûre** : le pack écrit les titres dans un `.loc` (`blurloc.py`, déjà utilisé pour les
  routes inversées ; imposerait de sortir aussi `gamedata.pak`) et le plugin appelle `ChangeText(id, "CLE_DU_MORCEAU")`.
  À tester aussi : une clé absente des `.loc` est-elle affichée telle quelle ?
- **Savoir quel morceau joue : Impossible directement (Fort).** Aucune fonction Lua ne lit le graphe audio : le Lua n'a
  que les options (`Amax.Options`, `UpdateAudioOptions`), `Start/StopIngameMusic`, `UISystem.PlaySound`. Le choix se
  fait dans `music_controller.dat` (départ aléatoire compris). **Piste** : inverser le sens, le Lua choisit le morceau.
  Le seul canal Lua → graphe connu est l'option `music_type` (entrée `MusicType`, porte à 0,5) ; dans le menu ce n'est
  que l'index du choix (`GetSelection(MusicModeId)`). **Hypothèse à tester** : le moteur transmet-il une valeur
  quelconque (2, 3…) au graphe ? Si oui : le graphe joue le morceau n° `MusicType - 2`, le plugin connaît l'ordre
  (fichier Lua écrit par le pack) et affiche le titre. Fin naturelle d'un morceau : le plugin devrait la prévoir par
  les durées (pauses, recommencement : fragile) ou le graphe enchaîner seul (le plugin ne saurait plus).
- **Sonde 1 (`music_probe.py`), essai en jeu 2026-11-13 (LAN, Blur_test)** :
  - **Confirmé en jeu : le Lua choisit le morceau.** `Amax.UpdateAudioOptions` avec `music_type` = 2 puis 3 (en passant
    par 0 pour franchir la porte) : le graphe reçoit la valeur telle quelle ; `RaceStartScript` patché a joué le
    morceau A (2) puis B (3), comme prévu. Le moteur ne borne pas l'option à 0 / 1.
  - **Confirmé en jeu : `UIText.X` = code (hash) de la clé dans le `.loc`** (`UIText.HUD_POS` = 15029575, le hash de
    `HUD_POS` dans `hud.loc`). Donc une entrée `.loc` ajoutée avec un hash choisi devrait s'afficher via
    `ChangeText(id, hash)` (affichage pas encore vu).
  - **Popup de montée de rang absente en LAN** : `GUI.mp_rank_up_ids` = nil (créée seulement en multijoueur en ligne,
    probablement aussi absente en carrière). Il faut une autre méthode d'affichage (sonde 2 : élément cloné d'un
    gabarit du HUD présent dans toutes les courses).
  - Touches : `UIButtons.GetKeyInput()` donne `CMN_8` pour la touche 8, `CMN_1` pour 1.
- **Sondes 2 et 3 (2026-11-13)** : la globale `GUI` vaut nil quand le plugin réagit (le jeu ne la remplit que pendant
  le code du HUD) ; les fonctions `HUD_*` sont dans `_G` (`getfenv` = `_G`) ; une **globale `HUD`** existe
  (`HUD.ViewportId3d[vp]` = parent des messages de fans dans le code du HUD).
- **Piège AMAX, Confirmé par un plantage (sonde 4, 2026-11-13, dump `Blur.exe+0x6E8519`, écriture dans
  `lua5.1.dll+0x3DA78`)** : deux copies de Lua dans le processus (celle de `Blur.exe` et le `lua5.1.dll` d'AMAX). Une
  table créée **vide au chargement du plugin** (par `lua5.1.dll`) pointe sur le nœud vide statique de `lua5.1.dll` ;
  quand du code exécuté par le Lua du jeu (hook, wrapper) y ajoute une clé, il ne reconnaît pas ce nœud et écrit
  dedans : violation d'accès. **Règle** : créer les tables qui seront remplies dans un hook, jamais au chargement
  (`musicctl` le faisait déjà pour `seen`).
- **Sonde 4 corrigée, en jeu 2026-11-13 (LAN, Blur_test) : Confirmé, aucun plantage, tous les appels `ok`.**
  - Globale `HUD` = `{ViewportId, ViewportId3d, GetScreenScale, SetupPlayerViewports}` ; `ViewportId[1]` = 511,
    `ViewportId3d[1]` = 767 (index de 1 à 4) : parents utilisables directement.
  - La `GUI` du HUD se capture en enveloppant les 46 fonctions globales `HUD_*` (vue dans `HUD_UpdateCombo`) ; elle
    contient `inter_3d_ids`, `safe_2d_ids`, `mp_rank_up_ids`… **La popup de montée de rang existe en LAN**
    (`mp_rank_up_ids` = table, root 39935, info 40959) : la conclusion « absente en LAN » de la sonde 1 était fausse
    (mauvaise table `GUI`).
  - `UIButtons.CloneXtGadgetByName("hud_objects", gabarit)` + `SetParent` + `ChangeText(id, hash)` + `SetActive` :
    acceptés pour `Points_Title`, `Position_Title`, `Checkpoint_Title` (ids de clone croissants ; la sonde en crée un
    par appui : la version finale doit réutiliser un seul élément).
  - **Confirmé à l'écran (captures de l'utilisateur)** : le texte ajouté à `hud.loc` sous un hash choisi
    (0x0B1E0001) **s'affiche** via `ChangeText(id, hash)`. Titres clonés (`Points_Title`…) : énormes (police des
    chiffres), en haut à gauche, chevauchent le HUD : à écarter. **Popup de montée de rang** : centrée, animée par le
    jeu (`TimeLineActive("mp_rank_up", true, 0)`), grand titre bleu « Rank Up » + `rank_info` en petit dessous
    (notre texte) ; défauts : le titre « Rank Up » et l'icône de rang vide (carré noir). **Candidat retenu** pour le
    popup « morceau en cours » (changer le titre, masquer l'icône).
- **Repli simple** : afficher le titre seulement après un appui sur « suivant »… impossible aussi sans savoir lequel
  le graphe a tiré. Tout dépend donc du test `music_type`.
- Essai proposé (Blur_test) : graphe sonde où `MusicType` = 2 et 3 jouent deux morceaux précis, plugin qui écrit 2 ou
  3 sur une touche, et `ChangeText` d'une clé `.loc` ajoutée + d'une clé absente sur un clone de `ProgressMessage`.

## Bandeau « morceau en cours » intégré (musicctl 0.3, 2026-11-13, projet L)
- **Placement (Confirmé en jeu, sondes 6-7)** : parent `HUD.ViewportId3d[1]` (celui du vrai « Position » ; sous
  `HUD.ViewportId` rien de nôtre ne s'affichait), unités du HUD (`GetSize` du parent = 74 x 40,8 ; x ≈ 17,75 px d'une
  capture de 1552 px), origine au panneau Position ; **garder le z** de l'élément dans `ChangePosition` (z = 0 masquait
  tout) ; un élément déplacé apparaît une image à sa place par défaut. Position retenue par le joueur avec les touches :
  (-4,5 ; 8) = bas gauche. Fond = `Pos_Backing` + son enfant `Pos_BackingMiddle` (deux morceaux du dégradé
  `hud_grad`, à élargir ensemble) ; mode `IntensityAsAlpha` : `SetAlphaIntensity(id, a, a)` pour le faire clignoter.
- **Chaîne** : `make_music.build` lit les titres par `ffprobe` (« interprète - titre », le titre seul s'il contient
  déjà « - », sinon le nom du fichier), écrit `hud.loc` (hash 0x0B1E1000 + position) et génère `musicctl.lua`
  (`local TRACKS = { {hash, secondes}, ... }` dans l'ordre du mélange) ; `position_start` ajoute à `RaceStartScript`
  « si MusicType = p + 2 : démarré = 1, index = p, lecture » (vérifié par `position_check`). Le plugin tire p au
  début de course (1 → p + 2 sans franchir la porte), suit les fins de morceau par minuterie (`os.time`), passe au
  suivant (double L3, ç / à : 0 puis p + 2) et rend l'option Musique en fin de course et dans les menus.
- **À vérifier en jeu** : moment du premier morceau (`FIRST_START` = 4 s estimé), dérive de la minuterie, pause,
  épave, accents dans la police. Pack : `gamedata.pak` désormais mis de côté aussi (non retesté hors jeu).

### musicctl 0.5 : retours de joueurs (2026-11-20, testé hors jeu seulement)
- **Fichier audio illisible** (un faux `.mp3` : page web ou vidéo renommée, téléchargement coupé) : `pcm48` cherchait
  la ligne `I: … LUFS` de ffmpeg (`IndexError`). Désormais `make_music.Unreadable` : le morceau est sauté avec le
  message de ffmpeg, la préparation continue.
- **Fin de morceau dans le graphe (Probable, lu dans les données)** : chaque objet son `InGameMusicNN` (type 60) a en
  mot 12 l'index de `InGameLicensedMusicNextTrackScript` (mot 13 = 0x10000) : le script appelé à la fin du son.
  `MusicTypeResetScript` arrête la piste sans le déclencher (un skip ne joue pas deux morceaux). Sémantique de `cmp`
  (0x1317) : saut si **égal** (`RaceStartScript` : MusicType = 0 → muet ; morceau déjà en lecture → rien).
- **Décalage bandeau / son en lecture continue** : le plugin suivait les fins par minuterie `os.time` (secondes
  entières), départ estimé (`FIRST_START`), enchaînement du graphe non observable : l'écart s'accumulait, le skip
  remettait à zéro. Correctif : `make_music.managed_chain` remplace ce mot 12 par `InGameMusicEndedScript`
  (MusicType = 1 → morceau suivant comme avant ; sinon `InGameMusicPlayingVariable` = 0, silence) et le plugin fait
  lui-même chaque changement comme un skip (0 puis p + 2) à la fin calculée : bandeau et son changent ensemble,
  l'erreur ne porte que sur un morceau (fin coupée ou court silence). Horloge = somme des temps d'image passés à
  `FrameUpdate_Wrapper(delta)` (secondes : `GuiBank.lua` les retranche à `automation_timer`).
- **Départ forcé** : `make_music.force_start` : `MusicType` = 1000 + p → `RaceStartScript` arrête ce qui joue et lance
  la position p (tests placés avant « déjà en lecture »). Utilisé en début de course pour un nouveau morceau ; un
  morceau qui continue (plus de 20 s restantes) garde p + 2.
- **Double musique en destruction / chrono de carrière** : ces épreuves ont leur graphe (`music_destruction`,
  `music_checkpoint`) ; la valeur p + 2 posée par le plugin relançait la playlist par-dessus. Le plugin reste en dehors
  quand `Amax.SP_IsDestructionRace / SP_IsDestructionFD / SP_IsCheckpointRace / SP_IsCheckpointFD` (lus dans
  `HUD.lua`) répond vrai, puis repart sur un morceau connu (départ forcé) à la course suivante. Boss : non vu.
- **Volume musique à 0** (`OptionsTable.music_vol`, indépendant de `music_type` : `Options_Audio.lua`, 0 = Off,
  1 = On) : pas de bandeau ni de pochette (demande du joueur).
- **Autre bug trouvé** : depuis la pause, `Shared\Options|Help|GarageMini` et les popups n'ont pas le préfixe
  `ingame\` : le plugin croyait la course finie et en recommençait une au retour. Désormais suspendue (option rendue
  au joueur pour l'écran Options) puis reprise au retour d'un écran `ingame\`. `TUNE` (touches 1-8 qui déplaçaient la
  pochette) coupé dans la version des joueurs.
- **Bandeau perdu après une épave** : `HUD.lua` ouvre `Ingame\SpWrecked.lua` dans un contexte à lui
  (`GoScreen(écran, UIEnums.Context.SpWrecked)`), par-dessus le HUD qui reste, et la fermeture ne repasse pas par
  `GoScreen` : le plugin le prenait pour une sortie du HUD (`hud_ready` faux jusqu'à la course suivante). Un écran
  ouvert avec un contexte autre que `Main` est maintenant ignoré. La pause, elle, passe par `GoScreen` sans contexte.
- **Pack 1.2.2** (branche `pack-1.2.2`, depuis `610a8ad` = 1.2.1) : ces seuls correctifs, sans les pochettes ni le
  nettoyage des titres (plugin 0.31 = 0.3 + correctifs).
- Vérifié hors jeu : construction (simulations `force_check`, `position_check`, `ended_check`), plugin compilé et
  exécuté par le `lua5.1.dll` d'AMAX avec une fausse API (course, fins de morceaux, skip, volume 0, pause → Options,
  destruction, course suivante). **À essayer en jeu** : silence ou fin coupée aux changements, `FIRST_START`,
  destruction / chrono, retour d'Options.

### Animation « message de fans » (popup qui s'ouvre au centre et se referme) — 2026-11-16, **confirmé (ui.json)**

- Popup des fans gagnés (percuter, détruire une voiture…) : `bra_FanRoot` (TopCentre, y −35) → `dmy_FanDummy` →
  `bra_FanBlobSingle` (une ligne) / `bra_FanBlobDouble` (deux lignes) → fond `gfx_FanBlobSingleC` 250 × 30
  (`gfx_FanBlobDoubleC` 250 × 44), couleur `!220 5 8 10`, MiddleCentre, **échelle x de départ 0**. Texte
  `txt_FanMessage` (Main_1, alpha de départ 0, MiddleLeft) et `txt_FanMessageName` / `txt_FansAdded`.
- Timeline `fan_message`, 2,5 s, type Stop. Clés en fraction de la durée :
  - fond, `scale.x` : 0 jusqu'à 0,05 → 1 à 0,125 (ouverture depuis le centre en ≈ 0,19 s) → 1 jusqu'à 0,875 →
    0 à 0,95 (fermeture sur lui-même en ≈ 0,19 s) ;
  - texte, `alpha` : 0 jusqu'à 0,1125 → 1 à 0,1875 → 1 jusqu'à 0,8125 → 0 à 0,8875 (le texte apparaît après
    l'ouverture et disparaît avant la fermeture).
- Attention : `TimeLineActive(label…)` est global par label. Lancer `fan_message` déclencherait aussi le vrai popup
  de fans du jeu. Pour notre popup (pochette d'album, idée de Лагман, ouverture de Md), il faut reproduire ces clés
  nous-mêmes à chaque image (`ChangeScale` sur x, `ChangeAlpha` sur le texte), comme pour la bannière.

### Pochette d'album dans le HUD (2026-11-16, **confirmé en jeu** : planche dans `ui_common.bpr`)

- Demande : un carré au-dessus du titre de la bannière, aligné à gauche (croquis du joueur), avec l'ouverture /
  fermeture de `fan_message` ; le pack redimensionne lui-même les images (ffmpeg).
- Ajouter des images dans les `.bpr` est fragile (vignettes blanches, 6 emplacements libres seulement) : pas viable
  pour une image par morceau.
- Le code Lua du jeu appelle `UIButtons.ChangeTexture` (52×), `ChangeTextureUV` (13×), `LoadTextureClone` (7×), et
  le mode photo charge des images à l'exécution (`StartAsyncLoadPhotos`, `DecodeDownloadedPhoto`, `Photo_Loaded`).
  Pistes : (a) une planche (atlas) de pochettes dans une texture existante, chaque pochette choisie par
  `ChangeTextureUV` ; (b) charger un fichier image à l'exécution comme le fait le mode photo. Sonde à faire : signatures
  de ces fonctions et format des photos sur le disque.
- **Sonde artprobe (2026-11-16), confirmé en jeu (Blur_test)** : une image nommée s'affiche sur un carré du HUD.
  - Gabarit : `Position_Team_Icon` (1,625 × 1,625, même espace d'unités que la bannière) cloné sous
    `HUD.ViewportId3d`, BottomLeft. `gfx_FanBlobSingleC` est dans un autre espace (250 × 30) : 6 × 6 = un point en haut
    à gauche.
  - `UIButtons.ChangeTexture({filename=NOM, pos={u,v}, size={u,v}}, 0.0, id)` **puis**
    `UIButtons.ChangeEffectIndex(id, UIEnums.EffectIndex.MultiTexture)` : sans le second appel, éclat blanc. Vu :
    `light_paint_02` (la traînée) dans le carré. `ChangeTexture` ne signale pas d'erreur pour un nom inconnu.
  - Ouverture / fermeture façon `fan_message` par `ChangeScale(id, sx, 1, 1)` : fonctionne.
  - Placement choisi par le joueur (final, 2026-11-16) : x 4,2, y 12,4, côté 7,7 (essais : x −2,8, y 16,9, côté 8,2) (unités HUD ; 0,1 ≈ 2,3 px en 1080p).
  - Prochaine étape : une texture à nous (planche de pochettes) que `filename` peut désigner.
  - **Planche ajoutée : confirmé en jeu (2026-11-16)**. `artatlas.py` ajoute `blur_music_art` (DXT1 1024², 1 mip,
    4 × 4 cases de 256 px) à `ui\data\ui_common.bpr` avec `blurbpr.rebuild` (63 → 64 images, originales
    identiques) : le jeu la trouve par son nom, et `pos` / `size` en UV (0,25) choisissent la case. Les vraies
    pochettes s'affichent. Elles sont beaucoup trop vives (lumière / bloom du HUD avec la couleur blanche) :
    réglage de luminosité par le gris de `ChangeColour` à l'essai. Pochettes = images intégrées aux MP3 (ffmpeg).
  - Règle demandée par le joueur : pas de pochette pour un morceau → pas de carré.

## Prototype « Blur 2 » Xbox 360 du 31/08/2010 (2026-11-09, liste de l'archive, rien d'extrait sauf un en-tête)
- Archive `Downloads\Blur 2 (Aug 31, 2010 prototype).rar` : RAR5 de 6,2 Go (7,0 Go décompressé), 979 fichiers. Le
  `tar` de Windows refuse (dictionnaire trop grand), il faut 7-Zip. Dossier `KanzenDev\` (nom de code « Kanzen »),
  exécutable `Kanzen_Speed.xex`.
- **Pas de malware** (Confirmé sur la liste) : aucun exécutable Windows (`.exe/.dll/.bat/.scr/.lnk/.js/.ps1`…) ni
  d'archive imbriquée. Le seul binaire est le `.xex` Xbox 360, qui ne s'exécute pas sous Windows.
- Moteur identique à Blur PC (Confirmé) : mêmes extensions (`.level/.levelrender/.levelphysics/.levelstream`, `.pak`,
  `.loc`, `.xt`, `.bik`, `.model`) et un dossier par carte avec `level.level`.
- **Mais en gros-boutiste** : l'en-tête est `"360 Level"` + `00 00 00 EC`, contre `"  CPLevel"` + `EC 00 00 00` sur
  PC. Les cartes ne peuvent pas être copiées telles quelles : il faut un convertisseur d'octets (et de textures Xenon).
- 51 cartes, dont 32 absentes de Blur PC : detroit, dubai, hong_kong, miami, liverpool, odessa, north_africa,
  la_city, ski_resort, kanzen_la_downtown/river, uk_brighton_storm/sunny, mparena_* (carpark, skiresort,
  skyscrapers, superbowleasy/hard, temple), circuit_dom, ai_circuit_* (loop, corkscrew, jump, wallride), et des
  cartes de test (physics, traffic, vehicle, graphical). Également `debug_values.xml` / `debug_frontend.xml`.
- **Maps exploitables** (taille de `levelrender`) : la plupart des cartes « nouvelles » n'ont **aucun visuel**
  (render 0 Mo, collisions seules) : detroit, hong_kong, la_city, liverpool, odessa, north_africa, ski_resort, miami,
  ai_circuit_*. Maps texturées inédites : uk_brighton_storm (156 Mo stream), uk_brighton_sunny (178), kanzen_la_river
  (91), dubai (79, partielle ?), kanzen_la_downtown (50), circuit_dom, mparena_superbowleasy. Aucun `.aid` (IA) dans
  l'archive. Les streams X360 font environ 60 % de la taille PC (textures Xenon compressées/tilées, Probable).
- **`level.level` X360 = PC avec les octets inversés** (Confirmé sur uk_brighton, 1802 contre 1803 octets) : mêmes
  blocs dans le même ordre (`Header`, `MdlDat`, `StrTab`, `Models`, `Element`, `Constr`, `NavDat`, `Advert`), noms en
  ASCII inchangés, champs 32 bits (entiers et flottants) et 16 bits inversés. Les 19 maps communes PC/X360 servent de
  référence pour valider le convertisseur. Premier test prévu : uk_brighton X360 → PC, puis uk_brighton_storm.
- **Gros fichiers de Brighton X360 et PC** (2026-11-09) : `levelphysics` a la même taille (5 595 906 octets).
  72 % des mots de 32 bits se retrouvent par inversion simple (32 bits : 50,7 %, deux fois 16 bits : 8,1 %, identiques :
  13,3 %). Le reste demande la structure. `levelrender` : 12,7 Mo contre 11,7 (sans doute des shaders X360).
  `levelstream` : 190 Mo contre 308 (textures Xenon). Mêmes blocs `ARCH`/`AR` (écrits `RA` sur PC).
- **Tables `.bin` X360** : même format KSLF, magie `FLSK`, champs en gros-boutiste. Les mots de pointeur (table des
  parents, pointeurs internes) sont deux u16 : il faut faire une rotation de 16 bits après lecture en gros-boutiste.
  Schéma lisible. Décodage complet des enregistrements pas encore au point (12 tables sur 39) : les références des
  tableaux sont à revoir. Copie de travail hors dépôt (`blurxt_be.py`).
- **Voitures de Blur 2 au 31/08/2010** (Confirmé, noms des fiches `AmaxVehicle`, ici dans `Vehicles.bin` et non
  `amax.bin`) : 86 fiches contre 81 sur PC. Seulement **2 nouveautés, des véhicules de trafic** (`Traffic_M939_Truck`,
  `Traffic_Van`), et `Ford_FR100_Stock` retirée. Clés de texte nouvelles mais vides : `VEH_MOD_CAMARO_RAT_MOTORMASH`,
  `VEH_MOD_S3_MOTORMASH/SLOW/SLOWER`, `VEH_MOD_VIPERGTSR_Aplus` (variantes prévues, sans fiche). Pas de nouvelles
  voitures jouables dans ce prototype.
- À suivre : d'après l'utilisateur, MD a mis à jour Blur Map Builder avec une intégration de modèles de véhicules
  (reprenant les caractéristiques des voitures du jeu) et une caméra avec enregistrement des courses. Notre copie
  locale de Map Builder (v1.0.0) n'en contient rien : récupérer la nouvelle version.
  Mise à jour 2026-11-23 : intégration de voitures confirmée par les notes de version (voitures perso depuis la 1.0.8,
  remplacement 2.5.0, export `.glb` 2.6.0 ; voir « Map Builder 2.6.0 à 2.7.1 ») ; **aucune caméra d'enregistrement
  de course** dans les notes de 1.0.0 à 2.7.1.

### Prototype Blur 2 du 10/11/2010 (2026-11-09, liste de l'archive et du gamedata.pak)
- `Downloads\Blur 2 (Nov 10, 2010 prototype).rar` : 3,6 Go, 287 fichiers, `Kanzen_Release.xex` + `Kanzen_Speed.xex`.
  **Sain** : seul fichier Windows, `levels\liverpool\Shortcut to liverpool.lnk`, un raccourci vers le partage réseau
  du studio `\BIZGAME01\KanzenDev\...` (aucune commande).
- **Maps bien plus avancées qu'en août** (stream / render en Mo) : dubai 132/10,7 (août 79/7,2), ski_resort 79/13,
  la_freeway 77/4 (nouvelle), la_longbeachdocks 80/9 (nouvelle version), miami 60/8, hong_kong 33/63, odessa 17/44,
  la_city 16/31, liverpool 0,5/66, quickexport 11/78 ; arènes `mp_*` (barcelona, bowlarena, detriot, skiresort,
  skyscrapers, temple) et cartes `_test_*`. Les maps PC Brighton, Hackney, LA, Tokyo, Haruna et SF n'y sont plus en
  fichiers de niveau. Un render énorme pour un stream minuscule (liverpool) laisse penser que la répartition
  géométrie/textures a changé (à vérifier).
- `cache\gamedata.pak` X360 : magie `PAK2` (= `2KAP` à l'envers), même table de noms XOR. Dans les entrées de 40
  octets, **page de départ = champ 7** (champ 6 sur PC). Les données ne sont ni zlib ni deflate : sans doute du LZX
  Xbox 360 (XMemCompress), décompresseur à trouver. Contenu listé (303 fichiers) :
  - **`.aid` d'IA pour Liverpool** : `route_01_docklands.aid`, `route_02_the_strand.aid`. Plus les `.aid` des maps PC
    (même taille que sur PC pour usa_la_river_6).
  - `vehicles.bin` refait (94 Ko) + `oldvehicles.bin` (146 Ko) + `oldracingphysics.bin` : la table des voitures a été
    remaniée entre août et novembre. Contenu à lire une fois le LZX décodé.
  - `gamedata\events\*.csv` (épreuves t1e6, bossbattle…).
- **Décompression LZX X360 résolue** (2026-11-09, `lzx.py`, Confirmé : packs.bin, vehicles.loc, vehicles.bin et
  oldvehicles.bin sortent aux tailles exactes) : trames XMemCompress `[FF, u16 BE usize, u16 BE csize]` ou
  `[u16 BE csize]` (usize 0x8000), flux LZX **classique (CAB)** : mots de 16 bits petit-boutistes, un bit E8 au début
  du flux, puis chaque bloc = type sur 3 bits (1 verbatim, 2 aligned, 3 uncompressed) + **taille sur 24 bits** (pas
  de bit « taille par défaut »). Fenêtre de 128 Ko (17 bits, 34 slots). Piège : le premier en-tête occupe 28 bits
  dans les deux variantes, l'erreur n'apparaît qu'au deuxième bloc. Lent en Python pur (environ 100 Ko/s).
  `PAK2` v3 (`root.pak`) : noms sans dossier.
- **Voitures de Blur 2 au 10/11/2010** (Confirmé, fiches `AmaxVehicle` de `vehicles.bin`) : liste **entièrement
  refaite**, 45 fiches. L'ancienne liste de Blur 1 (83 fiches) est passée dans `oldvehicles.bin`. Nouvelles :
  Arash AF10, Ariel Atom, BMW EfficientDynamics, BMW M1 Concept, BMW M3 Concept Race, Bentley Continental
  Supersports, Bugatti Veyron, Cadillac Ecojet, Caparo T1, Camaro Concept, Challenger Concept, Dodge Charger,
  Ferrari 599XX, Ferrari FXX, Ford Shelby GR1, Bronco Concept, Ford GT90, Ford Indigo, Gumpert Apollo, Hummer HX,
  Infiniti Essence, Jaguar C-X75, Jeep Wrangler Rubicon, KTM X-Bow, Lamborghini Reventón, Range Rover Evoque, Light
  Car Company Rocket, Mazda Furai, Mercedes LAPV6X, Mitsubishi Concept-RA, Nissan GT-R, Pagani Cinque, RUF CTR3,
  RUF Dakara, RUF RGT8, Renault DeZir, Shelby GT500 et GT500 « Eleanor », Ultima GTR, plus Bowler Nemesis,
  Corvette ZR1, Hummer H2 et Mégane Trophy (sans suffixe `_Stock`).
- **Modèles 3D présents dans `root.pak`** pour ces nouvelles fiches : BMW M3 Concept Race (6,3 Mo, taille d'une
  voiture PC complète, 4,6 à 6 Mo), Ultima GTR (1,1), Shelby GT500 (0,8), GT500 Eleanor, Evoque, LCC Rocket,
  Corvette ZR1 (0,6), Bowler Nemesis (0,5), Hummer H2 (0,4), RUF RGT8 (0,3). Les petits sont probablement des
  versions simplifiées ou incomplètes (à vérifier). Les 33 autres n'ont pas de modèle dans ce build. Un second `.lnk`
  (`shortcut to levels.lnk`) est rangé dans root.pak (raccourci réseau du studio, inoffensif).
- **`root.pak` X360 v3** (Confirmé sur la BMW) : données d'un fichier = u32 BE `0x10000`, puis par morceau de 64 Ko
  `[u32 BE csize][flux LZX en trames XMem, terminé par 0000 + bourrage]`. `csize = 0xFFFFFFFF` = morceau **stocké**
  (64 Ko bruts, données déjà compressées comme les textures). Page de départ = champ 7 de l'entrée, comme gamedata.pak.
- **BMW M3 Concept Race de Blur 2** (2026-11-09, `bmw_m3conceptrace.model`, 6 293 619 octets, `360 Model`) : mêmes
  blocs qu'une voiture PC (`Header`, `MdlDat`, `Models`, `Element`, `Constr`, `Render`, `Scene`, `Coll`, `MtaDbg`), plus
  `SmpVol`, sans `StrTab`. Exportée le 09/11/2010 à 19:40 sur `UKLPLBUILDER02`. **Construite à partir des fichiers de
  la BMW M3 E92 Drift de Blur 1** (`z:\amax\cars\bmw_m3_drift\pictures\m3drift_*.tga`). Le journal d'export indique
  que ces textures « apparaîtront manquantes en jeu » : carrosserie en cours de refonte, textures pas encore
  branchées. M3 Drift PC : 4,2 Mo (exportée le 12/03/2010). Conversion X360 → PC du `.model` à faire (inversion
  d'octets bloc par bloc, comme `level.level`, et textures Xenon).

### Prototypes Blur 2 : exécutables déchiffrés et messages des développeurs (2026-11-12, lecture seule)
Rapport complet avec offsets : `Jeux_WII\blur2_aid\easter_eggs\rapport.md` (scripts dans `scripts\`).
- **Les `.xex` se déchiffrent** (Confirmé, image commençant par `MZ`) : ce sont des XEX2 devkit (ils importent `xbdm.xex`),
  chiffrés en AES avec la **clé devkit nulle** (clé de fichier à `sec_off + 0x150`, déchiffrée en ECB, puis le corps en
  CBC avec un IV nul) et en compression « basic » (blocs données + zéros, pas de LZX). Script :
  `easter_eggs\scripts\xexdec.ps1` (AES .NET). Dates PE : 31/08/2010, 04/11/2010, 10/11/2010 (Speed et Release).
- **`Kanzen_Release.xex` (10/11) est la meilleure source** : seul build à garder les assertions (les builds Speed les
  retirent). On y lit des noms de développeurs (CharlieA pour l'IA et les routes, LloydW, DavidG, GavinY, SteveB, WillB,
  Mark T, AS, SN) et quelques messages familiers (« Spawning Pools have gone tits up!!!!! », « speak to GavinY :( »).
- **`.loc` X360** = même OLTX que le PC, en gros-boutiste UTF-16BE (Confirmé sur 24 fichiers ; lecteur
  `easter_eggs\scripts\locbe.py`).
- **Noms officiels des routes de Dubaï** (Confirmé, `cityandroutenames.loc` du 10/11) : `CRN_DUBAI_1` « Route 01 - Business
  Bay », `_2` « Route 02 - Dubai Island », `_3` « Route 03 - Construction », **`_4` « Route 04 - Marina »**. Les autres
  villes de Blur 2 y ont aussi leurs routes (Detroit, Hong Kong, Liverpool, Miami, North Africa, Odessa, Ski Resort…).
- Contenus de développement nouveaux par rapport au PC : neuf « villes » personnelles `CRN_USER_*` (Ste_W, Gaz_R, Rob_H,
  Martin_B, Feargal_P, Dave_C, Dan_M, Derek_C, Nigel_M), « Zephyrus' Playground » (= Kanzen LA River), « Rollercoaster
  Test » (= `circuit_dom`), variables `Cheats.ShowAllGarage` et `Cheats.UnlockAllApps`, `Debug.ShowDevCities`, environ
  25 modèles de personnages de cinématiques `cut_*`, autocollants de test (« Barge-tastic »).
- `credits.txt` du gamedata = crédits Activision de Blur 1 (aucun crédit Blur 2). **Aucun message d'adieu ni allusion à
  la fermeture du studio** dans les exécutables ni dans les textes (recherche faite). Les builds datent du 10/11/2010 au
  plus tard, donc d'avant l'annonce de la fermeture du studio par Activision (environ une semaine plus tard ; date
  rappelée de mémoire, non vérifiée ici).
- Restes de Blur 1 (aussi dans `Blur.exe` PC, donc pas propres à Blur 2) : triche « voiture chromée », `UnlockShannon`,
  code de moto `RP_MotorbikeDynamics`, dialogues de debug « Mentor / Arch Rival / Buddy », adresse e-mail du système de
  log par e-mail du moteur.
- Non fait : sections `MtaDbg` des modèles (décompression LZX trop lente), `.xt` binaires, paks d'août.

## Projet tiers : BlurRebuilt (uKER) (2026-11-09, lecture du dépôt GitHub public)
- https://github.com/uKER/BlurRebuilt (C++, dernier push le 07/11/2026). Blur **recompilé à partir du code source
  PC qui a fuité** (« untouched leak », 20 770 fichiers, source de juin 2010) ; la branche `master` contient en fait déjà
  des retouches d'uKER (commentaires `[Blur2PC]`, vu le 2026-11-16) : DirectX 11, HDR, 64 bits, images par
  seconde débloquées, latence audio réduite, ultra-large. **Multi en ligne via Amax Emu** (`AmaxClientHost.exe`). Ne
  remplace pas `Blur.exe` : `BlurRebuilt.exe` + `fx11\` à copier dans le dossier du jeu (pour nous : dans la copie de
  test seulement), et la sauvegarde `%APPDATA%\Bizarre Creations\Blur` est partagée.
- Branches de travail (seule `master`, la fuite intacte + outils, est publique) : `blur1pc`, `blur1multi` et
  **`blurx`**, qui semble viser le contenu de Blur 2. Le code fuité contient `amax/library/Kanzen` (nom de code de
  Blur 2), on y lit « Blur 2 code recovered from Kanzen », une tâche « Business Bay » (quartier de Dubaï), et l'outil
  s'appelle `blur2pc_automation`. Règle du projet : « PC serializers are the format authority ».
- Pour nous : leur source fait autorité pour les formats (`.model`, `.level*`, KSLF, pak). Notre travail X360
  (LZX, `PAK2`, inversion d'octets, listes de voitures et de cartes) peut les intéresser, et inversement. Sujet
  juridique plus sensible qu'un mod de données : c'est du code source fuité.
- Échos de la communauté (Discord Blur, 2026-11-09, rapportés par l'utilisateur, Non vérifié) : quelqu'un annonce
  « bientôt » des maps de Blur 2 jouables en LAN. uKER porterait du contenu Blur 2 vers l'ancien moteur, disposerait
  d'un build Blur 2 inédit et compte s'attaquer à Blur DS. Le correctif 60 i/s de BlurRebuilt n'a pas encore été
  vérifié par la communauté (« so far none did it right »).
- **Fiches des 45 voitures Blur 2 (novembre) = coquilles vides** (Confirmé, lecture directe des champs
  `AmaxVehicle`, BE, 4 octets par champ) : classe A, toutes les stats d'interface (`UiSpeed`, `UiAcceleration`,
  `UiGrip`…) et `GameplayTopSpeed` à 0, style `Balanced`, poids `Light`, santé `Medium`. Seuls le nom et le
  constructeur diffèrent. 39 fiches pointent vers la **même** physique par défaut (réf. 287). Seules 5 ont leur
  propre physique (`dynamics`) : Corvette ZR1, Shelby GT500 Eleanor, Ultima GTR, Bowler Nemesis, LCC Rocket (ce sont
  aussi celles qui ont un modèle). `Traffic_Van` (2e fiche) est une copie de `Shelby_MustangGT500_Stock` de Blur 1
  (classe C, vitesse 174). Les voitures n'avaient pas encore été réglées quand le projet s'est arrêté.
- **Tracés des villes Blur 2 vus de dessus** (2026-11-09, `physmap_x360.py`, images dans `docs/blur2/`) : les
  `levelphysics` X360 de novembre sont en **version 11** (10 sur PC), avec un en-tête différent et des objets
  multiples, que le lecteur de Map Builder ne lit pas. Contournement : nuage de points tiré des suites de flottants
  BE qui ressemblent à des coordonnées (phase choisie par la plus faible variance de hauteur). Résultats lisibles :
  Hong Kong (ville en damier et route de montagne en lacets au nord, 3,7 x 4,5 km), Dubaï (réseau de boucles),
  Miami, Detroit, Odessa, North Africa, LA City, LA Freeway, Ski Resort (route de montagne de 8 km). `quickexport`
  ressemble à Ski Resort (export de test). Liverpool presque vide (collision de 0,7 Mo).
- **Projet Brighton Orage, premier bilan** (2026-11-09) : `uk_brighton_storm` (août) n'est **pas** une variante
  d'éclairage de `uk_brighton`. `level.level` de 472 Ko (dont 470 Ko de journal `MtaDbg`), collisions de 2,1 Mo contre
  5,6 Mo sur PC, stream de 156 Mo : la map a été reconstruite.
  - En-têtes de blocs X360 : nom ASCII inchangé, taille u32 inversée, 4 octets suivants **identiques** (`00 00 41 00`
    feuille, `00 04 43 00` conteneur, l'octet de type est à +14).
  - `levelphysics` = blocs `Header`, `Main` (flux d'objets physiques), **`Routes`** (conteneur de blocs `Route` : 4
    pour Brighton PC, 0,5 à 0,8 Mo chacun). Premier objet de `Main` sur Brighton = **type 6**, inconnu du lecteur Map
    Builder (qui ne gère que le type 0, maillage).
  - Brighton X360 d'août contre PC (même taille) : `Main` se convertit à 78 % par inversion simple (32 bits : 56,5 %,
    16 bits : 8 %, identiques : 13,9 %), `Routes` seulement à 60 %. Le reste = structures à champs de 8/16 bits non
    alignés (comme les triangles de 11 octets) : il faut connaître chaque type d'objet. Un convertisseur fiable demande
    de rétro-concevoir le chargeur physique de `Blur.exe` (FUN_009520a0) pour tous les types d'objets et pour `Route`.
- **Les villes Blur 2 ont leurs tracés de course** (Confirmé, novembre, bloc `Routes` des `levelphysics`) : sous-blocs
  `Route` pour Hong Kong 4, Dubaï 5, Miami 4, Detroit 4, Odessa 4, LA Freeway 4, LA City 4, Ski Resort 5,
  Liverpool 3 (North Africa, arènes `mp_*` et cartes de test : aucun). Dans Blur 1, un `Route` = la collision propre à
  une course (voir correction ci-dessous : barrières, pas la chaussée). Hors Liverpool, **aucun `.aid`** pour ces
  villes.
- **uKER bloque précisément là** (Reddit r/BlurGame, novembre 2026) : son portage Blur 2 est à l'arrêt faute de
  données d'IA pour les niveaux Blur 2 (« impossible to play with AI drivers »). C'est notre domaine : `blurroute.py`
  (format `.aid` complet, Confirmé), `aidreverse.py` (routes inversées roulées par l'IA en jeu), `trackrec.py`
  (relevé de trajectoires en roulant), et `gen_aid.py` de Map Builder (MD, MIT : `.aid` fabriqué depuis une ligne
  centrale). Pistes : ligne centrale tirée des blocs `Route` (surface de la course), ou d'un tour roulé dans son build.
  Échos communauté (kareteki, Non vérifié) : modèles « kanzen » avec la physique Blur 2, et 2 nouvelles voitures modélisées.
- **Correction : un bloc `Route` = les barrières propres à une course, pas la route** (2026-11-09, Brighton PC
  superposé à ses 4 `.aid`). Chaque `Route` est un flux physique complet (`Head`, version 10, objets) dont le premier
  objet est un maillage de type 0 lisible par `bmb_levelphysics` (en pointant `find_chunk` sur le bloc). Brighton :
  route 0 vide (32 o), route 1 = 16 951 sommets placés **dans les épingles** aux deux bouts du circuit (murs qui
  ferment les rues), routes 2 et 3 = premier objet minuscule (28 et 8 sommets) suivi de 0,6 et 0,8 Mo d'autres
  données : après le maillage vient un u32 (= nombre de triangles pour les routes 2 et 3) puis une structure inconnue.
  Conséquence : le tracé de course ne se déduit **pas** directement d'un `Route`. Il faut la ligne centrale d'un autre
  côté : tour roulé (position de la voiture), ou réseau de routes de `Main` moins les barrières du `Route`.
- **`lap2aid.py` : tour roulé → `.aid`** (2026-11-09) : CSV de `trackrec.py` (un tour au milieu de la route) →
  points tous les 20 m `{x, z, w, h}` → `road.Road(closed=True)` + `gen_aid.build_loop` de Map Builder (MainLoop,
  LOGIC, portes Start/InterOne/InterTwo). Hauteur prise du tour, largeur unique (`--width`, 24 m par défaut ; médianes
  réelles Brighton 1 : mainLoop 23,8 m, LOGIC 38,7 m). Gabarit `jpn_mharuna_1.aid` pris dans `blur_extracted` (le
  chemin `paths.UNPACKED` de Map Builder n'existe pas ici). **Auto-test** (`--self-test`, « tour » = milieu de la
  route d'un vrai `.aid`) sur `uk_brighton_1` : 741 points contre 742, écart des centres médian **0,94 m**, 95 % ≤
  6,2 m, max 9,4 m (virages lissés par l'échantillonnage à 20 m). Fichier généré installé dans `Blur_test` à la place
  de `uk_brighton_1.aid` (original gardé en `uk_brighton_1.aid.orig`) : **pas encore essayé en jeu**.
- **Premier essai en jeu de `lap2aid` (Promenade Loop = `uk_brighton_1`, 2026-11-09, enregistrement `trackrec --all`
  150 s)** : les IA suivent la forme du circuit, mais réapparaissent **12 à 20 fois chacune** (environ toutes les
  10 s), sont à 15 m ou plus du milieu de la route 10 % du temps, et 3 IA restent bloquées 40 à 70 % du temps ;
  l'arrivée était au mauvais endroit (signalé par l'utilisateur). Causes trouvées :
  1. porte Start posée à l'index par défaut de Map Builder (-493 ; 244 au lieu de -112 ; 85) → départ = début du tour ;
  2. largeur fixe de 24 m (route réelle 13 à 32 m) et un nœud de 119 m au raccord → largeur par point ;
  3. couloir LOGIC (voitures hors couloir remises en piste) = largeur de la route, alors que le vrai est **15 m plus
     large en médiane** (9,9 à 31,6) → marge de 8 m de chaque côté (`LOGIC_MARGIN`, médiane obtenue 44,4 m, vraie 38,7).
  Version corrigée installée dans `Blur_test`, **pas encore réessayée**. Rappel : l'auto-test ne compare que la forme.
- **Tracés du build d'août** (`docs/blur2/aug/`) : plusieurs villes y sont **plus complètes qu'en novembre** (points de
  collision août / novembre) : **Liverpool 106 k / 21 k** (réseau de rues, rond-point, boucle des docks bien
  visibles), LA City 437 k / 56 k, Detroit 574 k / 204 k. Miami presque vide en août (547 points). Les maps ont donc
  été refaites ou vidées entre les deux builds : comparer les deux avant de choisir une version.
- Pistes communauté (kareteki) : MP Temple serait le décor du menu multijoueur de Blur 2 (comme la voiture sur une piste
  de LA dans le menu de Blur 1) ; « redlinesnative » (francophone) a publié du contenu coupé de la bêta de Blur 1
  (livrées, piste de LA coupée, zone MotorMash de Brighton, anciens murs à flèches jaunes, ancienne interface jaune).
- **Deuxième essai de `lap2aid` (version corrigée, enregistrement 282 s)** : 357 sauts de position (plus de 60 m en
  0,25 s), dont **242 simultanés** (10 voitures ou plus au même instant = redémarrage, fin de course ou réordonnancement
  des voitures, à exclure). Restent ~115 réapparitions individuelles ≈ **1,3 / min / IA** (≈ 5 au 1er essai). Vitesse
  médiane avant un saut : 235 km/h (épaves de combat probables). Zone la plus touchée : autour du nœud 280 du vrai
  mainLoop (30 sauts). Écart au milieu de la route : médiane 6-7 m, p90 ~14 m. **Il manque une référence** : même
  mesure avec le `.aid` d'origine (`uk_brighton_1.aid.orig`) pour séparer les épaves normales des défauts du générateur.
  Méthode : toujours exclure les sauts simultanés.
- **Cause principale des échecs 1 et 2 : hauteurs enterrées** (2026-11-09). Le « tour » de l'auto-test prenait `y` =
  bas des volumes du vrai `.aid` (-6,2 m), alors que la chaussée de Brighton est à ~0,6 m : portes et LOGIC générées à
  -6,2 m d'épaisseur nulle, donc 7 m sous la route → tours non comptés (6 boucles au lieu de 3), réapparitions même en
  ligne droite. Vrai fichier : LOGIC à **42,6 m** (au-dessus de la route), portes autour de la route (-1,4 à 2,8),
  mainLoop -6,2 à 7,9. Map Builder met portes et LOGIC à la hauteur de la route (testé sur ses cartes).
  → L'auto-test ne doit pas servir pour un essai en jeu. **3e essai = vrai tour roulé** (le tien, 1er enregistrement,
  2 941 m, hauteur 0,4 à 4,6 m) + largeurs prises au vrai `.aid` : portes et LOGIC à 0,6-0,7 m, mainLoop -2,2 à 8,5,
  départ à 22 m du vrai, centre à 3 m du vrai en médiane (trajectoire de course, pas le milieu). Installé, à essayer.
  Les tours 2 et 3 de cet enregistrement ne faisaient que 1 638 et 1 251 m (raccourcis à travers les murs ?).
- **3e essai (tour roulé, hauteurs à la route, 262 s enregistrées)** : **11 IA sur 19 bouclent un tour toutes les
  55-65 s** (4 à 6 passages sur la ligne), le circuit fonctionne. Joueur pris dans une **boucle de téléportation**
  (renvoyé toutes les ~1 s entre deux points distants de 30 m, autour de (-415 ; 205), à côté de la porte InterTwo),
  une IA bloquée au même endroit, deux IA arrêtées 40 m après la ligne (course finie ?). Cause : le couloir LOGIC
  construit par `gen_aid.band_points` passe par `road._unloop` (dé-bouclage des bords), qui, avec un couloir 16 m plus
  large que la route, l'écrase sur **170 points sur 738** (14,4 m au lieu de 31, tourné de 35°) près des épingles.
  Correctif dans `lap2aid.build` : là où le couloir est plus étroit que demandé, il est reconstruit depuis l'axe.
  Résultat : marge LOGIC - route ≥ 16 m partout. Installé, **4e essai à faire**.
- **Tracé dessiné → `.aid`** (2026-11-09, méthode de Dubai Loop) : `physmap_x360.py` écrit maintenant, à côté de chaque
  image, `<ville>_map.npz` (points de collision, `lo`, `k`, `size` : px = (x - lo0)·k + 10, py = size - 1 - ((z -
  lo1)·k + 10)) ; `PHYSMAP_SIZE=3000` pour des cartes à dessiner (`Jeux_WII\blur2_dessin\`, 8 villes de novembre +
  Liverpool, LA City, Detroit d'août, consignes dans `LISEZMOI.txt`). `draw2lap.py` : trait vert + point rouge
  (départ) + point bleu (sens) → tour CSV (un point / 5 m, hauteur = quartile bas de la collision à 8 m) → `lap2aid`.
  Auto-test (cercle synthétique) : erreur < 3 px, départ < 10 px (1 px = 1,5 m à Hong Kong), sens correct.
  Limite : largeur unique (`--width`, 20 m par défaut), pas de recalage sur la chaussée.

## Blur2DubaiTest (Unity, trouvé par l'utilisateur, 2026-11-09)
- `Downloads\Blur2DubaiTest.zip` (220 Mo) : jeu Unity compilé le 11/09/2026, éditeur « Personal Prototype
  Inspection », produit « Blur 2 Dubai Test ». **Defender : aucune menace.** Code maison : `Assembly-CSharp.dll` +
  plugin `BrulGameInput.dll` (« Brul » = le moteur maison). Extrait dans `Jeux_WII\Blur2DubaiTest\`.
- Construit sur le prototype X360 (sa liste `Blur2Survey\sky_rotation_offsets.csv` reprend les cartes de novembre) :
  décode KSLF, `actorpack.xt`, shaders, éclairage et effets du build d'août (« Blur2Aug31LightingProfile »).
  **Conduite** (`SpawnCarAtCamera`, `Blur2ChaseCamera`, `enterDriveMode`, physique `RP_CarDynamics` via
  `Resources/Brul/VehicleSettings/car_dynamics.json`), caméras libres Blur 1 / Blur 2, traces d'IA (`aiControlled`,
  `RouteNumber`, `trackedLogicNode`, `trackedPathNode`).
- **Télémétrie de conduite** : variable d'environnement `BRUL_DRIVE_TELEMETRY=<secondes>` → lignes
  `[Brul][drive-telemetry] t=… pos=(…)` dans `%USERPROFILE%\AppData\LocalLow\Personal Prototype Inspection\Blur 2
  Dubai Test\Player.log`. Lanceur : `Jeux_WII\Blur2DubaiTest\Lancer avec enregistrement.bat` (0,25 s). But : rouler un
  tour de Dubaï → `lap2aid`. Repère des coordonnées Unity / jeu à étalonner (z inversé ? échelle ?).
- **Première conduite sur Dubaï Blur 2** (2026-11-09, utilisateur, ~9 min, 2 027 positions) : jeu fluide, map
  affichée, textures parfois absentes (« 2242 native DDS textures »), chute dans le vide en sortant de la zone.
  Commandes : F1 conduite / caméra libre, Q accélérer, A freiner, flèches, R remettre la voiture, Backspace grille de
  collision, Échap menu. **Repère : jeu = (-x, y, -z) Unity** (88 % des points à moins de 5 m de la collision X360,
  hauteur à 0,3 m près). Trajets visibles sur la carte : boucle **Dubai Island** au nord (4 tours de 3,16 à 3,25 km,
  ~60 s), deux variantes à l'est (chemin intérieur et extérieur), sortie vers le sud.
- `brul2lap.py` : `Player.log` → tour CSV (référence sur la boucle, tour = retour à moins de 15 m après 1 500 m,
  sans téléportation ; le plus court est gardé). **Premier `.aid` de Blur 2 : `Jeux_WII\blur2_aid\dubai\
  dubai_island_1.aid`** (3 163 m, 792 points, largeur 20 m fixe), avec le tour et l'image des trajets. Pas
  essayable dans Blur PC (map absente). Le tour inclut la variante prise ce tour-là.
- **Fichiers Unity de Blur2DubaiTest** (UnityPy, `ResourceManager.m_Container`) : 4 302 maillages (dont les
  collisions `physics_main_part_*` et `physics_route_N_*`), 2 467 textures, 4 074 matériaux, 29 `MeshCollider`,
  77 `TextAsset` : `Brul/RaceSpline/<ville>/RaceSpline_rN` (format **BRSP** v4 : u32 version, u32 n, n × 15 f32 =
  centre, trajectoire, vecteur latéral, bord gauche, bord droit, en axes Unity), `race_spline_sources` (les splines des
  maps Blur 1 et de Liverpool viennent des `.aid` ; **Dubaï route 4 vient d'un acteur IA de son `actorpack.xt`**),
  `<ville>.json` (bonus officiels avec type et position), `car_dynamics`, `cars`, `surface_grip`…
- **Données de course officielles de Blur 2 dans les `actorpack.xt` de novembre** (Confirmé, `x360/b2race.py`) :
  `StartPosition` (`PosActorCreate` : `WorldMatrix` Mat43 à +12, position à +48 ; `StartNumber` à +60) = **grilles de
  départ** de chaque course, dans toutes les villes (Dubaï 4 grilles, Hong Kong 84 places, Detroit 68…) ;
  `VehicleSplinelessLapIncrement` (3 à 5 par ville) ; **IA au format Blur 2** = `AIDataActor` (`WorldMatrix` +12,
  `AIData` +60 : u32 boucle fermée, +64 tableau `linkNodes` = pointeur (rot16 → début de tranche) + nombre) dont les
  nœuds `AILinkNode` (72 o : position, **normale de piste**, direction, profil, liens) sont une **tranche** du bloc
  de nœuds de l'enregistrement, **dans le repère de l'acteur** (monde = aw + p·[ax, ay, az]) ; `AIRaceLine` =
  points (pointeur de nœud, distance, largeur). IA présente seulement à **Dubaï** (2 courses, même boucle ouest de
  122 nœuds, 1 et 12 embranchements, 94-100 % des nœuds à moins de 8 m de la route), **Miami** (1 boucle de 86 nœuds,
  3,0 km) et **Ski Resort** (6 acteurs, pas de boucle fermée : course point à point, non traitée).
- `b2official.py` : `actorpack.xt` X360 → boucles IA officielles + grilles → tours CSV + `.aid` (via `lap2aid`,
  largeur fixe : profil des nœuds pas décodé) + image. Résultats dans `Jeux_WII\blur2_aid\<ville>\` (Dubaï 2,
  Miami 1). Lecteurs X360 rangés dans `x360/` (`blurxt_be`, `blurpak_be`, `b2race`).
- **Les 4 routes de Dubaï** (menu de Blur2DubaiTest, **par uKER**, « uKER 2026 ») : 01 **Business Bay** = grille du
  centre (départ 90 ; -174), 02 **Dubai Island** = grille nord tournée vers l'est (-540 ; 482), 03 **Construction**
  = grille sud-est (429 ; -1014), 04 **Marina** = grille nord tournée vers l'ouest (-435 ; 473) = la route de l'IA
  officielle. Le journal note chaque chargement (`SURVEY_TRACK_LOAD_BEGIN … Route 0N - Nom`) et active barrières et
  collisions de la route choisie. Tours roulés par l'utilisateur (2 journaux) : Business Bay 4 (~3,9 km), Dubai
  Island 7 (~3,2), Construction 7 (~3,7), Marina 12 (~3,6) → `Jeux_WII\blur2_aid\dubai\routeN_<nom>.aid` (tour le
  plus court, largeur 24 m). **Piège** : Unity ne garde que 2 journaux → le lanceur copie maintenant `Player.log` dans
  `blur2_aid\journaux\` à la fermeture.
- **Looping de Business Bay** (~182 m de haut) : franchi 2 fois sur 8 essais (vitesse restée > 300 km/h), les autres
  fois la voiture décroche en haut et retombe ; le simulateur applique une gravité vers le bas. Le « tour le plus
  court » retenu contenait une chute → `route1_business_bay.aid` **faux au looping**. Pour Blur 1 : looping
  impossible (gravité, et `.aid` décrit la route vue de dessus : la boucle s'y replie sur elle-même). Il relève du format
  IA de Blur 2 (normale de piste par nœud) et d'un moteur à gravité « collée » (BlurRebuilt + Kanzen ?).
- **Marina : tour roulé contre IA officielle** (`blur2_aid\dubai\marina_toi_vs_officiel.png`) : même circuit, même
  longueur (3 546 m contre 3 536 et 3 679 m pour les deux boucles officielles), écart médian **9 m**, 90 % sous
  19-30 m, max ~40 m (trajectoire de course qui coupe les virages, contre une ligne officielle en zigzag : nœuds
  posés tous les ~30 m). Conclusion : un tour roulé proprement suffit pour les routes sans IA officielle.
- **Collision de Dubaï au format Blur 1** (2026-11-09, `b2collision.py`, hors jeu) : les 29 `MeshCollider` de
  Blur2DubaiTest (UnityPy, matrice monde par la chaîne de `Transform`, jeu = (-x, y, -z) : **98 % des sommets à moins
  de 2 m de la collision X360**). Suffixes : `17f` chaussée (249 k triangles, 63 % au sol), `15d` murs (58 k, 71 %
  verticaux), `8017f` autre surface roulable (40 k), `physics_route_N_*` barrières de la route N (murs seuls).
  Méthode du projet J (`addramp.mesh_object` + `insert_objects`, base = `Blur_test\levels\flat_earth`) : triangles à
  moins de 60 m des tours de la route, barrières des autres routes retirées. **Marina (route 4)** : 113 102 triangles →
  444 objets, `Level.levelphysics` de 12,8 Mo ; 1er objet relu ; la voiture du tour roulé est à **0,2 m** au-dessus
  de ce sol en médiane (sauts au-delà). Pas encore essayé en jeu : il faut aussi déplacer la grille de départ de la
  map de base sur Dubaï et installer `route4_marina.aid`. Lancer `b2collision.py` **sans `-I`** (UnityPy est installé
  pour l'utilisateur).
- **Map Marina (Dubaï Blur 2) construite et installée dans Blur_test** (2026-11-09, `make_b2_map.py`, pas encore
  essayée) : `world.json` de Map Builder depuis le tour roulé (295 points / 12 m, largeur 30, tube 50, hauteur = y
  - 2,4 m, le point le plus bas), départ `start_m` 3 454 = grille officielle (-435 ; 473), **38 bonus officiels**
  (positions du `dubai.json` de Blur2DubaiTest en **axes Unity** : x et z à inverser), build Map Builder (variables
  du projet J : `NFS_NO_WALLS`, `NFS_FLOOR_Y=-5`), fichiers récupérés par `make_nfs_map.main` (ses chemins BMB /
  WORK / OUT viennent de `sys.argv` à l'import : à fixer), collision Dubaï ajoutée (107 355 triangles, 422 objets,
  décalée de 1 - 2,4 m). Visible : la route de Map Builder (tuiles) le long du tracé, pas encore le décor Dubaï.
  Sortie `blur_extracted\mods\b2_dubai_marina\files` (51 fichiers), installée dans Blur_test (52 fichiers remplacés,
  sauvegardés dans `backup_blur_test`, dont la map perso précédente du dossier `flat_earth` : Rio). Ancien
  `world.json` de Map Builder gardé en `world.json.bak`.
- **Décor visible de Dubaï dans la map Marina** (2026-11-09, `b2decor.py` + `make_b2_map.py --decor`, à essayer en
  jeu) : les 4 362 `MeshRenderer` de Blur2DubaiTest (shader `Blur2/InspectionSurface`, texture `_BaseMap` avec
  tuilage `m_Scale`/`m_Offset`), matrice monde par `b2collision.world_matrix`, jeu = (-x, y, -z). À 300 m du tour :
  **1,76 M triangles, 461 textures** (800 k à moins de 50 m : lampadaires, barrières, accessoires). Petits triangles
  lointains retirés (aire < 0,005 × distance m²) → 0,62 M. Zones de 150 m → modèles ≤ 10 000 sommets partagés et
  ≤ 16 textures, **atlas 512 x 512 de cases 128** (même taille pour tous). Tuilage perdu : UV ramenés dans [0, 1]
  et écrasés si le triangle couvre plus d'une répétition (~10 % des triangles). 228 modèles nécessaires, **119
  posés** (les plus proches du tracé) : 110 emplacements `tower_nfsKKK` (acteur au centre de zone, `NFS_DRAW` 700 m)
  + les 9 morceaux de route Map Builder (`road_21_KK.model` remplacés : sa route lumineuse disparaît sous la vraie).
  Hauteur : `make_nfs_map.HP_GROUND` = point le plus bas du tracé (2,4 m) → même décalage 1 - 2,4 m que la collision.
  Tous les modèles 541 431 o, identifiants de texture uniques (sel 0x423244xx) ; atlas relu dans un `.model`
  installé = planche (`blur_extracted\mods\b2_dubai_marina\atlas.png`). Textures bien décodées (textes lisibles) ;
  quelques textures « croix rouge » (placeholder du build X360) et icônes de bonus font partie du décor. Installé
  dans Blur_test (162 fichiers, 61 de plus sauvegardés dans `backup_blur_test`). À voir en jeu : chargement,
  fluidité, textures (atlas basse définition), trous de décor au-delà des 119 modèles.
- **Marina avec décor : Confirmé en jeu (2026-11-09, utilisateur, vidéo)** : chargement sans crash, course jouable,
  décor de Dubaï à sa place (looping, portique Start/Finish, barrières, immeubles). Défauts : éclairage absent (rendu
  plat), textures floues / étirées, grilles « croix rouge » (placeholder X360) visibles, **vitres noires** (cause
  supposée : l'alpha de `_BaseMap` des matériaux à `_EnvironmentCube` est un masque de reflet, lu comme transparence
  par Blur 1 ; corrigé dans `b2decor.extract` : alpha opaque pour ces matériaux, réinstallé, à revoir en jeu), ciel de
  Map Builder, **replacement sur les chemins secondaires** (seul le tracé principal fait partie du tube de course).
- **Marina, 2e passe (2026-11-09, à essayer en jeu)** :
  - **Objets inutiles retirés** (`b2decor.keep`) : la hiérarchie Unity range le décor sous `dubai/Authored Layout
    Content/` : `Shared Render` (3 832 rendus, décor commun) et des groupes par route (`Route N KSLF Actor Lists`,
    `Route N Render`). On garde le commun + la route jouée ; retirés : les objets des autres routes, `SpecialFx_*`,
    les 239 objets inactifs (`m_IsActive`, dont `E_Shock_pickup`, éclairs, faisceaux) et toute texture `mdl_*`
    (icônes de bonus `icon_nitro_01`…, `lightning_*`, `mine_pulse_*`). Les textures `grid_*` (couleurs unies à grille :
    looping, blocs) sont gardées : c'est le rendu du prototype lui-même.
  - **Chemins secondaires** (`make_b2_map --official ACTORPACK`) : embranchements de l'IA officielle (actorpack X360
    de novembre, extrait dans `blur_extracted\b2_x360_nov\gamedata\levels\dubai\`) qui sortent du tube (> 30 m du
    tour, ≥ 120 m de long, sans chevauchement) → `branches` Map Builder (`from_m` / `to_m` = extrémités projetées
    sur le tour) : 4 gardés (576-696, 936-1284, 1572-2051, 2879-3155 m). Ils servent aussi de tracés pour la
    collision (114 136 triangles) et le décor. Effets Map Builder : 32 morceaux de route au lieu de 9 (ceux sans
    décor reçoivent un triangle caché), et les 3 derniers `tower_nfs` (107-109) n'ont plus d'acteur visible (liste
    pleine) : 122 modèles posés.
  - **Ciel / éclairage** : préréglage passé de Mount Haruna (hérité de Rio) à Amboy (désert de jour). Le vrai ciel de
    Dubaï n'est pas un fichier séparé de Blur 1 (aucun `sky*` dans les paks, seuls des cubemaps `dontship`) : il
    vient du préréglage (LightingSettings, « Sky picture ») ou des fichiers de niveau ; à chercher. L'éclairage des
    modèles reste plat : le gabarit utilise une lumière propre unie (texture `_ipr0` = vert `glow`) ; les matériaux
    Blur 2 ont des lightmaps (`_Lightmap0Tex`, UV2) qu'on pourrait cuire dans les atlas.
  - **Transparence** (palmiers, grillages) non réglée : le shader du gabarit rend le transparent en noir, et le shader
    des plantes (`default_NB_NL_NM_NV`) rendait tout noir le 2026-10-28 (sans lumière du niveau).
- **Marina, 3e passe (2026-11-10, à essayer en jeu)** :
  - **Rendu fade (retour utilisateur, captures)** : causes = pas d'éclairage (lumière propre unie du gabarit), textures
    à 128 px et tuilage écrasé, exposition d'Amboy (blancs saturés), ni reflets ni relief, pas de « vie » (animations,
    foule, effets, sons), décor incomplet (122 modèles sur ~200).
  - **Bords du circuit (`make_b2_map --edges`)** : chaque point du tracé et des embranchements est recentré entre les
    murs de collision (colliders `_5d` / `_15d` + barrières de la route jouée, faces verticales, échantillonnées tous
    les mètres, hauteur -1..+5 m de la route, ± 2,5 m le long de la section, 30 m de portée), largeur = écart des murs
    (12-60 m), médiane glissante sur 5 points (piliers, bordures). Marina : 229/295 points calés, 18-42 m (médiane
    30) ; tube 66 m. Image de contrôle `blur2_aid\dubai\marina_bords.png`. Les deux embranchements intérieurs (est,
    ouest) n'ont pas de murs : largeur 30 m gardée. **Spline de course de Blur2DubaiTest** (`RaceSpline_r4`, en-tête
    `BRSP`, u32 version 4, u32 n à +8, données à **+12**, pas +8) : celle de Dubaï a 133 points tous les 20 m, largeurs
    13-104 m (issue de l'IA) : non utilisée, moins fiable que les murs.
  - **Lightmaps de Blur 2** (2 151 matériaux sur 4 362 rendus) : `_Lightmap0Tex` (`…lightmap_main_N-a`, 512², ombre :
    blanc éclairé, noir à l'ombre, mauve = vide) et `_Lightmap1Tex` (`…-b`, fausses couleurs : encodage non décodé),
    lues avec le 2e jeu d'UV du maillage (`m_UV1`, échelle 1 / décalage 0), `_HasDualLightmap` = 1. **Approximation
    actuelle** (`b2decor.light`) : ombre de la lightmap A (coins + centre du triangle) × terme de face (soleil fixe
    supposé), 5 niveaux de luminosité ; chaque (texture, niveau) = une case d'atlas, atlas **1 024²** (64 cases de 128) :
    198 modèles nécessaires, 122 posés, 1 051 163 o chacun. Mieux : reprendre la formule du shader d'uKER
    (`Blur2/InspectionSurface`, profil « Blur2Aug31LightingProfile ») dans `Assembly-CSharp.dll` ou le shader compilé.
  - Préréglage d'éclairage : LA River (jour) au lieu d'Amboy (surexposé).
  - Piège : des modèles restés d'une construction précédente (`road_21_31..34`, ancienne taille) ; retirés à la main
    de la sortie et de Blur_test. Les emplacements sans acteur visible reçoivent maintenant un modèle vide à la
    taille commune.
- **Départ sous la map (2026-11-10, retour utilisateur)** : l'ancien départ (`start_m` 3 454, grille officielle
  -435 ; 473, point du tracé -413 ; 444) est au-dessus d'un **trou de ~20 m dans la collision Unity elle-même**
  (aucun des 29 `MeshCollider` n'a de triangle à cet endroit ; le simulateur n'a pas d'autre collider). Le **vrai
  portique Start/Finish de Blur 2** est le rendu `draws_d0076` (texture `tex_1161_s0_startfin_diff`), x -650..-644,
  z 495..524, y 17..22 : ~210 m après la grille officielle dans le sens de course (vers l'ouest). Départ déplacé là
  (`--grid -647 509.5` → `start_m` 131) ; sol continu sur 108 m derrière, sur toute la largeur. À vérifier en jeu.
- **Marina, 4e passe (2026-11-10, à essayer en jeu)** :
  - Retour en jeu de la 3e passe : rendu « étrangement moche ». Cause principale supposée : l'éclairage approché
    donnait **une teinte par triangle** → grandes taches claires / sombres sur sol et murs. **Retiré**
    (`b2decor.LEVELS = (1.0,)`), atlas 1 024 gardés (plus de textures par modèle).
  - **Bords par conduite le long des murs** (`make_b2_map --drive PLAYER_LOG…`, `drive_edges`) : l'utilisateur a roulé
    Marina dans Blur2DubaiTest collé au mur gauche puis droit, chemins secondaires compris (2 journaux, 6 199 positions
    dont ~5 300 au sol ; beaucoup de chutes dans le vide = trous de la collision Unity). Chaque position est rattachée
    au tracé le plus proche (principal ou embranchement) ; à chaque point, positions extrêmes à gauche / droite à
    ± 4 m le long de la section, + 1,5 m → centre et largeur (médiane sur 5 points) ; côté jamais longé = calage sur
    les murs (`--edges`). Résultat : principal 15-60 m (médiane 37), embranchements 12-52 m. Image
    `blur2_aid\dubai\marina_bords_conduite.png`. Piège : le journal mêle 4 lignes par mesure (forces, suspension,
    moteur) ; seule la ligne `pos=` compte (`brul2lap.RX`).
  - Collision : rayon 60 → **150 m** autour des tracés (144 491 triangles).
  - Restes : si le nombre d'emplacements de route baisse, d'anciens `road_21_KK` restent dans Blur_test (cette fois
    `road_21_29`/`30`, originaux remis depuis `backup_blur_test`).
- **Éditeur des tracés Blur 2 (2026-11-10, `b2track.py` + `web/b2track.html`, `Jeux_WII\Tracés Blur 2.bat`)** : vue de
  dessus dans le navigateur (http://127.0.0.1:8767 ; 8765 = NFS Studio, 8766 = Reverse Studio) pour corriger à la
  main la route principale et les chemins secondaires. Affiche les murs de collision (gris, `wall_points`, 1 point
  par m²), la conduite (vert, journaux `Player_2026-11-10_0*.log`) et les tracés avec leurs bords. Glisser un point,
  Maj+molette ou champ « Largeur » (un point ou tout le tracé), double-clic = point ajouté (h et w interpolés),
  Suppr = point retiré, carrés jaunes = `from_m` / `to_m` des embranchements (glisser, accrochés au point de route
  le plus proche), « Nouvel embranchement » (2 clics sur la route, 6 points à déplacer), Ctrl+Z.
  Enregistrer → `blur2_aid\dubai\marina_trace.json` (`{points, branches}`, champs du world.json ; ancien → `.bak`).
  Au premier lancement, le tracé vient du world.json de Map Builder (= dernière construction).
  **`make_b2_map.py ... --track marina_trace.json`** remplace route et embranchements (à la place de `--edges` /
  `--drive`, inutiles avec), recalcule `start_m` depuis `--grid` (Marina : `--grid -647 509.5`), réécrit les
  `branch_NN.csv` (collision, décor) depuis les embranchements édités et l'image de contrôle `bords_trace.png`.
  Vérifié hors jeu : une modification faite dans l'éditeur se retrouve dans `bords_trace.png` ; map pas reconstruite.
  - **Éditeur complet (2026-11-10, 2e version)** : un seul lanceur, liste des maps en haut à gauche : les 4 routes
    de Dubaï (murs = collision Unity de la route) et les autres villes Blur 2 (fond = collision X360
    `blur2_dessin\<mois>\<ville>_map.npz` ; Miami part de sa boucle IA officielle, les autres d'un tracé vide :
    Ctrl+clic pose les points). Tracés : `blur2_aid\dubai\marina_trace.json`, `dubai_routeN_trace.json`,
    `blur2_aid\<ville>\<ville>[_aout]_trace.json`.
    **Conduite** : chaque journal de `blur2_aid\journaux` (+ le `Player.log` en cours s'il n'est pas encore copié) est
    découpé par route grâce aux lignes `SURVEY_TRACK_LOAD_BEGIN … Route 0N` ; une case par journal ; « en direct »
    relit toutes les 3 s pendant qu'on roule dans Blur2DubaiTest. Positions arrêtées ou dans le vide retirées.
    **Construire** (Dubaï seulement) : enregistre, lance `make_b2_map --decor --track` (sortie
    `blur_extracted\mods\b2_dubai_<route>`), barre de progression et journal en direct ; à la fin, fenêtre avec
    `bords_trace.png` et « Installer dans Blur_test » (refusé si Blur est ouvert). Installation : les originaux
    remplacés sont sauvegardés une seule fois dans `b2_dubai_marina\backup_blur_test` (commun aux 4 routes) et les
    fichiers sauvegardés qui ne font plus partie de la map sont remis (ex. anciens `road_21_KK`). Les 4 routes
    partagent l'emplacement `flat_earth` : en installer une remplace la précédente. Un seul éditeur à la fois
    (2e lancement sur le port 8767 refusé : sous Windows il partageait le port en silence).
    **Vue 3D** (three.js, CDN) : rubans des tracés à leur hauteur réelle (h + y le plus bas du tour), murs et conduite
    en points ; sert à vérifier les embranchements qui se croisent.
    **Piège** : construire demande ~1-2 Go libres sur C: (Map Builder réécrit `root_track.pak`, 550 Mo). Disque plein
    → `MemoryError` puis `No space left on device` dans `pak.add_aliases` (2026-11-10, 0,25 Go libres).
  - **Surfaces praticables, étape 1 (2026-11-10)** : couche « surfaces praticables » de l'éditeur, indépendante des
    trajectoires IA, de la collision, du `.aid` et du respawn (rien n'est exporté à cette étape). Polygones libres,
    sans limite de sommets, enregistrés dans le même fichier de tracé sous `areas` :
    `[{id: "zone_N", name, type, exportable, pts: [{x, y, z}]}]` (types : route, embranchement, raccourci, pont,
    tunnel, rampe, looping, mur ; looping et mur forcés non exportables : moteur Blur 1 incapable). `y` d'un nouveau
    sommet = hauteur réelle du point de trajectoire le plus proche (sinon 0), à ajuster en 3D plus tard. Outils :
    nouvelle surface (un clic par sommet, Entrée / clic sur le 1er sommet = fermer), glisser, double-clic sur un bord =
    insérer, Ctrl+clic = après le sommet choisi, Suppr, Ctrl+Z, simplification Ramer-Douglas-Peucker à tolérance en m
    (contour fermé coupé au sommet 0 et au plus éloigné). Contours affichés aussi dans la vue 3D.
    Compatibilité : `make_b2_map --track` ignore `areas` (vérifié : rien dans world.json) ; anciens fichiers sans
    `areas` lus tels quels. Le serveur valide chaque surface (id, nom, type, exportable, ≥ 3 sommets x y z) et écrit
    le tracé de façon atomique (`.tmp` puis renommage, `.bak` gardé).
    Performances : murs + conduite (~27 000 points) dessinés une fois dans une image cache tant que la vue ne change
    pas : 1 ms par image pendant qu'on glisse un sommet (37 ms avant) ; 400 sommets ≈ 2 ms.
- **Formule d'éclairage de Blur2DubaiTest (2026-11-10, Confirmé par désassemblage)** : shader `Blur2/InspectionSurface`
  (UnityPy : `compressedBlob` LZ4 → 4 programmes DXBC, désassemblés avec `D3DDisassemble` de `d3dcompiler_47.dll` ;
  noms des registres dans `m_ParsedForm.m_SubShaders[0].m_Passes[0].progFragment.m_CommonParameters`, typetree :
  `m_TextureParams[].m_Binding.m_Slot`, `m_ConstantBuffers[].m_VectorParams[].m_OffsetInConstantBuffer`). Textures :
  t2 `_BaseMap`, t3 `_NormalTex`, t4 `_MaterialTex`, t5 `_EnvironmentCube`, t6 `_LightmapTex`, t7 `_Lightmap0Tex`,
  t8 `_Lightmap1Tex`, t9 `_DetailTex`… ; lightmaps lues sur l'UV1 du maillage, transmise telle quelle par le vertex
  shader. Branches du pixel shader, dans l'ordre : `_PrelitColor` → base × couleur de sommet² ; `_HasLightmap` →
  base × (L.rgb × L.a)² ; **`_HasDualLightmap`** → base × ((A.rgb × B.z)² × lerp(`_BakedColour`,
  `_Blur2EnvBakedColour`, `_Blur2EnvBlend`) + saturate(N·L) × B.y² × `_MainLightColor`) ; sinon base ×
  (1,25 × N·L + 0,32) (+ harmoniques sphériques `_SHNodeR/G/B` si `_HasSHNode`). Mesures sur les pages de Dubaï :
  B.y ≈ 0 sur les texels utilisés (le soleil ne compte presque pas, tout est dans l'indirect), (A × B.z)² médiane
  0,25 → l'exposition automatique d'Unity (`Blur2SceneExposure`) remonte l'image ; texels mauves (220, 180, 255) =
  vides. C# (`Assembly-CSharp.dll`) : exposition, brouillard, rotation du ciel (`sky_rotation_offsets.csv`), pas de
  décodage de lightmap.
- **`b2bake.py` (prototype, 2026-11-10)** : cuisson « comme le shader » dans l'espace des lightmaps (l'UV1 d'une
  page = dépliage sans recouvrement de ses maillages) : pour chaque texel, triangle couvrant → base avec son vrai
  tuilage (sRGB → linéaire) × (A × B.z)² × exposition 4, ré-encodé en sRGB. Dubaï près de Marina : 1,65 M triangles
  à 300 m, **479 pages**, 40 % des triangles sans lightmap (route, sols à mélange…). Limite : la base n'a que la
  définition de la page (512-1 024 texels pour beaucoup de surfaces) → éclairage juste mais textures plus floues ;
  et 479 pages contre ~120 modèles possibles.
- **Marina en mode mixte (2026-11-10, à essayer en jeu)** : `make_b2_map --decor` utilise `b2bake` : faces non
  horizontales (|n.y| ≤ 0,8 : façades, murs, objets) ayant une page de lightmap → **cuites** dans leur page
  (1 024², UV = UV1 du maillage, texels vides comblés par le plus proche cuit : pas de joints noirs) ; sols, route et
  triangles sans lightmap → atlas nets à tuilage (`b2decor.jobs`, sans éclairage). Moitié des emplacements chacun :
  61 modèles cuits (61 pages, les plus proches) + 61 atlas, 1 044 599 o chacun. La page cuite « a l'air corrompue »
  vue à plat : c'est un dépliage (des centaines de petits morceaux), normal.
- **Build Blur 2 du 4 novembre 2010 contre celui du 10 (2026-11-10, comparaison hors jeu)** : `Downloads\Blur 2
  (Nov 4, 2010 prototype).rar` (3,8 Go, 837 fichiers, dossier interne « !Blur 2 (Nov 04, 2010) [Unreleased] » :
  daté du **4** novembre, donc antérieur au build du 10 déjà utilisé, sur lequel Blur2DubaiTest est construit).
  Extraits à part : `blur_extracted\b2_x360_nov04\` (Dubaï, paks, audio) ; ceux du 10 dans `b2_x360_nov\full\`.
  - **Fichiers de Dubaï** (4 nov → 10 nov) : `level.level` 9,6 → 25,6 Ko, `levelanim` 60 o → 11,7 Ko,
    `levelphysics` 12,9 → 13,7 Mo, **`levelrender` 3,6 → 10,7 Mo**, `levelstream` 96,7 → 132,2 Mo. Paks :
    `root.pak` 2 700 entrées toutes présentes le 10 (2 415 identiques, aucune propre à Dubaï), `gamedata.pak` :
    seul `levels\dubai\actorpack.xt` est propre à Dubaï (160 → 175 Ko).
  - **Rendu** : le 10 contient le système de lightmaps doubles (`g_tLightmap0/1`, pages `lightmap_*-a/-b`,
    shaders `blend3_lm`, `blend3b_lm`), le cubemap `cubemaps/dubai_envdefault.dds`, des textures nommées
    (`glass01_diff`…) ; le 4 n'a ni lightmap ni cubemap, des shaders par défaut (`defaultnewbs`,
    `defaultnewe_sh.fx`) et référence `missing_texture.bmp`.
  - **Acteurs (actorpack)** : le 10 a l'IA la plus complète (379 nœuds contre 342, 410 points de trajectoire contre
    286, boucle de la course 30 fermée à 122 nœuds contre 105, 12 embranchements contre 11, 21 lignes de course
    contre 14) ; le 4 a **135 emplacements de bonus** (contre 100) et des métadonnées d'IA retirées ensuite :
    `AIMetaDataSpan` (9), **`AIWallrideMetaData`** (1 : passage sur mur / looping ?), `AITunnelMetaData` (1).
  - **Audio** (dossier absent du build du 10) : 195 banques `.baf` + 371 `.dat`, 320 Mo ; 193 portent le nom d'une
    banque de Blur 1 PC (tailles différentes : format X360) ; aucune propre à Dubaï (ambiances des villes de Blur 1,
    moteurs, destructions, interface, voix).
  - **Conclusion** : meilleure base pour Marina = le build du **10 novembre**, déjà accessible décodé via
    Blur2DubaiTest (géométrie, 2 242 textures, lightmaps, collision, splines). Le 4 novembre n'apporte que des
    compléments : bonus en plus et métadonnées d'IA (wallride, tunnel), à lire avec `x360/b2race.py`.
- **Compléments du build du 4 novembre récupérés (2026-11-10, `b2nov04.py`, hors jeu)** → `blur2_aid\dubai\` :
  `dubai_bonus_nov04.json`, `dubai_ia_meta_nov04.json`, image `dubai_nov04_complements.png`.
  - `PickupPosition` (92 o, nom « Power-Up ») : matrice monde à +12, **position à +48** (axes jeu, comme
    `StartPosition`). 135 bonus le 4, 100 le 10 ; 52 identiques à 2 m près ; les **83 propres au 4 sont tous à l'est,
    hors de Marina** (ancien tracé d'une autre route) : rien à ajouter à Marina.
  - `AIMetaDataSpan` (16 o) : f32 t0, f32 t1, u32 nœud A, u32 nœud B (16 bits bas = indice dans le bloc
    `AILinkNode` de l'enregistrement) = la portion t0..t1 du lien A → B. `AIWallrideMetaData` / `AITunnelMetaData`
    (12 o) : u32 `0x000B00SS` (SS = 1er segment), u32 nombre de segments, u32 drapeaux (16 / 1) — lecture
    Probable (2 enregistrements). Sur la course 27 (boucle de Marina) : **wallride** = segments 0-3, nœuds 38 → 41
    (x -1 088..-1 117, z -305..-415, y 12, ~115 m, côté ouest) ; **tunnel** = segments 4-8, nœuds 41 → 50
    (jusqu'à x -1 168..-1 199, z -415..-685, y 12 → 61-64 : partie surélevée du virage sud-ouest). Absents du build du 10.
- **Fusion 10 nov (référence) + 4 nov (2026-11-10, `b2nov04.fusion` → `blur2_aid\dubai\dubai_fusion_nov10_nov04.json`)** :
  - **Récupéré** : 135 bonus du 4 (`dubai_bonus_nov04.json`), segments wallride / tunnel (`dubai_ia_meta_nov04.json`).
  - **Bonus, rien fusionné** : `PickupPosition` en deux groupes d'enregistrements : groupe 9 (52) identique dans les
    deux builds ; groupe **19 du 4 (83) = ancienne version du groupe 20 du 10 (48)**, même route (à l'est, ≥ 57 m de
    Marina). Les « 35 de plus » ne sont pas des ajouts mais la différence entre deux versions du même groupe :
    les fusionner doublerait cette route avec son ancien placement. Aucun conflit de position (rien à < 10 m d'un bonus
    du 10), mais écartés ; gardés à part (`not_merged_nov04`). Les **100 bonus du 10 sont préservés** et sont
    exactement ceux de Unity (`dubai.json`, 100/100 à < 2 m) déjà utilisés par la map.
  - **Métadonnées d'IA, fusionnables** : les nœuds 38-50 de la course 27 sont identiques dans les deux builds (mêmes
    indices, mêmes positions) → les segments s'appliquent tels quels à l'IA du 10 (`compatible_nov10: true`).
    Emplacement : virage sud-ouest de Marina, la partie haute du tour (tour roulé à 62-66 m aux nœuds 46-48, max 77 m
    à -1 202 ; -635). **Wallride** = approche au sol (nœuds 38-41, y 12) ; **tunnel** = la montée et la partie
    haute (nœuds 41-50, y 12 → 62). Ce n'est pas le looping de Business Bay (route 1).
  - **À tester** : l'effet réel de ces métadonnées dans le jeu (Blur 1 n'a pas de type équivalent connu ; pour un
    `.aid` Blur 1 ce serait au mieux une zone de vitesse / largeur) ; la lecture des champs (1er segment, nombre,
    drapeaux 16 / 1) repose sur deux enregistrements. Rien n'est appliqué à la map ni à Blur_test.
- **Audit du rendu Blur 2 et prototype (2026-11-10, hors jeu, rien installé ; `b2proto.py`, images
  `blur2_aid\dubai\proto\`)** :
  - **Ressources Unity (build du 10 nov)** : diffuses DXT1 (434) / DXT5 (101) / quelques RGBA, **sRGB** ;
    **lightmaps DXT1 linéaires** (1 554 : pas de gamma) ; `_ipr` = `_MaterialTex` DXT1 sRGB (184 textures,
    1 796 matériaux) ; 43 cartes de normales ; 2 cubemaps (`tex_lr6_dubai_envdefault` 256², DXT1, 6 faces + 9 mips en
    flux dans `sharedassets1.assets.resS`, 6 × 43 704 o : une prise de vue sombre de Dubaï). Matériaux : `_BaseMap`
    4 042, lightmap double 2 140, `_AlphaTest` 1 866, `_MaterialTex` 1 796, `_EnvironmentCube` 1 035,
    `_NormalTex` 689, `_Blend3` 20, couches / détail / saleté / émissif < 35. Maillages : pos, normale, tangente,
    UV0, UV1 (lightmap) (+ canal 10) pour 2 118 ; sans UV1 pour 1 992.
  - **Shader (suite)** : reflet si `_HasMaterial` et `_HasEnvironment` : M = `_MaterialTex`(UV0) ; R = masque, G =
    brillance (spéculaire `exp(13·G)`, flou du cubemap `lod 7·(1-G)`), B = base de Fresnel ; quantité =
    R × (B + (1-B) × saturate(N·V+1)² × saturate(1,4·G+0,3)) ; couleur += quantité × (cube(réfléchi)² × 8 − couleur
    + spéculaire soleil × B.y²). Découpe alpha seulement si `_AlphaTest` (seuil `_Cutoff`). Normales : carte t3
    dans la branche principale et pour drapeaux / eau. `_Blend3` : 3 albédos mélangés par `_BlendMapTex` (20 mat.).
  - **Shaders d'objets de Blur 1** (1 040 modèles lus) : nom = `default_` + options **retirées** : **B** relief,
    **L** lightmap (lecture corrigée le 2026-11-16, voir « Shaders d'objets de Blur 1 lus dans le code source »),
    **M** carte matériau `ipr0`, **V** couleur de sommet. `default_NB_NL_NV` (669, notre
    gabarit : sans éclairage → rendu plat), `default_NB_NL_NM_NV` (409, plantes), `default_NB_NV` (14, éclairé),
    `default_NL_NV` (2, relief), **`default_NB_NL` (3, couleur de sommet)**, + néon, flare, eau, flaque, `MeshEffect`.
    Les `_ipr0` (657 modèles) sont la même famille que les `_MaterialTex` de Blur 2 (même moteur Bizarre).
  - **Prototype** (zone de la grande tour vitrée du virage sud-ouest, 85 837 triangles, 219 textures, rendu
    logiciel, même caméra) : **REF** = formule Blur 2 au pixel ; **A** textures seules (gabarit actuel) : plat, trop
    clair ; **B** + éclairage de scène Blur 1 : volume par orientation, sans ombres ni occlusion ; **C** textures
    d'origine nettes + lightmap Blur 2 **échantillonnée aux sommets** (voie couleur de sommet) : **quasi identique à
    REF**, vitres un peu trop claires ; **D** = C + reflet cubemap : **≈ REF**. Sommets tombant dans la marge mauve
    de la lightmap : remplacés par la moyenne des autres sommets du triangle.
  - **Conclusion** : meilleure voie = textures d'origine (tuilage, netteté) + éclairage Blur 2 en **couleurs de
    sommet** (shader `default_NB_NL`) + reflets via la carte matériau si le shader de Blur 1 les gère (à vérifier).
    À faire : décoder le format de sommet d'un modèle `default_NB_NL` (avec couleur) et l'écrire dans
    `blurmodel_write` ; vérifier en jeu que la couleur de sommet module bien la texture.
- **Flux de sommets et couleurs de sommet de Blur 1 (2026-11-10, `blurmesh.py`, `test_blurmesh.py`)** :
  - **Plusieurs flux** : un flux de sommets **par déclaration de vertex distincte** (1 436 modèles à 1 flux, 228 à
    2, voitures 8 à 12) ; chaque flux porte sa propre déclaration et son stride ; un mesh choisit son flux par sa
    déclaration et son début par `vOffset` (octets). Flux d'indices u16 : 1 à 2 par modèle.
  - **En-tête d'un flux** : `02 RA01` `RA` stride `RA` n × (`RA` type ? canal sous-canal) `RA` n × u16 (offsets
    des éléments) count `RA` longueur (= count × stride) `u32 16`, puis **remplissage de 0 à 19 octets nuls**
    (alignement) **avant** les données : les données finissent juste avant le marqueur suivant (`02 RA01`, ou `RA`
    pour le dernier flux), comme dans l'add-on. Lire les données juste après l'en-tête est faux (décalage).
  - **Types d'élément** : 6 float3, **7 = 16 octets** (float4, déduit du stride sur 3 modèles), 8 half2, 9 half4,
    0xA 4 octets, 0xB 4 octets (canal 3 normale, **canal 9 couleur**, canal 5 données).
  - **Couleur** (0xB/9, toujours le dernier élément) : 4 octets **R, G, B, A**, 8 bits par canal, sans compression.
    Preuves : (1) **normales** (même type 0xB) : octets 0,1,2 = x,y,z sur **60 modèles sur 60** (accord médian
    avec les normales des triangles 0,83 contre 0,55 en z,y,x) → pas d'inversion D3DCOLOR (BGRA) ; (2)
    `perks/shuntball1` (Shunt, rouge en jeu) : `ff 3a 3a ff` sur 118 sommets = rouge en RGBA (bleu en BGRA) ;
    (3) octet 3 = **alpha** : fondus `ffffff00..ffffffff` dans ~40 modèles d'effets (nitro, shunt, mines).
    **Espace** (sRGB ou linéaire) : **non déterminé** (`shaders-speed.pak` est en version 1, non lisible par
    `blurpak`) ; à trancher par essai en jeu (dégradé de gris).
  - **Qui en a** : 443 modèles / 1 763 (1 238 flux) ; teintées surtout voitures (valeurs de masque, pas des
    couleurs visibles) et effets ; décor : `directionsigna` (`default_NB_NL`, 215 sommets, stride 24, tout blanc),
    `bargehit1`. Strides avec couleur : 16 à 36.
  - **Lecture** : 1 759 / 1 763 modèles (les 4 autres n'ont aucun flux de sommets) ; mêmes offsets que l'add-on
    sur 10 modèles sur 10 ; index de faces < nombre de sommets partout. L'add-on, lui, échoue sur l'en-tête
    « `Model` » (8 octets au lieu de « `  CPModel` », 12) et sur certaines sections (directionsigna, n01, lampadaires).
  - **Écriture** : `set_colours` ne remplace que les 4 octets de couleur demandés (vérifié octet par octet),
    refuse index hors flux et valeurs hors 0..255 ; ajouter une couleur à un flux qui n'en a pas (stride 20 → 24)
    n'est pas fait dans `blurmesh` : voir `blurmodel_write.add_colour` ci-dessous.
  - **Ajout d'une couleur (2026-11-11, `blurmodel_write.add_colour`)** : gabarit `sign_wetfloor` (stride 20,
    `default_NB_NL_NV`) → stride 24 + shader **`default_NB_NL`** (mêmes paramètres de matériau `g_tAlbedo`,
    `g_tMaterial` que `directionsigna`, seul modèle de décor `default_NB_NL`). À changer, et rien d'autre :
    (1) les **2 noms de shader** (chaîne précédée de sa longueur u32 : section matériaux + section des paramètres) ;
    (2) la **définition de vertex** de l'en-tête (`RA` u32 n puis n × 21 o : `RA` u16 préfixe, u16 offset, u32 type,
    u32 0, u32 canal, u8 sous-canal) : n 3 → 4, + `0 / 20 / 0B / 0 / 9 / 0` ; (3) l'**en-tête du flux** : stride
    24, n 3 → 4, + élément `RA 0B 0 9 0`, liste d'offsets u16 `0 12 16` → `0 12 16 20` ; (4) les données (4 o par
    sommet ajoutés). Les longueurs de section sont recalculées (`_assemble`). Contrôles : géométrie, faces et tout
    ce qui suit identiques, relu par `blurmesh` **et** par l'add-on ; `build(..., colours=)` écrit une couleur par
    sommet ; sans couleur, `build` donne exactement les mêmes octets qu'avant (test contre la version du dépôt).
  - **Essai en jeu préparé (2026-11-11, `vcolor_scene.py`, `vcolor_expect.py`)** dans une copie à part,
    `Jeux_WII\Blur_vcolor` (copie de Blur_test, 9,1 Go ; sauvegarde de ses 148 modèles d'emplacement dans
    `blur2_aid/vcolor/backup_blur_vcolor_flat_earth`) : 2 panneaux de 18 × 9 m en travers de la route, 40 m
    devant et 40 m derrière le départ de Marina, faces doubles, dans `nfs_101` (les 147 autres emplacements vidés,
    tous les modèles à 28 220 octets). Rangées : **G** dégradé continu de couleur 0 → 255 (texture blanche) ;
    **V** couleur 0, 32 … 255 (texture blanche) ; **T** texture 0 … 255 (couleur blanche) ; **C** contrôles
    (références blanche et noire, 128 × 128, rouge × vert, blanc × rouge, rouge × blanc, texture 128, couleur 128,
    64 × 64). Texture 256 × 16 en bandes verticales (le sens de v ne compte pas), texel constant par bande.
    Lecture : **V = T** → couleur et texture dans le même espace ; **V plus clair** (128 → 188) → couleur
    linéaire avec texture sRGB ; rouge × vert **noir** → multiplication, **jaune** → addition. Image attendue :
    `blur2_aid/vcolor/vcolor_attendu.png`. Résultat en jeu : **crash au chargement**, voir ci-dessous.
- **Crash de Blur_vcolor au chargement de flat_earth (2026-11-11, Confirmé par le vidage)** : WER (minidump par
  défaut, `%LOCALAPPDATA%\CrashDumps\Blur.exe.17100.dmp`) ; analyse hors jeu par **`crashdump.py`** (exception,
  registres, code désassemblé, pile reconstruite avec le code de `Blur.exe`). `0xC0000005` lecture de 0 en
  `Blur.exe+0x2E380E` (`mov esi, [edi]`, edi = 0) : lecteur d'objet précédé d'un octet de type ; type 0 → pointeur
  nul. Pile : `0x884F00` (fichier modèle : `Model`/`Header`/`MdlDat`/`Coll`/`Render`) → `0xD5CD30` (section
  `Render`/`Scene`) → `0x72E290` → `0x72E180` → `0x6EB940` → `0x6D3EB0` → `0x6EA2A0` → `0x6E6870` → `0x6E5F10` →
  `0x6E37D0`. L'objet flux sur la pile porte « Scene » et la longueur **26 425** = section Scene de **nos** modèles
  (la roue `dodge_viperacr_stock` dont le nom traîne sur la pile : 456 624). Curseur = fichier `0x5465` : l'octet
  de type lu est le dernier de `RA 00 00` dans l'en-tête du flux de faces, **16 octets** après son début (`0x5454`).
  **Cause** : **remplissage avant les données du flux de sommets = 0** dans nos 148 modèles ; dans les **1 584
  modèles d'origine** il vaut toujours **5 à 20** (faces : 5 à 19, impairs), avec données alignées sur 16 par
  rapport au début de la section `Scene`. Le moteur saute donc au moins 5 octets puis aligne : avec 0 il tombe 16
  octets trop loin. Origine : `blurmodel_write._assemble` aligne « pos % 16 == 12 » sans minimum ; le gabarit
  donnait 8 (stride 20), l'en-tête agrandi par `add_colour` donne 0. Ni le format couleur ni le remplacement des
  emplacements ne sont en cause d'après le vidage. Le crash de Rio (0x6DB2EB) n'a pas cette cause (416 modèles,
  remplissages valides).
  **Correctif (2026-11-11)** : `blurmodel_write.stream_pad` = 5 + (−(position relative à Scene + 5)) mod 16
  (règle **empirique** : vérifiée sur les 2 590 flux de sommets et tous les flux de faces d'origine, pas lue dans
  le code du moteur), utilisée par `_assemble` pour sommets et faces. Panneau : seule différence = 16 octets nuls
  avant les sommets + longueurs de `Model`, `Render` ×2, `Scene` (+16) ; géométrie, indices, couleurs identiques.
  L'ancien `_assemble` donnait aussi un remplissage < 5 **sans couleur** pour certains nombres de sommets (3 avec
  27 sommets sur le cube) : nos cartes précédentes avaient toutes 8 à 19 (vérifié : Dubaï HP, Rio, Marina).
  Réinstallé dans Blur_vcolor (148 modèles de 28 236 o, remplissages 16 / 15) ; état « remplissage 0 » sauvegardé
  dans `blur2_aid/vcolor/backup_blur_vcolor_pad0_2026-11-11`. Essai en jeu : voir ci-dessous.
- **Essai en jeu du panneau (2026-11-11, Confirmé : charge et s'affiche)** : captures
  `blur2_aid/vcolor/capture_panneau_{avant,arriere}.webp`, mesures (médianes, les 2 panneaux concordent à ±10) :
  rangée T (texture 0…255, couleur blanche) : 127, 137, 179, 219, 252, puis saturé ; rangée V (texture blanche,
  couleur 0…255) : 222, 230, 245, puis saturé ; contrôles : blanc 254, **noir (couleur 0) 225**, 128×128 194,
  **rouge × vert (227, 137, 129)**, blanc × rouge (254, 231, 224) rosé, rouge × blanc (254, 166, 159), texture 128
  251, couleur 128 254, 64×64 192. Ciel à côté ≈ (224, 223, 205).
  **Conclusions** : (1) `default_NB_NL` + couleur de sommet (stride 24) **chargent et s'affichent** ; (2) la
  couleur est **lue et agit** (dégradé et bandes V monotones) et dans l'ordre **R,G,B** (couleur rouge → vert et
  bleu baissent, R intact : en BGRA ce serait l'inverse) ; (3) elle **ne multiplie pas tout le résultat** : couleur
  0 ne donne pas du noir (225 au lieu de ~127 pour une texture noire), rouge × vert n'est ni noir (produit) ni jaune
  (somme) ; son poids est faible devant celui de la texture. (4) Image **surexposée** (texture 128 déjà à 252) et
  plancher ≈ 127 même pour une texture noire (brume du niveau ou terme indépendant de la texture) : **sRGB ou
  linéaire non déterminable** avec ce réglage.
  **Hypothèses non vérifiées** : la couleur ne module qu'une partie de l'éclairage (le vert de la carte matériau
  `ipr0`, réglé à 110 comme le décor Marina, n'en dépendrait pas) ; le plancher vient de la brume. Ajustement
  grossier `sortie ≈ 127 + K·texture·(A + B·couleur)` : K·A ≈ 95, K·B ≈ 113 → la couleur ne pèse qu'environ la
  moitié du terme éclairé. La surexposition (glow 110) explique aussi en partie l'aspect délavé du décor Marina.
- **2e essai préparé (2026-11-11, `vcolor_scene.py`, contrôle `vcolor_check.py`)** : panneau de référence à 40 m
  inchangé (octet pour octet) + **3 copies du même panneau à 15 m**, échelle 0,45 (8,1 m de large), côte à côte,
  ne différant que par la **lumière du matériau** (vert de la texture `ipr0`) : de gauche à droite vu du départ
  `road_21_00` = **0**, `nfs_048` = **30**, `nfs_035` = **110**. Mêmes bandes et couleurs. 148 modèles de
  28 236 o vérifiés (remplissages 16 / 15, alignés sur Scene, sections, relus par les 2 lecteurs, couleurs, vert du
  matériau) ; état du 1er essai sauvegardé dans `blur2_aid/vcolor/backup_blur_vcolor_test1_2026-11-11`.
  Lecture attendue : **produit** (couleur × tout l'éclairage) → V(c)/V(255) identique dans les 3 groupes, noir à
  couleur 0 partout ; **somme** → écart V − T constant, rouge × vert jaunâtre ; **lumière du matériau
  indépendante** (couleur ne module que le reste) → contraste de la rangée V d'autant plus fort que la lumière du
  matériau est faible (couleur 0 ≈ noir à 0, ≈ 225 à 110 comme au 1er essai). Résultat ci-dessous.
- **2e essai en jeu (2026-11-11)** : captures `blur2_aid/vcolor/capture_essai2_{3,4,5}.webp` (3 : face aux 3
  panneaux à 15 m ; 4 : de dos ; 5 : référence à 40 m, très voilée), mesures `blur2_aid/vcolor/mesures_essai2.txt`.
  | lumière du matériau | V : couleur 0, 32, 64, 96, 128 (texture blanche) | T : texture idem (couleur blanche) | rouge × vert |
  | 0   | 64, 118, 185, 224, 245 | ~100, 126, 180, 218, 246 | (133, 125, 96) **sombre** |
  | 30  | 115, 129, 182, 237, 253 | 126, 126, 167, 214, 252 | (252, 121, 106) **rouge** |
  | 110 | 233, 229, 240, 248, 248 | 186, 176, 189, 218, 245 | (224, 145, 120) rouge |
  **Conclusions (Probable)** : (1) **sans lumière du matériau, la couleur de sommet multiplie la texture** : rouge
  × vert sombre (niveau du plancher de brume), blanc × rouge → (242, 151, 114) ; (2) **la lumière du matériau
  (vert de `ipr0`) s'ajoute par-dessus sans passer par la couleur** : dès 30, rouge × vert redevient rouge et la
  couleur 0 remonte à 115 ; à 110 la couleur n'a presque plus d'effet (1er essai). Modèle : `sortie ≈ brume +
  texture × (couleur × E + lumière du matériau)`. (3) **Couleur et texture répondent de la même façon** (V ≈ T à
  ±10 pour 32…128 avec lumière 0) : la couleur est interprétée dans le **même espace que la texture**, sans
  conversion propre ; savoir si toute la chaîne est sRGB ou linéaire reste **non tranché** (brume, saturation).
  (4) **Gain ≈ 2** : couleur 128 sur texture blanche est déjà au blanc (245) → plage utile de la couleur 0…128.
  **Conséquence pour l'éclairage Blur 2** : modèles avec **lumière du matériau 0** et couleur = éclairage × 128
  (1,0 → 128, surexposition possible jusqu'à 255 = ×2). **Limites** : brume additive (~60…100) et voile qui
  varie selon la hauteur dans l'image (« noir » de la rangée C à 114 contre 64 en rangée V, même combinaison),
  compression webp, plancher non nul ; éclairage de scène E propre au niveau Map Builder.
- **Preuve de concept lightmap Blur 2 → couleurs de sommet (2026-11-11, `b2vcolor_poc.py`, rapport
  `blur2_aid/vcolor/poc/poc_rapport.json`, image `poc_planche.png`)** :
  - **Pièce** : dans Blur 2 la tour n'est pas un objet : la boîte de la tour (65 × 55 × 110 m) recoupe **54 lots
    de rendu** (`draws_*`, un par matériau, chacun sa page de lightmap, 40 364 triangles). Retenu : **`draws_d0154`**
    (path 12991), seul lot entièrement dans la tour : nervures verticales de la façade (`whitepanel_square`),
    7 458 sommets, 8 530 triangles, 1 matériau, `_HasDualLightmap`, lightmaps `tex_1490` page 645 A/B, UV1 par
    sommet dans [0,001 ; 0,999], 0 sommet sur la marge mauve. Écartés : vitrages (`glass_test`, découpe alpha +
    reflet), 52 autres lots.
  - **Lumière** (formule du shader, par sommet sur UV1, bilinéaire) : `((A·B.z)² · BakedColour + sat(N·L) · B.y² ·
    couleur soleil) × 2,2`. Moyenne 0.49, médiane 0.33, 99 % 1.75, max 2.33 ; **part du soleil 39 %** (B.y n'est
    pas nul ici ; direction et couleur du soleil = suppositions de b2bake).
  - **Codage** : `couleur = 128 × lumière^(1/2,2)` (Blur 1 multiplie dans l'espace de la texture, gain 2) :
    couleurs 16…188, moyenne 86, **0 sommet saturé** (marge jusqu'à lumière 4,5). L'hypothèse `× 128` linéaire
    donnerait une moyenne de 62 (assombrit les demi-teintes).
  - **Précision** (écart d'affichage entre la lumière exacte et l'interpolation des sommets, 7 points par
    triangle) : moyenne 0.070 ; 1979 triangles > 0,10 (24 % de la surface), 416 > 0,20. **Subdivision** (mesurée, non
    appliquée) des triangles > 0,10 : +4293 sommets (budget ~10 000 dépassé), erreur 0.17 → 0.12, 1005 restent > 0,10 :
    **coût élevé, gain faible** (ombres plus fines que les triangles).
  - **Comparaison hors jeu** (caméra du prototype, 2176 pixels) : Blur 2 par pixel 106.3, Blur 1 attendu 107.2 (luminance
    0-255), écart moyen 4.6, 95 % < 15.2 : niveau moyen conservé, détail perdu sur les nervures.
  - **Installé dans Blur_vcolor** : `nfs_042` (23 m de son acteur), lumière du matériau 0, `default_NB_NL`, texture
    d'origine 512², faces simples orientées sur les normales ; panneaux d'essai conservés ; 148 modèles de
    413 388 o (capacité 7 500 sommets / 25 600 index, panneaux en texture 512² aux mêmes bandes) ; état précédent
    sauvegardé dans `blur2_aid/vcolor/backup_blur_vcolor_test2_2026-11-11`. Position : x −1079, z −725 (virage
    sud-ouest), hauteur 4…101 m. Captures en jeu (2026-11-11, `blur2_aid/vcolor/poc/capture_poc_{6,7}.webp`) :
    **charge et s'affiche** à sa place (nervures autour de la route, courbées à la base), texture visible, ombré qui
    varie le long des nervures, pas de saturation ni de noir. Vue rapprochée : comparaison chiffrée impossible
    (pièce en lignes fines, angles différents du rendu hors jeu) ; à refaire sur une surface pleine.
- **2e preuve de concept, surface pleine (2026-11-11, `b2vcolor_poc.py survey|poc2`, `blur2_aid/vcolor/poc2/`)** :
  - **Inventaire** des 54 lots de la tour (triangles dans la boîte, `candidats.json`) : surface, planéité, densité,
    contraste, part d'ombre, erreur d'interpolation. Candidats retenus : `draws_d0088` béton (224 m², 29 % d'ombre,
    lumière 0,36…1,45, erreur 0,21), `draws_d0050` façade (1 004 m², plane, **sans ombre**), `draws_d0037` socle
    (176 m², 18 % d'ombre), `draws_d0104` carrelage (1 093 m² mais 63 sommets, erreur 0,61). **Subdivision
    uniforme** (sans fissure, `subdivision.txt`) : béton 0,21 → 0,036 au niveau 2 (1 970 sommets), façade 0,18 →
    0,025, socle 0,16 → 0,023 (niveau 3), carrelage encore 0,14 au niveau 3. Sur ces surfaces peu denses la
    subdivision est **rentable** (contrairement aux nervures, déjà denses).
  - **Choix** : `draws_d0088` (path 11220, `dontuse_conc`), mur de béton courbe au pied de la tour, **niveau 2**
    (1970 sommets, 3072 triangles), même formule, même codage, `default_NB_NL`, lumière du matériau 0. Lumière moyenne
    0.92, part du soleil 58 % ; couleurs 21…205, 0 saturé ; 0 sommet sur la marge mauve.
  - **Hors jeu** (19069 pixels, caméra sur la route à (-1052, 11, -701)) : luminance Blur 2 85.1 / Blur 1 attendu
    85.1 ; écart moyen **2.9** (95 % < 11.6) contre **16.0** (95 % < 37.0) sans subdivision ; contraste (écart type)
    39.3 / 37.9 (sans subdivision 34.2) : détail lumineux en grande partie conservé.
  - **Installé** : `nfs_056` (seul fichier changé ; nervures `nfs_042` et panneaux intacts ; état précédent dans
    `backup_blur_vcolor_poc1_2026-11-11`). Position : x −1079, z −689, au sol. Captures en jeu (`capture_poc2_{8,9,10}.webp`) :
    **le mur s'affiche avec ses taches de lumière et d'ombre** aux mêmes endroits que le rendu hors jeu, sans
    saturation ; transitions douces (subdivision). Angles de vue différents du rendu hors jeu : comparaison
    qualitative seulement. Le sol noir et la brume viennent du niveau Map Builder, pas de la conversion.
  - **Validation à caméra identique (2026-11-11, `blur2_aid/vcolor/poc2/validation_camera.md`)** : captures sans
    métadonnées, pose de caméra inconnue ; `blur_live.py` lit position et rotation de la voiture (pas la caméra).
    Pas de mesure chiffrée fiable en jeu avec les captures actuelles. Méthode prête : capture contrôlée (caméra
    capot, arrêt face au mur) + pose lue en lecture seule, 2 paramètres à ajuster (hauteur capot, champ). Verdict :
    validé qualitativement en jeu, quantitativement hors jeu (écart 2,9) ; inconnues dominantes = soleil, brume,
    exposition, pas la conversion.
  - **Limites** : pièce faite de lignes fines (peu lisible) ; reflet du cubemap et vitrage absents ; soleil supposé ;
    brume et plancher de Blur 1 non modélisés dans le rendu attendu.
- **Limites du conteneur Blur 1 / Map Builder (2026-11-11, essais G1 à G3b dans `Blur_vcolor` ; scripts, rapports,
  captures et bilans hors dépôt dans `blur2_aid/vcolor/conteneur/`)** :
  - **Audit hors jeu (Confirmé, lecture des fichiers d'origine)** : 1 536 modèles lus ; objets d'origine jusqu'à
    **19 816 sommets**, 34 275 index et **24 textures** (`usa_la_longbeachdocks/ships/vehicletransporter`), voitures
    jusqu'à 20 833 sommets et **174 837 index** ; 80 modèles dépassent 65 535 index, aucun 32 767 sommets.
    123 objets du shader `default_NB_NL*` ont au moins 4 textures (2 matériaux : `_diff` + `_ipr0` chacun). Les
    2 maillages du gabarit `sign_wetfloor` sont 2 niveaux de détail du même matériau, pas 2 matériaux. Acteurs :
    Hackney a 1 541 acteurs d'objets (8 199 acteurs en tout), une liste de Tokyo 1 877 acteurs ; Mount Haruna en a
    exactement 144 → **la limite de 144 acteurs est celle de Map Builder** (il réutilise cette liste), pas une
    limite connue du moteur. Les capacités 7 500 sommets / 25 600 index des POC étaient des choix, pas des limites.
  - **G1 (Confirmé en jeu)** : 148 modèles à 32 000 sommets (stride 24, couleur), 48 000 index ; un mur de
    32 000 sommets réels (8 bandes de 4 000 sommets, couleur et chiffre par bande) : charge, s'affiche en entier,
    couleurs et UV corrects, un tour sans crash.
  - **G2 (Confirmé en jeu)** : 148 modèles à **65 504 sommets**, 98 256 index, index jusqu'à 65 503 (49 104 index
    au-dessus de 32 767) : même mur, bandes 4 à 7 correctes → **les index sont lus en 16 bits non signés**.
    Limite restante = format : 65 535 sommets par flux. Aucune limite du moteur rencontrée jusqu'à 1,8 Mo par modèle.
  - **G3a (Confirmé en jeu, dans cette configuration)** : mêmes identifiants, mêmes données réelles, seuls 4 modèles
    visibles changent de capacité (1 000 / 7 500 / 16 000 / 32 000 sommets ; 144 autres à 65 504) : cinq tailles de
    fichier cohabitent, chargement et un tour sans crash, affichage inchangé.
  - **G3b (premier test en jeu réussi, validation préliminaire)** : en plus, les 143 modèles cachés (1 triangle
    sous le sol) passent de 65 504 / 98 256 à **3 sommets / 3 index, sans remplissage** (51 186 o chacun,
    remplissages de flux 16 / 7) : chargement et un tour sans crash, modèles visibles intacts. Total des 148 modèles
    sur disque : 263,8 → **10,87 Mo**.
  - **Conséquence (Probable)** : la règle « tous les modèles d'un même gabarit à la même taille » (2026-10-27)
    n'est pas nécessaire quand les identifiants de texture sont uniques, du moins dans cet ensemble de 148 acteurs.
    La cause du crash `0x6DB2EB` reste non identifiée : identifiants uniques et taille commune avaient été corrigés
    ensemble ; les crashs de Rio (2026-11-03) ne sont pas expliqués par ces essais.
  - **Non démontré** : 148 tailles toutes différentes ; capacités minimales autres que 3 / 3 ; modèles au contenu
    dense et varié de tailles différentes ; stabilité au-delà d'un tour ou sur d'autres cartes ; tout gain de
    fluidité, de temps de chargement ou de mémoire (**aucun benchmark** : seule la taille sur disque est mesurée) ;
    normales à l'écran (shader sans éclairage, contrôlées à la relecture seulement).
  - **Pas encore essayé** (à cette date ; matériaux multiples essayés depuis, voir G4 ci-dessous) : plusieurs matériaux / textures par modèle (demande un gabarit à 2 matériaux ou plus),
    plus de 144 acteurs (demande d'ajouter des acteurs à `actorpack.xt` hors Map Builder).
  - État laissé : `Blur_vcolor` en G3b ; sauvegardes vérifiées `blur2_aid/vcolor/backup_blur_vcolor_{poc2,G2,G3a}_
    2026-11-11` (175 fichiers chacune) ; nervures et mur de béton des POC non affichés pendant ces essais (dans la
    sauvegarde POC2).
- **G4 : matériaux multiples et plages de distance par maillage (2026-11-11 / 12, `Blur_vcolor`, captures réelles)**.
  Détails, scripts, rapports et sauvegardes : `blur2_aid/vcolor/multi_materiaux/` (`S1_*`, `S1_T1_*`, `S1_T2_*`,
  `S2_*`, `T3_*`).
  - **Matériaux d'un modèle (format, Confirmé)** : deux descripteurs de shaders (`InstanceReset` : `g_lodFade`,
    16 o ; `default_NB_NL_NV.fx` : `g_tAlbedo` et `g_tMaterial`, type 7 = indice de texture, 8 o). Table d'instances :
    `N` u32, taille totale u32, puis N × (indice de shader u32 + valeurs). L'instance 0 (`InstanceReset`,
    (0, 0, 1, 1)) n'a ni texture ni maillage. Le champ de matériau d'un maillage est un **u32** (`u5` de l'add-on),
    48 o après le début de ses plages (index début, nombre ; sommets début, nombre).
  - **S1 (Confirmé en jeu)** : `generator_box` (3 maillages, 2 instances texturées, 4 textures), réécrit en place à
    taille égale (sommets, index, 2 textures couleur), sur l'emplacement caché `road_21_20` : les 2 matériaux
    s'affichent, chaque maillage avec la bonne texture.
  - **Plages de distance par maillage (Confirmé en jeu)** : liste `RA`, n, n × (`RA`, boîte 6 f32, mini f32,
    maxi f32). « Sans limite » natif = `00 00 80 fe 00 00 80 7e` (±8,507 × 10³⁷ ; 2 377 maillages natifs).
    `generator_box` = niveaux de détail : maillage 0 au-delà de 30 m, maillages 1 et 2 en deçà, d'où la
    « disparition » de la bande basse vue en S1.
    - **T1** : plage du maillage 0 mise à « sans limite » (2 octets changés) → il reste visible à toute distance.
    - **T2** : seuil des maillages 1 et 2 passé de 30 à 200 m → visibles beaucoup plus loin ; le maillage 0 n'est
      pas touché ; un tour sans crash.
    - **Conclusion** : chaque maillage a sa plage, modifiable indépendamment des autres.
    - **Non mesuré** : la distance réelle de bascule (200 m testé qualitativement), le point d'où la distance est
      mesurée, la largeur du fondu `g_lodFade`.
  - **S2 (Confirmé en jeu)** : `usa_la_longbeachdocks/gasworks/greydouble` (4 maillages, 4 instances texturées,
    8 textures toutes utilisées, 1 flux de sommets, aucun niveau de détail), réécrit en place (1 014 214 o) avec
    4 motifs, placé sur `road_21_23` (`FlashingCone_33`, sans collision) à 230 m de l'origine de l'acteur.
    - **Résultat** : **4 matériaux distincts rendus simultanément**, fichier de 1 Mo accepté à la place d'un
      triangle de 51 Ko, aucune disparition remarquée, un tour sans crash, T2 intact.
    - **Boîtes à réécrire** : 10 boîtes englobantes, dont les 3 d'en-tête (`Models`, `Element`, `Constr`, avant la
      fin de `MdlDat`), plus larges que les sommets dans ce gabarit et donc repérées par leur position.
    - **Textures DXT5** : rendues opaques avec alpha 255.
    - **Aspect délavé vu de dos** : non expliqué.
  - **Dimensions de texture (Confirmé en jeu sur 1 cas)** : `gasworks_ridgerooftile_diff` fait **256 de large ×
    512 de haut**, l'ordre de l'en-tête du fichier. Le lecteur de l'add-on affiche 512 × 256 : **ne pas inverser
    largeur et hauteur d'après l'affichage d'un outil**. Le motif encodé en 256 × 512 s'affiche net en jeu.
  - **Ordre d'attribution des matériaux** :
    - **S2, observation** : les maillages 0 (`u5` 1, sommets 84…) et 1 (`u5` 2, sommets 0…) affichaient chacun le
      matériau de l'autre ; les maillages 2 et 3 étaient corrects.
    - **T3 (Confirmé en jeu)** : échanger seulement ces deux champs (2 octets) remet 1 et 2 à leur place, sans
      toucher à 3 et 4. **Le moteur lit donc bien ce champ** ; l'hypothèse « champ ignoré » est écartée.
    - **Hypothèse du 2026-11-12, contredite par G5d le même jour** : « les valeurs sont appliquées dans l'ordre des
      plages de sommets ». Elle expliquait S1, S2 et T3, mais pas G5d (voir G5 ci-dessous). **Ce n'est pas une règle
      établie, ni générale.**
    - **État actuel** : l'affectation des matériaux dépend des enregistrements de maillage (champ `u5`, lu par le
      moteur). Sur le même gabarit `greydouble`, S2 / T3 (R0 et R1 échangés) et G5d (chaque enregistrement prend son
      propre `u5`) donnent des résultats opposés. **L'écart reste inexpliqué.**
    - **Piste non confirmée** : dans S2, chaque maillage n'avait que 4 sommets utiles, le reste de sa plage étant
      rempli de sommets en double. Dans G5d, le mur en a 341.
    - **Pour nos outils** : aucune règle d'ordre n'est validée. Vérifier en jeu l'affectation de chaque nouveau
      modèle multi-matériaux.
  - **Non démontré** : rôle des 3 `CullNode` et mécanisme de culling ; ajout d'une instance ou d'une texture à un
    gabarit (tout était natif) ; shaders autres que `default_NB_NL_NV` ; rendu du `greydouble` d'origine dans le jeu
    d'origine.
  - **État laissé** : `Blur_vcolor` = G3b + T2 (`road_21_20`) + T3 (`road_21_23`). Sauvegardes :
    `backup_blur_vcolor_G3b_2026-11-11`, `backup_blur_vcolor_T2_2026-11-12` (177 fichiers vérifiés), et les
    sauvegardes par emplacement dans `multi_materiaux/`.
- **G5 : première conversion d'un objet réel de Dubai Marina (2026-11-12, `Blur_vcolor`, captures réelles)**.
  Rapports, scripts, captures et paquets : `blur2_aid/G5/` (`G5_selection_premier_modele.md`, `g5_inventaire.*`) et
  `blur2_aid/G5/conversion_facade/` (`G5b_conversion_facade_bilan.md`, `G5c/G5c_materiaux_neutres_bilan.md`,
  `G5d/G5d_rapport.json`, `captures/`, `g5b_extract.py`, `g5b_convert.py`, `G5c/g5c_*.py`).
  - **Source** : données Unity de Blur2DubaiTest (build X360 du 10/11/2010 reconstruit par uKER).
    - Chaque rendu y a **un seul matériau**. Le décor fixe (`draws_dNNNN`) est découpé par zone et par matériau ;
      les objets isolables sont les instances `draws2_dD_sS_iI`, dont les lots qui partagent `_iI` et la même place
      forment un objet.
    - Objet retenu : **module de façade `node_0075_0014da55` / `i0046`**. 4 lots (mur 341 sommets / 254 triangles,
      fenêtre 32 / 16, porte-fenêtre 2 12 / 6, porte-fenêtre 1 4 / 2), chacun avec un couple `_diff` + `_ipr0` en
      DXT1, sans alpha, normal map ni lightmap.
  - **G5b (conversion, Confirmé en jeu pour la géométrie)** : réécriture en place dans `greydouble` (4 maillages,
    4 instances, 8 textures), sur l'emplacement `road_21_08`, 60 m après le départ et 35 m sur le côté.
    - **Repère** : jeu = (−x, y, −z) Unity est une rotation (déterminant +1), donc le sens des triangles est conservé ;
      même convention mesurée sur le gabarit natif et sur la source.
    - **Normales et UV** : 1 normale nulle recalculée ; UV gardées avec v → 1 − v, sans rabattement (le gabarit
      natif utilise lui-même des UV de −20 à 21).
    - **Textures couleur** : redimensionnées aux emplacements du gabarit (mur 1 024 × 512 → 512², PSNR 39 dB).
    - **En jeu** : forme, position et stabilité correctes, mais aspect blanc bleuté avec des motifs de tuyauteries
      et de losanges.
  - **G5c (textures matériau neutres, Confirmé en jeu)** : seules les 4 textures matériau (celles du gazomètre)
    sont remplacées par une **valeur unie (41, 0, 49)**, relevée sur `parking_hut_concreteblocks_ipr0` (béton
    natif, même shader).
    - **En jeu** : les motifs et l'aspect vitré disparaissent, ce qui confirme qu'ils venaient des textures matériau
      du gazomètre.
    - **Piège** : l'encodeur `cpmodel.encode_mips` tronque une couleur unie (41, 0, 49 → 33, 0, 41) ; les blocs DXT1
      ont donc été écrits directement.
  - **G5d (Confirmé en jeu)** : `u5` mis au matériau de chaque enregistrement lui-même (mur 3, porte-fenêtre 2 → 4,
    fenêtre 1, porte-fenêtre 1 → 2 ; seuls 2 octets changent par rapport à G5c).
    - **Résultat** : façade beige avec ses joints, petites fenêtres, ouvertures centrales et toit à leur place,
      conforme à l'aperçu hors jeu, sans crash.
    - **Avant correction** (G5c, `u5` écrits selon l'ordre des sommets) : le mur et la porte-fenêtre 2 avaient
      échangé leurs textures, ce que reproduit un rendu hors jeu à textures échangées.
  - **Limites** :
    - les textures matériau `_ipr0` de Blur 2 ne sont **pas interchangeables** avec celles de Blur 1 : vert élevé
      dans Blur 2, vert à 0 dans Blur 1, corrélations différentes ;
    - **« canal rouge = brillance ou reflet »** est une déduction expérimentale, pas une spécification du shader :
      43 textures natives, mats R ≈ 41, brillants R ≈ 173, exception `concreteblock1` R 148 ;
    - la **porte d'entrée** (bas du centre) paraît sombre à lamelles : à vérifier en gros plan ;
    - un seul objet, sans alpha, normal map ni lightmap : cela ne valide pas les autres types d'objets ou de
      matériaux de Blur 2 ;
    - l'acteur est à 336 m du modèle, sans problème constaté.
  - **État laissé** : `Blur_vcolor` = G3b + T2 (`road_21_20`) + T3 (`road_21_23`) + G5d (`road_21_08`,
    `a5632dab…`). Sauvegardes G5b, G5c et du modèle natif `road_21_08` dans `conversion_facade/`.
- **G7 : rendu des matériaux transparents, témoin `fence01` (2026-11-12, `Blur_vcolor`, captures réelles)**.
  Rapports et fichiers : `blur2_aid/G7/` (`G7_palmier_audit.md`, `crash/G7_crash_R3.md`, `crash/G7_crash_R3_seul.md`,
  `temoin_R3c/G7_rendu_R3c.md`, `temoin_R3R5/G7_temoin_R3R5.md`, scripts `r3c.py`, `r3r5.py`, `r3r5r6.py`).
  - **Gabarit** : `spa_barcelona_gracia/construction/fence01.model` (`781ff1a1…`), shader unique
    `default_NB_NL_NM_NV.fx` (paramètres `g_tAlbedo` et `g_lodFade`, aucun état de rendu dans le fichier) ; textures
    `db_bluematerial_alpha_diff` (DXT5 512 × 256, bâche) et `steelpole_diff` (DXT1 64 × 512, tube). Placé par
    translation rigide sur `road_21_34` (axes identité, `PhysType` None), au pied du palmier de P1.
  - **Confirmé en jeu** :
    - `default_NB_NL_NM_NV` fait un **test d'alpha** : un pixel est affiché ou rejeté, sans transparence progressive.
      Les fines rayures sur la bâche sont la découpe dans les plis à alpha faible (16 % des texels sous 128).
    - **Instance 1 = tubes** (R0 à R3, `u5` = 1, `steelpole_diff`) ; **instance 2 = bâche** (R4 à R7, `u5` = 2).
      Le lien instance → texture est établi par le rendu en jeu ; le champ de la table d'instances qui le porte
      n'est **pas décodé**.
    - **R5 = plis** de la bâche (68 triangles), **R6 = fond plat** (4 triangles), tous deux de près (< 80 m). R5 seul
      laisse de grandes zones triangulaires manquantes ; R6 les comble.
    - Bâche visible **des deux côtés** (R5 et R6 ont chacun autant de triangles par face), couleur correcte, aucun
      scintillement observé.
  - **Crash au chargement des premiers témoins (cause établie par 4 dumps, corrigée et confirmée en jeu)** :
    `Blur.exe+0x2F0140`, dans le décodage de la section `Scene` (index u32 lu × 56 octets, sans borne). Mon script
    `G7/temoin/temoin.py` avait pris 24 octets de la **table d'instances de matériaux** (offset 215 753,
    `0, 0, 0, 1.0, 1.0, 1`) pour une boîte et les avait translatés : index de shader −124,462. Corrigé dans R3c (seuls
    ces octets remis). **Règle** : ne réécrire que les boîtes qui correspondent à une vraie boîte (filtre strict de
    P1), jamais la table d'instances. Le chemin d'une roue de véhicule présent sur la pile est un reste, pas le
    fichier en cause (déjà vu le 11/11).
  - **Conséquences pour les palmiers** :
    - ne pas placer la couronne dans un maillage de l'instance 1 (P1 l'avait mise dans R3 : elle a été dessinée avec la
      texture de tube, opaque, d'où ses rectangles sombres, une déduction cohérente avec ces essais) ;
    - utiliser un maillage de l'instance 2 (R5 : 68 triangles et 97 sommets, trop petit pour la couronne telle
      quelle) ;
    - prévoir une découpe d'alpha nette, sans dégradé ;
    - le rendu final dépend aussi du problème d'éclairage ci-dessous.
  - **Hypothèse ouverte (non démontrée)** : l'objet semble n'être éclairé que par les phares, sans éclairage ambiant
    du niveau. Piste : `flat_earth/level.levelrender` ne déclare que `default_LN_NB_NL_NM_NV.fx` (variante lightmap),
    pas `default_NB_NL_NM_NV.fx` utilisé par le modèle. **Ce n'est pas une règle sur les shaders ou les niveaux.**
  - **État laissé** : `road_21_34` = R3 + R5 + R6 (`e5dcbb97…`) ; P1 retiré (`road_21_26` d'origine `f36a51b6…`, P1
    sauvegardé dans `G7/crash/P1_installe_road_21_26.model`, `9f9041eb…`). Versions et sauvegardes : R3
    `temoin_R3/` (`1532a285…`), R3c `temoin_R3c/` (`49e31738…`), R3 + R5 `temoin_R3R5/` (`f79070d3…`), R3 + R5 + R6
    `temoin_R3R5R6/` (`e5dcbb97…`), triangle d'origine `temoin_R3/sauvegarde_road_21_34.model` (`cfa69061…`).
- **Looping de Business Bay (2026-11-10, analyse)** : sommet du tour roulé à 182 m (x 458, z -725 ; zone > 40 m :
  x 149..868, z -726..-125). **Collision** : chaussée normale `17f` (main_part_003/004) + murs `15d`, jusqu'à 208 m,
  ~190 triangles à l'envers au sommet ; aucun collider dédié ; `8017f` n'en fait pas partie (sols bas, ≤ 71 m).
  **IA** : aucun nœud d'IA du 10 nov au-dessus de 65 m → pas d'IA officielle sur le looping. **Conduite** (C# de
  Blur2DubaiTest) : surfaces « **GravityBend** » (`GravityBendBit`, `IsGravityBend`, `GravityBendScale`,
  `rayHitGravityBend`), « car-local gravity above 50 km/h », `UpsideDownDotProductThreshold`,
  `ExtraArtificialGravityScale` : la gravité suit la voiture sur ces surfaces au-dessus de 50 km/h ; le bit vient
  sans doute des types de surface par triangle de la collision X360 (non lus par `b2collision`). `car_dynamics.json` :
  `downforce` / `constantDownforce` par voiture, aucun paramètre de looping. **Différent** du wallride / tunnel de
  Marina (virage sud-ouest, ≤ 77 m). Blur 1 : pas de gravité locale connue → looping non franchissable tel quel.

## Audit A : environnements et éclairage de Blur 2 (2026-11-13, lecture seule, rien d'essayé en jeu)
Rapport complet, inventaire et scripts : `docs/blur2/audit_environnements/`. Le dossier de travail, avec les tables
`.bin` extraites, est `blur2_aid/Audit_Environnements/`. Sources lues :
- tables X360 des builds 31 août, 4 nov et 10 nov ;
- 116 `levelrender` (23 Blur 1 PC, 51 du 31 août, 41 du 10 nov, Dubaï du 4 nov), ceux des archives lus en mémoire ;
- Blur2DubaiTest (Unity).

Ce sont des résultats de lecture de données, **pas une validation fonctionnelle**.

**Établi (lu dans les données)**
- **Les réglages ont changé de table.**
  - Blur 2 les sort de `amax.bin` et les place dans `environmentalsettings.bin`.
  - Le lien ville → réglages est dans `tracks.bin` (`City.EnvironmentSettings` / `FlashbackSettings`, références par
    hash).
  - `lighting.bin` ne contient que `CutSceneLightDef`.
- **`LightingSettings` a la même structure de 188 o que dans Blur 1**, identique dans les trois builds :
  - `LightingInfo` @0 (Sun / Sky / Baked / Emissive) ;
  - `FogSettings` @64 ;
  - `cubemapTexture` @108 ;
  - `SkySettings` @112 ;
  - `PostProcess` @152.

  Il se reporte champ à champ, après inversion d'octets. Le X360 stocke aussi les drapeaux de champ (u16) aux octets
  inversés. Types nouveaux absents de Blur 1 : `LayerFogSettings` (Ski Resort) et `CutSceneLightDef`.
- **Ciel, cubemap et échantillons de lumière sont trois ressources séparées.**
  - Le ciel (`SkySettings.texture`, bande 2048 × 512) est désigné à part de `cubemapTexture` et des blocs
    `CubePt2/3`.
  - Aucun `levelrender` ne cite de ciel.
  - Dans Blur 1, l'ambiant vient de `LSData` et les reflets du cube (`C_EnvironmentSampler`), jamais du ciel.
- **Formats** :

  | Build | Bloc cube | Échantillons `LSData` |
  |---|---|---|
  | Blur 1 | `CubePt2` (sans nom ni position) | 24 o / échantillon |
  | Blur 2, 31 août | `CubePt2` | 24 o (même format que Blur 1) |
  | Blur 2, 4 et 10 nov | `CubePt3` (nom + position) | 16 o sur les maps refaites, 24 o sur les maps reprises |

  Le changement a eu lieu entre le 31 août et le 4 nov.
- **Ambiance propre à Dubaï : seulement en août.**
  - Réglage `@4bd06c1e` : ciel `HFD_HemiClouds16` (rotation 0,273, intensité 0,5), exposition 3,0–10,0, LUT
    `Dubai_Sunny_LUT_01`.
  - Niveau d'août : 73 357 échantillons à 24 o, cube `Dubai_Sunny_001.dds`.
  - Au 10 nov, le réglage de Dubaï `@58c1f104` est une copie non réglée du défaut `@0a6eee76` :
    `HFD_HemiSunset27`, LUT `LA_Downtown_02`. Ce défaut est partagé par 17 villes.
  - Au 10 nov, le seul cube propre est `Dubai_EnvDefault`, placé en (−899,4 ; 14,8 ; −189,7). Les autres niveaux
    citent `default` ou `amboy_001` en (0, 0, 0).
- **Blur 1 a déjà de nombreuses ressources communes.**
  - 17 ciels communs se trouvent dans `root.pak` PC.
  - Les LUT communes sont présentes.
  - Ciels propres à Blur 2 : `deep_blue_sky`, `pink_sunset`, `HFD_HemiClouds08/12/16/17`, entre autres.

**Hypothèses**
- Les 16 o de `LSData` contiendraient un SH de luminance à 4 termes, une teinte RGB et un coefficient.
- La position lue dans `CubePt3` est une hypothèse.
- Les dimensions des ciels Blur 2 sont déduites de la taille des fichiers.
- Le ciel n'est qu'un fond dans Blur 2 aussi : non lu dans les shaders X360.

**Non vérifié**
- L'opérateur de tonalité de Blur 2 : les échelles d'exposition diffèrent.
- La texture de `Dubai_Sunny_001.dds`, introuvable sous ce nom.
- La correspondance entre la géométrie du Dubaï d'août et la map Marina.
- Le décodage du graphe `PostFxMatrix`.
- L'écart de noms des champs d'exposition entre Map Builder et le schéma Blur 2 (+152 / +156 / +160).
- Aucun essai en jeu n'a été fait.

**Pistes de portage**, sans essai :
1. Écrire l'ambiance d'août de Dubaï (réglages, ciel, LUT) en place dans l'enregistrement de la ville, avec la méthode
   Map Builder. Pas de shader à toucher ; seul `HFD_HemiClouds16` est à convertir depuis le X360.
2. Reprendre les `LSData` à 24 o du Dubaï d'août, avec simple inversion d'octets. Condition : géométrie identique à la
   map Marina.
3. Mettre le cube de Dubaï dans `CubePt2` : `Dubai_Sunny_001` d'août, ou `Dubai_EnvDefault` du 10 nov à convertir.

## Studios web locaux : sécurité et protection des travaux (2026-11-10)
- Priorité 1 de l'audit appliquée aux 3 studios (NFS 8765, Reverse 8766, Tracés Blur 2 8767), protections communes
  dans `studio_safe.py` : refus des requêtes d'autres sites et du DNS rebinding (Host, Origin, Sec-Fetch-Site),
  listes blanches de noms (routes, lieux .stm, maps), écriture atomique + `.bak`, plus aucune suppression (`.bak`),
  installation dans Blur_test seulement si `COPIE_DE_TEST_HORS_LIGNE.txt`, copies vérifiées avant de remplacer quoi
  que ce soit, originaux gardés une fois (+ `_absents.json`), restes des constructions précédentes déplacés dans
  `perimes\`, délais Map Builder, verrou NFS sans course, erreurs JSON. Détail, tests (37) et limites :
  `docs/SECURITE_STUDIOS.md`. Port et navigateur réglables : `BLURRE_PORT`, `BLURRE_NO_BROWSER`.

## Sources AMAX (Aib0t / Amax-Emu) (2026-11-16, lecture des dépôts publics, rien d'essayé en jeu)

Sources : `github.com/Aib0t/write-ups` (articles `blur-ads`, `blur-fps-unlock`) et l'organisation `github.com/Amax-Emu`
(`amax-ads`, `amax-pfp`, `blur-fps-unlocker`, `amax-binlog-processor`, `amax_emu_files`, `amax-updater`). Aib0t est le
créateur d'AMAX. Code en Rust (DLL 32 bits chargées par le `d3d9.dll` d'AMAX depuis `amax/dlls`, détours `retour`).

### Ce qui change pour nous

- **Code source de Blur public depuis mai 2026** (selon Aib0t, article FPS, partie « May 2026 ») : il cite
  `amax/game/Game/GameWorld/GameWorld.cpp` et la fonction `C_GameWorld::CalcNumberOfSteps()` en entier. **C'est la
  fuite déjà publiée dans `github.com/uKER/BlurRebuilt`** (branche `master`, voir « Projet tiers : BlurRebuilt »).
  **Confirmé** (arbre du dépôt lu par l'API GitHub le 2026-11-16, rien téléchargé) : 23 103 entrées, environ 80 Mo,
  dépôt créé le 22/10/2026 ; on y trouve `code/amax/game/Game/GameWorld/GameWorld.cpp`,
  `code/mercury/library/gamesys/advertising/source/AdvertManager.cpp` et
  `code/mercury/library/ui/source/ui/Game/Profiles/GamerPictureManager_Pc.cpp` / `_Ps3.cpp`. Le moteur s'appelle
  **Mercury** (`code/mercury`, `code/mercurygame`), le jeu `code/amax` ; outils de l'époque dans `code/tools`
  (`LuaDebugger`, `ResourceBundler`, `AnalyseStaticSymbols`…).
  **Copie locale de lecture** (2026-11-16) : `C:\Users\sanqu\Jeux_WII\blur_source\BlurRebuilt` (clone superficiel, commit
  `87aa6861`, 20 206 fichiers, 492 Mo), hors du dépôt blur-re : rien n'en est copié ici, rien n'y est compilé ni lancé.
  `C_GameWorld::CalcNumberOfSteps` : `GameWorld.cpp` ligne 2488.
- **Build de certification PS3 avec symboles** (fichier DWARF d'environ 200 Mo, fuite de 2023) : noms des fonctions et
  des classes (`Advertising::AdvertManager::EnterZone_PostLoad`, `Game::C_GameWorld::Update`,
  `Game::Actors::FakeVehicleSpeedState::Update`, `AIAmax::AmaxAIR::Update`…). Les structures y sont souvent vides. Aib0t
  s'en sert pour nommer les fonctions du PC par comparaison (mêmes tests `if`, mêmes boucles).
  **Non trouvée en ligne** (2026-11-16). À ne pas confondre avec la « PS3 Final Debug » de The Cutting Room Floor
  (disque dur d'un kit de développement PS3 acheté en 2019 par MysteriousCube, build un mois avant la sortie :
  9 cinématiques et 11 vidéos de voitures inutilisées dans `ui\movies\attachments`, musiques non censurées, appels
  vocaux et `racedialogue` absents de la version finale). Lien éventuel entre les deux : **Hypothèse**. Probablement
  partagée sur le Discord de la communauté.
- **Copie intacte de la fuite (source privée, 2026-11-28, Confirmé par la liste des fichiers)** : archive RAR de
  93 Mo (468 Mo décompressée), 20 770 fichiers dans `Blur_Release/code`, tous datés du 29/06/2010 (16 h 42 à 17 h 16) :
  c'est la « untouched leak » d'où part BlurRebuilt. Les fichiers communs non retouchés sont identiques
  (`trackdata.h`) ; `GameWorld.cpp` et `PhotoCamera2.cpp` diffèrent (retouches d'uKER). **En plus de BlurRebuilt**
  (998 fichiers) : code **Xbox 360 « Xenon »** (118 fichiers : `mercury/library/network/source/network/xenon`, succès,
  avatars, DLC, `amax/game/xlast`), affichage **DirectX 9 d'origine** (`graphics/display`, `display2`, `movie`), outils
  internes (applications C# dont `the_monkey` et `executer`, ferme de compilation `xfarm` avec interface PHP,
  `buildfarmsystem`, `bizarresaver`, scripts `.wsf` de `amax/game/game/build`). **En moins** (434) : uniquement les
  ajouts d'uKER (DX11, shaders `retail_dx11`, outils Ghidra, docs). Rien de Blur 2 en plus. Utile comme référence
  d'origine et pour le travail X360. Hors du dépôt, lecture seule, ne pas en citer la provenance.
  **Inventaire des 998 fichiers en plus (2026-11-28, lus hors du dépôt)** :
  - **Chargeur de textures Xbox 360** (`mercury/library/graphics/display/source/texture/d3d9/D3D9TextureLoad.cpp`,
    branche `PLATFORM_XENON`, **Fort**, lu) : une texture X360 = la structure `D3DTexture` du SDK lue telle quelle
    (en-tête GPU, gros-boutiste), puis `size`, `alignment`, un mot inutilisé, puis `size` octets copiés bruts en
    mémoire vidéo (donc **tilés**, pas de détilage au chargement). sRGB si `SignX/Y/Z` = 3. L'écrivain correspondant
    (`texture_export/source/targets/xetex.cpp`) était déjà dans BlurRebuilt. Piste pour lire les textures des
    prototypes Blur 2 X360 directement (détilage façon `XGAddress2DTiledOffset`, connu publiquement), sans passer
    par Blur2DubaiTest. Pas essayé.
  - Affichage DirectX 9 complet (périphérique, tampons, textures, shaders, occlusion), commun PC / Xenon : c'est le
    moteur de rendu du `Blur.exe` d'origine (BlurRebuilt l'a remplacé par DX11). Utile pour lire comment le jeu
    d'origine dessine (états de rendu, formats de sommets) ; ne débloque pas `.levelrender` / `.levelstream`, dont
    les lecteurs étaient déjà dans le code commun.
  - Xbox Live : succès, récompenses d'avatar et images de joueur (`*_XENON.cpp`), 50+ icônes de succès en PNG
    (`amax/game/Xlast/Images`), DLC X360, réseau Xenon (`network/xenon`).
  - Outils internes, sans intérêt pour les mods : `Executer` (lanceur de menus), `The Monkey` (publication des
    données Sorcery), ferme de compilation (`xFarm` + interface PHP, `BuildFarm2`, `BuildFarmSystem`), économiseur
    d'écran de la ferme (`bizarresaver`), serveur de statistiques `ArteryServer` (base locale datalog/datalog),
    scripts `.wsf` de compilation et de publication.
  - **Easter eggs : rien de nouveau.** Les triches et menus de debug (chrome, Viper, `Cheats.*`, `GameModeDebug`)
    sont dans le code commun, déjà lu (voir § 7).
- **Notre `Blur.exe` est celui d'AMAX** : SHA-1 `dcbd312a0ea26e36ff0967d567bcc890359ee8cb`, identique au `Blur.exe` de
  `amax_emu_files/blur_12.zip` (patch 1.2, daté de 2013, avec `cache/gamedata.pak` et `.sig`). Toutes leurs adresses
  valent donc chez nous. **Confirmé** (empreinte, et les 10 adresses de fonctions ci-dessous tombent sur un prologue).
- « AMAX Racing » : nom public annoncé en 2008 (accord Activision / Massive pour 18 jeux). Selon d'anciens développeurs,
  nom provisoire pour en parler en public. Le jeu PC a été porté par **Spiral House** (studio anglais).
- Les « Lua debug vars » du jeu (équivalent des dvars de Call of Duty) exposent des réglages nommés, par exemple
  `Perks.PickupActor.RotationSpeed`, `Perks.FakePhysics.Speed.AccelerateStabilise` (défaut 5,0) et
  `...AccelerateStabiliseRate` (défaut 10,0). Piste pour trouver des réglages sans Ghidra.
- La messagerie interne fonctionne par abonnements (`Messaging::C_MessageSubscriberSystem::BroadcastMessage`, messages
  à identifiant 32 bits, par exemple `0xA219300F..0xA2193012` et `0xA2193020` = répétition auto des touches dans les menus).

### Publicités (`amax-ads`) : **Fort** (code public utilisé en ligne, adresses vérifiées chez nous)

- Le jeu n'a **pas** Massive Ad Client (aucune chaîne `XMassiveAdClient` sur PC ni PS3, vérifié chez nous) : seule la
  façade `Advertising` existe (`AdvertDownload`, `AdvertManager`, `AdvertObject`, `AdvertResource` ; `Initialize`,
  `EnterZone`, `EnterZone_PostLoad`, `Update`, `ExitZone`). Elle charge les textures locales `advertN` de chaque lieu.
  Le prototype Blur 2 contient le vrai client Massive (journal `CMassiveAssetCache`, zone `traffictestlevel2_01`).
- `EnterZone_PostLoad` (0x85DE70, thiscall : `this` = AdvertManager, `pLevelResource`, `pLevelInstance`) : pour chaque
  pub, cherche le paramètre `advert%d` puis `advert%02d` dans le modèle du niveau (0x87DE10 donne les données de pubs
  du niveau, 0x723CF0 la position d'un nom), puis charge `graphics/textures/<lieu>/<nom>.texture`.
- Chargeur de textures par type (dans 0x5AABF0) : `.texture`, puis `.dds`, `.tga`, `.bmp`.
- `AdvertManager` : `+0x54` instance du niveau, `+0x58` tableau des pubs, `+0x60` nombre de pubs ; élément de 0x24
  octets (taille, `IDirect3DTexture9*`, position renvoyée par 0x723CF0, `0x10`, numéro `advertN`, mode = **2** pour
  que la pub s'affiche). `C_LevelResource+0x11` : chemin du niveau en clair (`.\levels\<lieu>\level.level`).
  Le nombre de pubs correspond au bloc `Advert` du `.level` (11 sur `spa_barcelona_oval`).
- Le pilote D3D9 est à `[[0xD44EE4] + 0x14]` (adresse fixe). Les textures d'AMAX sont créées par
  `D3DXCreateTextureFromFileInMemoryEx` (`d3dx9_42.dll`) en `D3DPOOL_MANAGED` pour survivre au passage plein écran /
  fenêtré (sinon plantage). Images PNG dans `%APPDATA%\amax\ads\<lieu>\advertN.png`, téléchargées (`ads.zip` +
  `checksum.file` CRC32) depuis le dépôt `amax-ads-files` : 15 lieux.
- **Pour nous** (pochettes du HUD) : charger une image à l'exécution est possible, mais seulement par une DLL (pas par
  le Lua). Notre planche dans `ui_common.bpr` reste la voie sans code natif.

### Avatars (`amax-pfp`) : **Fort**

- `GamerPictureManager` : pointeur à `[0xDA89C8]` ; 4 images locales (`GAMERPIC_x`) et 19 distantes
  (`REMOTE_GAMERPIC_x`, chaîne présente chez nous) ; chaque `C_GamerPicture` (80 octets) porte l'identifiant Demonware,
  un nom, `active` / `free` et un `IDirect3DTexture9*` (64 × 64).
- `GetPrimaryProfilePicture` (0xD5E170) vaut `xor eax,eax ; ret` sur PC (vérifié chez nous) : fonction vide, d'où
  l'absence d'avatar d'origine. AMAX la détourne pour télécharger l'avatar du compte.
- Joueurs du salon : liste chaînée `[[0xDB4530] + 0x18]`, `NetPlayer` : `+0x4` suivant, `+0x48` identifiant
  Demonware (u64), `+0x58` pseudo UTF-16 (16 caractères). Mise à jour du salon forcée par l'octet `+0x181` de
  `[0xE42FF8]`.

### FPS débloqués (`blur-fps-unlocker`, article commencé le 23/08/2025, complété après mai 2026) : **Fort**

- Le jeu est calé sur **30 images/s (PS3)** ; le portage PC tourne à 60 avec **les mêmes constantes** : la physique
  des voitures y est moitié moins marquée, d'où le jeu compétitif bloqué à 30 (voire 23). Constantes :
  `0xE648B8` = 60,0 et `0xE65A2C` = 0,0166667 (dans `.rdata`, vérifié chez nous), `0x111C6A4` = nombre max de pas
  physiques par image (4), `0x11AA04C` = instance de l'application (notre « globale jeu »), mode 50 Hz possible
  (`g_TimeStep50Hz`, constantes 50,0 / 0,02).
- Cause : `C_GameWorld::CalcNumberOfSteps` accumule le temps et donne 2 pas par image à 30 i/s, 1 à 60, 0 ou 1 à 144 ;
  mais beaucoup de fonctions appelées par `C_GameWorld::Update` lisent directement `GetTimeStepRaw()`.
- Correctif final d'Aib0t : n'appeler `C_GameWorld::Update` qu'à **30 Hz** (accumulateur, temps forcé à 1/30) et garder
  en mémoire les appuis de bouton entre deux mises à jour (sinon les bonus ne partent que si l'appui tombe pendant la
  mise à jour). Tout le reste (rotation des bonus, stabilisation après nitro, son, traînées du menu) est alors réglé.
  Code complet pas encore publié (« en test »).
- Anciennes rustines (avant le code source) : `UpdatePhysics` 0x41ADC0, `FakeVehicleSpeedState::Update` 0x488B20,
  rotation des bonus 0x4E48E0 (`Perks.PickupActor.RotationSpeed` à 0x11BF428), envoi des messages d'interface
  0x74C9A0, rotation du carrousel du garage 0x1106438 (90,0), variables de stabilisation 0x112E8E4 / 0x112E91C.
- Le Drifter (mod) donne un nitro à chaque long dérapage, sans délai : « dérapage nitro en chaîne », très sensible
  aux FPS. Nitro tiré en arrière : voiture figée, braquage d'environ ±20°, puis projetée en avant.
- Voiture : vrai régime moteur (courbe), boîte simulée (`RP_CarGears`, `RP_CarTyres`, `RP_CarFriction` :
  `airFriction`, `rollingFriction`, `downforce`…) ; aucune « vitesse max » directe.

### Journaux de course (`amax-binlog-processor`) : **Fort** (tables) / **Hypothèse** (origine des fichiers)

- Fichiers `logData_*` envoyés par le client : journal général (identifiant de playlist u64 = `CommunityGroupId`
  dans les symboles, mode, lieu, route, joueurs triés par arrivée : pseudo UTF-16 64 o, identifiant, santé, distance,
  3 mods, niveau, légende, voiture, fans, bonus, places) et journal `DataGather` (rang, choix de mods, votes,
  réglages de course perso, défis, récompenses, ramassages sur la piste…).
- Tables de hachage utiles : 18 lieux, routes (dont des routes de test `OBJTest`, `QuickExport 1..6`, `Graphical`,
  `Show Room`, `Vehicle Test Scene`), modes (`community_event`, `team_racing`, `motor_mash`, `powered_up_racing`,
  `skirmish_racing`, `world_tour`, `hardcore_racing`, `driving_school`, `custom_game` = 0), voitures avec classe,
  mods 0..0x17 (`iron_fist` … `mastermine`) et les 16 noms d'IA.

### Divers

- Paquet client AMAX (`amax_client_files.zip`, 2024-11) : identique à ce qu'on a (`amax_auth.asi`, `amax_pfp.dll`,
  `blur_rpc.dll`, `lua_hooks.asi`, plugins `block_popups`, `laps`, `resprays`, `fps`, `revs`, `solo`, `foo`, `hello`).
  `amax-ads` n'y figure pas. Mises à jour via `amax-updater` (`cs.amax-emu.com`).
- Autres articles d'Aib0t (FESL d'EA, Medius de Sony, Call of Duty Online, NFS Carbon…) : sans rapport direct avec
  Blur. Le guide « reversing network related stuff 101 » peut servir de méthode.

## Shaders d'objets de Blur 1 lus dans le code source (2026-11-16, lecture seule, Fort)
Sources : `BlurRebuilt\code\amax\game\Shaders` (`Default.fx`, `shaders.jam`, `Common\Defines.h`, `Material.h`,
`Lighting.h`, `Lighting\DefaultLighting.h`, `Pixel.h`) et `mercury\library\graphics\shader\include\shader`
(`SphericalHarmonics.h`, `Hdr.h`). Sert à vérifier nos conclusions de Marina (G1 à G7, essais de couleurs de sommet).
- **Suffixes** (`shaders.jam`) : `_NB` sans relief, **`_NL` sans lightmap** (et non « sans éclairage de scène »,
  ancienne lecture corrigée), `_NM` sans carte matériau, `_NV` sans couleur de sommet, `_NS` sans spéculaire, `_LN`
  éclairage de nuit. `Default.fx` est compilé avec toutes les combinaisons de NB, NL, NM, NV, NS. Sur PC chaque
  shader existe aussi en variante `_LN` ; `DAY_LIGHTING` n'est pas défini pour `Default.fx` → éclairage
  **`DefaultLighting.h`**, avec `SHNODE_IN_VERTEX_CONSTANT` (pas de `ENABLE_SHNODE_IN_PIXEL_SHADER`).
- **Couleur de sommet (`default_NB_NL`)** : éclairage statique = **couleur.rgb²** (couleur D3D 0..1), puis
  × 0,5 × (soleil + ciel), qui valent 1 sans lightmap → **diffus = (couleur² + lumières dynamiques) × albédo**.
  Albédo lu en sRGB (`SRGB_TEXTURE`), puis brouillard (`EvaluateDepthFog`), puis × `g_fExposure` et gamma
  (`Hdr.h`). **Confirme** : la couleur multiplie la texture (essai 2) ; « couleur et texture répondent pareil »
  (couleur au carré ≈ texture sRGB) ; le plancher vient du brouillard ; le « gain 2 » vient de l'exposition, pas
  de la couleur. **Corrige** le codage de `b2vcolor_poc` : la couleur est en **gamma 2**, pas 2,2 →
  `couleur = 255 × sqrt(lumière / exposition)` (avec notre réglage, ≈ `128 × lumière^0,5` ; écart faible avec
  l'exposant 1/2,2 utilisé, demi-teintes un peu trop claires).
- **Carte matériau `_ipr0`** (`EvaluateMaterialParameters`, hors `DAY_LIGHTING`) : **R = intensité spéculaire**
  (reflet du cubemap × R, `AdjustCubemapIntensity` = carré), **G = émissif** (émissif = G × albédo ×
  `g_vEmissiveColour`, ajouté après le diffus), **B = Fresnel et brillance**. **Confirme** : « lumière du
  matériau (vert) ajoutée par-dessus sans passer par la couleur » (essai 2), « R = brillance / reflet » (G5) ;
  le rendu « plat et clair » du gabarit `default_NB_NL_NV` = son émissif (vert 110), pas un éclairage.
  `DefaultLighting` n'a **pas** de reflet du soleil (`EvaluateHighlight` = 0), seulement le reflet du cubemap.
- **Sans lightmap ni couleur (`_NL_NV`)** : la lumière vient du **nœud SH de l'instance** (`g_SHNode`, source
  `<LuxCustom>`, défaut noir) évalué au sommet = échantillons de lumière du niveau. **Explique** (Probable) le
  témoin `fence01` (`default_NB_NL_NM_NV`, sans émissif car `_NM`) éclairé seulement par les phares : la map Map
  Builder n'a pas d'échantillons de lumière utiles à cet endroit. Reprendre les `LSData` (audit A, piste 2) ou
  passer ces objets en couleur de sommet.
- **Découpe alpha** : passe préalable `clip(alpha × fondu de distance − 0,5)` → seuil fixe 0,5, sans dégradé.
  **Confirme** G7 (bâche découpée dans les plis à alpha < 128).
- **Non trouvé dans la source** : le remplissage de 5 à 20 octets avant les flux de sommets (règle empirique,
  toujours valable : 2 590 flux d'origine + crash corrigé), le champ matériau `u5` des maillages (règle G5d non
  générale), la lecture 16 bits des index (Confirmé en jeu, G2). Le format `.model` de Blur 1 n'est pas lu par
  `mesh2` (autre format) ; le lecteur est à chercher dans `gamesys\game_resource\ModelResource.cpp`.
- **Gravité** : aucune trace de « GravityBend » ni de gravité locale dans la fuite (`amax`, `mercury` ;
  `amax\library\Kanzen` ne contient que caméra et utilitaires). Seuls `UpsideDownDotProductThreshold` (voiture à
  l'envers → remise sur la piste) et la direction de gravité locale pour l'animation du pilote existent. La gravité
  collée de Blur2DubaiTest est donc **propre à l'outil d'uKER** (Unity), pas du code de Bizarre Creations : rien
  à porter dans Blur 1 pour le looping. Marina n'en a pas besoin.
- **Aib0t (pour Marina)** : `Blur.exe` identique à celui d'AMAX → les adresses de nos analyses de crash restent
  valables ; la physique est calée sur 30 Hz (constantes PS3 jouées à 60 i/s sur PC) : à garder en tête pour juger
  la conduite sur Marina dans Blur_test, sans effet sur la map elle-même.

## Marina, lot 1 : décor éclairé par couleurs de sommet, au-delà des 144 acteurs (2026-11-16, installé, à essayer en jeu)
Code : `b2lit.py` (conversion), `make_b2_map.py` (`--decor` utilise `b2lit` ; `extra_actors`), `neon.add_actors`
généralisé (liste, définitions, préfixe). Sortie `blur_extracted\mods\b2_dubai_marina_lot1` (journal `build.log`,
planche `atlas.png`), installée dans Blur_test (236 fichiers vérifiés, originaux déjà sauvegardés dans
`b2_dubai_marina\backup_blur_test`).
- **Rendu** (remplace le mode mixte) : un matériau par modèle (gabarit couleur `default_NB_NL`, validé POC2), carte
  matériau noire (ni reflet ni lumière propre), lumière Blur 2 (formule de `b2bake` sur les pages de lightmap,
  bilinéaire sur l'UV1) **par sommet**, codée `128 × √lumière` (gamma 2 du shader de Blur 1). Sans lightmap :
  `1,25 N·L + 0,32` de Blur 2. Texels mauves ou noirs = vides (moyenne des autres coins). Cases d'atlas 256 px (128
  avant), 16 textures par atlas 1 024. **Tuilage gardé** : triangle coupé sur les lignes entières d'UV (≤ 16
  répétitions, au-delà écrasé). Triangles éclairés > 12 m coupés une fois en 4. Faces simples (sens Unity conservé),
  doubles pour les textures découpées. Tailles libres, ≤ 60 000 sommets / 96 000 index par modèle.
- **Mesures** (échantillon 5 %, extrapolé) : sans découpe 0,65 M triangles, tuilage seul 1,62 M, tuilage + éclairage
  4 m × 3 niveaux **6,4 M** (291 modèles : écarté), 12 m × 1 niveau 1,85 M. Construction : 1,51 M triangles Unity à
  200 m → **1,86 M**, **193 modèles** (2,75 M sommets, 0,01 à 2,3 Mo, ~245 Mo), couleurs : 1 % < 2, 10 % < 18,
  médiane 76, aucune saturée.
- **Au-delà de 144 acteurs** (`extra_actors`) : Map Builder ne fait que réutiliser les 144 `DynamicObjActor` d'une
  liste de Haruna (`TILE_LIST`). Pour chaque modèle en plus : `GameModel` + `DynamicObjDef` clonés de `tower_nfs000`
  dans `amax.bin` (`clone_object_any`, uids libres à partir de `0xB2DE0000`), référence externe insérée **à sa place
  triée** dans `actorpack.xt` (`kslf_write.insert_uid`, comme `gen_actorpack.py` ; `add_external` impose un hash
  au-dessus de tous les autres : ici `0xFFFFFF40`, soit ~90 acteurs possibles seulement), acteur ajouté à la liste
  des tours (`#16`) par `neon.add_actors`, matrice identité au centre de la zone. Essai hors jeu : 300 acteurs
  ajoutés et relus. Marina : 142 places Map Builder (109 tours, 33 morceaux de route) + **51 acteurs ajoutés**,
  1 294 acteurs dans le niveau (limite du jeu 10 000 par partie chargée).
- **Non vérifié** : chargement, mémoire (programme 32 bits), fluidité, rendu réel des couleurs de sommet sur toute la
  ville, acteurs ajoutés à une liste Map Builder, ombres trop noires ou trop claires (`NOLM`, `EXPOSURE` à régler).
- **Essai en jeu du lot 1 (2026-11-16, utilisateur, 6 captures)** : **charge et « tourne à merveille »** (fluide) ;
  textures nettes et tuilées, éclairage par couleurs de sommet visible (ombres portées sur les sols, façades
  modelées), les acteurs ajoutés au-delà de 144 s'affichent (décor complet autour du tracé). **Confirmé** : 193
  modèles / 1 294 acteurs / ~245 Mo de décor chargés d'un bloc sans problème de mémoire constaté.
  Défauts relevés :
  - **pas de reflets** (attendu : carte matériau noire) ;
  - **transparences** : palmiers découpés mais sombres, franges noires ;
  - **décor manquant** par endroits (une longue ligne de barrière, un triangle de sol noir près du départ) : cause
    non établie (filtre des petits triangles lointains `DETAIL`, objets inactifs ou hors des groupes gardés par
    `b2decor.keep`, textures `mdl_*` écartées : à vérifier en comparant Unity et l'export) ;
  - **bonus mal placés** : `make_b2_map.world` les donne à Map Builder en « rangées » d'un bonus (x, z seuls) →
    projetés **au centre de la route**, hauteur de sa route, **type en rotation** (`AUTO_PATTERN`) au lieu du type
    officiel. Map Builder accepte des bonus `single` (x, z, type) ; la hauteur reste celle de sa route ; types de
    Blur 2 absents de Blur 1 (Blindfire 27, Bomb 12, Icewall 5, Javelin 5 sur 100) ;
  - **remise sur piste en boucle** (voiture bloquée, téléportée sans fin). Voir ci-dessous.
- **Marina a des passages sur murs (2026-11-16, mesure sur la collision Unity, corrige « Marina n'en a pas besoin »)** :
  le tour roulé dans Blur2DubaiTest passe sur des surfaces quasi verticales (|normale y| 0,17-0,18, soit ~80°) dans
  le virage sud-ouest, jusqu'à **77 m** de haut (~70 m de parcours, vers x -1 207, z -602 et -1 184, -670), et
  ~40 m vers (-1 041 ; 29). Rayon vertical depuis les points du tracé : 75 / 337 points n'ont pas de sol à moins de
  6 m sous eux (dont le virage sud-ouest, aucun sol sous 35-72 m). C'est le **wallride / tunnel** des
  métadonnées d'IA du 4 novembre (nœuds 38-50). Unity y tient la voiture par sa gravité collée (`GravityBend`,
  outil d'uKER). **Blur 1 n'a pas cette gravité** (aucune trace dans le code source) : la voiture tombe, le jeu
  (`VLC_HandOfGod`) la remet sur la trajectoire (`E_HandOfGodResetType_AtSpeedOnSpline`), donc à nouveau sur le
  mur → boucle. Cause **Probable** de la téléportation en boucle (endroit exact non relevé en jeu).
- **Remise sur piste (code source, `VLC_HandOfGod.cpp`, Fort)** : déclenchée par voiture retournée, bloquée,
  dans le mauvais sens, en tonneaux, ou zone de remise du niveau ; remise **sur la spline d'IA** si les données
  d'IA existent, sinon au meilleur point de départ (`GetBestStartPosition`). Le suivi de route
  (`trackdata.cpp`) teste la hauteur (`minY` ≤ y ≤ `maxY` de chaque point) **sauf** sur les routes LOGIC, départ,
  arrivée et intermédiaires (2D). Map Builder écrit ligne IA = route -2,9 / +7,8 m, LOGIC et portes à hauteur de
  route (`gen_aid.HEIGHTS`). Le tracé Marina ne se croise pas lui-même en vue de dessus.

## Gravité collée aux murs : `natif/b2gravity` (2026-11-16, installé dans Blur_test, à essayer en jeu)
But : rouler sur les passages en paroi de Marina (virage sud-ouest jusqu'à 77 m) comme dans Blur2DubaiTest.
- **Code source (Fort)** : chaque voiture a **sa propre gravité**, `C_VehicleActor::m_GravityConstants.m_Gravity`,
  donnée à son corps physique par `SetExternalConstants` (`VehicleActor.cpp` l. 6911 et 5700) et **réécrite à chaque
  image** dans `C_VehicleActor::Update()` (l. 1585) à `(0, Vehicle.Gravity, 0)` ; `Vehicle.Gravity` = variable
  de réglage (`Debug::Float`, -9,8).
- **Dans notre `Blur.exe` (Confirmé par désassemblage)** : objet `Vehicle.Gravity` en `0x1126CC0`, valeur en
  **`0x1126CE4`** ; écriture dans `Update` à **`0x453BEF`** (35 octets : `movss xmm0,[0x1126CE4]` / `xorps xmm1,xmm1`
  / `movss [esi+0x7BC],xmm1` / `[esi+0x7C0],xmm0` / `[esi+0x7C4],xmm1`), suivie de `cmp [esi+0x2C4], ebp`
  (`m_VehicleIndex == 0`, l. 1587) : `esi` = l'acteur voiture, gravité en **+0x7BC / +0x7C0 / +0x7C4**. Autre lecture
  de la valeur en `0x447EC8` (copie locale, non touchée).
- **DLL** (`natif/b2gravity/b2gravity.c`, `build.bat` : Visual Studio 2026 x86, `/MT`) : chargée par le `d3d9.dll`
  d'AMAX depuis `amax\dlls` (il charge `.dll` et `.asi`). Au chargement, vérifie les 35 octets d'origine (sinon ne
  patche rien), les remplace par `call stub` + `nop` ; le stub garde tous les registres (généraux, drapeaux,
  `xmm0-7`) et rend `xmm0` = g, `xmm1` = 0 comme le code remplacé. Règle (comme `GravityBend` d'uKER) : voiture
  **dans la liste des véhicules de course**, **dans une zone** de `b2gravity.txt` et **> 13,9 m/s** (50 km/h) →
  gravité = |g| selon **−haut de la voiture** (ligne AY de la matrice à +0xD8) ; sinon `(0, g, 0)` comme le jeu.
  Journal `b2gravity.log` (patch, zones, entrées / sorties de zone par voiture).
- **Zones** (`b2gravity_zones.py`) : 33 581 positions de conduite Unity (tour + journaux de la route 4) ; « sur une
  paroi » = surface de collision la plus proche (≤ 3 m) à |normale y| < 0,6 **et** aucune surface plate à moins de
  3 m (exclut les tours collé aux murs pour mesurer les bords) ; regroupées par cases de 10 m, boîtes + 12 m,
  gardées si à moins de 40 m d'un tracé de Marina : **23 zones** (dont x -1 228..-951, y 6..112, z -751..-556 pour
  le virage sud-ouest), y décalé de -1,38 comme la map.
- **Remise sur piste** : `HandOfGodParameters.MinDotUp` (`rldatabase.bin`) = 0,45 (et -0,1 dans le 2e jeu) avec
  `FlippedTimer` 0,3 s → une voiture inclinée de plus de ~63° était remise en piste au bout de 0,3 s, même collée
  au mur. Mis à **0,0** dans Blur_test seulement (`b2gravity_install.py`, original gardé dans
  `blur_extracted\mods\b2gravity_backup`).
- **Non vérifié** : que l'acteur `esi` d'`Update` est bien l'objet de la liste des véhicules (même pointeur : si
  non, la DLL ne change rien, visible dans le journal) ; tenue réelle sur le mur (vitesse, adhérence, caméra) ;
  effets des zones au ras du sol (voiture inclinée après un choc) ; IA.
- **Retour en jeu de la 1re DLL (2026-11-16, utilisateur)** : la voiture monte sur la paroi mais reste « forcée à
  plat », sur deux roues. **Cause (Fort, code source + binaire)** : deux physiques. En l'air, `Car::EndFrame` fait
  intégrer le corps Gravity (qui applique `m_GravityConstants` : notre gravité marchait) ; au sol,
  `RacingPhysics::Car::EvaluateDerivative` (**`0x7D1FE4`**, `esi` = voiture + 0xC8) retire la gravité du corps
  (`ClearBodyFlags(E_Type_Apply_Gravity)`) et applique la sienne : `force += m_dd.externalForce`
  (**voiture + 0x1474**), `force.y -= masse (voiture + 0x1D4) × 9,81`, puis un appui constant
  `C = [voiture+0x740] × 9,81 × [[voiture+0x167C]+0x26C]` selon la verticale du monde vue en travers du cap.
  Voiture = `[acteur + 0x238]` (`m_pVehiclePhysics`). `externalForce` n'est réécrite qu'en l'air
  (`CopyFromGravity`). **2e DLL** : dans une zone, écrit `externalForce = m·g·(Y − haut) + C·(cd − haut)` (annule la
  gravité et l'appui du monde, les remet sous la voiture) ; remise à 0 à la sortie de zone. Journal ouvert en
  partage (`_fsopen`, lisible pendant la partie). À essayer.
- **Blur 2 a ce système (Fort, chaînes des `.xex` X360 du 31 août, 4 et 10 nov)** : type de surface `GravityBend`
  et `Vehicle.CeilingRidingControl.*` (« conduite au plafond ») : `MinSpeedThresholdMph`, `MaxSpeedThresholdMph`,
  `RaycastDistance`, `GravityBendScale`, `AngleExponent`, `GravityAccelerationMagnitude`,
  `ExtraArtificialGravityScale` (+ `UpsideDownDotProductThreshold`, données de voiture). L'outil d'uKER en reprend
  les noms (`GravityBendBit`, `rayHitGravityBend`…). Valeurs par défaut lues dans le code PowerPC du 10 nov
  (initialiseurs des variables, 3 flottants chargés : plage puis défaut, **lecture Probable**) : vitesse mini
  **40 mph**, maxi **70 mph**, `RaycastDistance` 1 (0..10), `ExtraArtificialGravityScale` 1 (0..10),
  `GravityBendScale` 1, `AngleExponent` 1 (..4). Pas de code source de Blur 2 (la fuite n'a de Kanzen que caméra et
  utilitaires) ; formule exacte à lire dans la fonction PowerPC qui utilise ces variables.
- **Lot 2 du décor (2026-11-16, installé dans Blur_test, à essayer en jeu : 263 modèles = 142 places Map Builder + 121 acteurs ajoutés, 58 modèles découpés DXT5, ~516 Mo de fichiers ; sortie `b2_dubai_marina_lot2`)** : faces doubles partout (les faces simples perdaient les objets
  en miroir et les barrières d'un seul plan vues de dos : barrière manquante, trous noirs au sol) ; textures à
  découpe (`_AlphaTest` du matériau Unity) dans des modèles à part, texture couleur en **DXT5** (`to_dxt5`, couleur
  étendue sous les trous) : le shader écrit couleur × alpha en passe opaque, d'où les trous noirs en DXT1 1 bit ;
  l'alpha des autres textures (masque de reflet des vitres) est ignoré ; **carte matériau** par modèle
  (`blurmodel_write.build(material=)`) : R / B de la `_MaterialTex` Blur 2 pour les matériaux à `_EnvironmentCube`
  (`REFLECT_DEFAULT` sans carte), G = 0 ; éclairage sans lightmap symétrique (|N·L|). `build()` par défaut inchangé
  octet pour octet (vérifié contre la version commitée).

## Bonus « Railgun » : le Bolt qui traverse tout (`natif/railgun`, 2026-11-16, installé dans Blur_test, à essayer en jeu)
Idée de l'utilisateur : un tir de précision unique, très rapide, longue portée, qui traverse murs et véhicules.
- **Un vrai 12e bonus est infaisable par les données (Fort, code source)** : partout le bonus est identifié par son
  énumération `E_PICKUP_TYPE` (réserve de la voiture, HUD, réseau, IA, sons, `GetNumShotsAwarded`…), et
  `RaceLogicCore::GetPickupType(enum)` rend le **premier** `PickupType` de cette énumération. Un `PickupType` cloné
  du Bolt (`Type` 3) serait donc ignoré (ou masquerait le Bolt). Ajouter une valeur à l'énumération = réécrire le
  jeu. Les sous-types libres du Bolt (`DoubleTap`, `ReversedDoubleTap`, `Mini`) ne sont déclenchés par rien
  (DoubleTap coupé, voir Projet D). **Prototype : le Bolt devient le Railgun** quand la DLL est chargée.
- **Données du Bolt (Confirmé, `pickups.bin`)** : `PickupType` #287 (`Type` Blindfire, Normal `@dd8a965a`,
  Reversed `@beb0b7ff`, Modified `@341a95f3`, ReversedModified `@9c82bee7`). `BlindfireBalancingData` du niveau
  Normal (#796) : Delay 0,1, Health 50, Radius 0,2, FallRate 1, HeightFromGround 0,3, **Speed 300 m/s**,
  DamageInflicted 50, WarningDistance 100, WarningDot 0,99. Le projectile ne lit **que le niveau Normal**
  (constructeur `C_PickupBlindfireProjectile` : `GetPickupType(BLINDFIRE)->mNormal->mBalancingData`), les dégâts
  aussi (`VLC_Damage::GetDamageInflicted`) ; le Reversed (Speed 50) ne sert qu'au `Delay`. Ni `rldatabase.bin` ni
  `amax.bin` n'ont de réglage du Bolt. Durée de vie : variable de réglage `Perks.Blindfire.LiveTime` = 10 s
  (objet `0x123C918`, valeur `0x123C93C`, lue dans `Update` `0xBE9F50`). **3 tirs codés en dur** (`GetNumShotsAwarded`).
- **Code (Confirmé, désassemblage capstone de notre `Blur.exe`, lecture seule ; noms d'après la fuite)** :

| Adresse | Rôle |
|---|---|
| `0xEE1578` / `0xEE15D8` | vtables `C_PickupBlindfireProjectile` / `…Reverse` (24 entrées, ne diffèrent qu'en [2] `PostDelayInitialise`) ; constructeur `0xBEE5D0` (écrit la vtable en `0xBEE5FA`, `push 3` = BLINDFIRE) |
| `0xBE9F50` | `C_PickupBlindfireProjectile::Update` (vtable [6]) |
| `0xBEC540` | `::Trigger(idx)` (vtable [18]) : `RegisterHit` (vtable [8]), `CheckLegalHit` `0xBABDA0`, `NinjaKill` ([14]), puis **`KillPickup(-1, HIT_VEHICLE)` en `0xBECB2A`** |
| `0xBA6AC0` | `C_PickupBase::KillPickup(byVehicle, cause)` (thiscall, `ret 8` ; `mKillPickup` = +0x24, cause = +0xEC) |
| `0xBE6200` | `C_PickupProjectile::CheckCollisions(oldPos, rayIdx)` (appelée par `UpdateCollisionBody` en `0xBE805D` / `0xBE806B`) |
| `0xBE4D10` | `CheckIsValidWallCollision` (abs(n·haut) < `Perks.Projectile.UpAngle` 0,5, valeur `0x123B8DC`), appelée en `0xBE6511` (rayon épais) et **`0xBE654B`** (rayon fin : décide l'explosion) |
| `0xBE4D90` | `CheckRebound` ; `CollideWithEnvironment` = vtable [20] (`0xBE2230`, `call [edx+0x50]` en `0xBE65AA`) |
| `0x4699F0` | `C_VehicleComponent_Pickups::GetNumShotsAwarded` (Bolt 3, sinon 1, + capacité de boss `AdditionalBlindfireShots` = 25) ; copies inlinées en `0x470858`, `0x47909A`, `0x47BE36` (« tirs = type » quand type = 3) |

- **Comportement d'origine (code source)** : le projectile suit le sol (rayon de 100 m vers le bas depuis +2 m,
  `AlignProjectileToGround`, descente limitée par `FallRate`) ; il meurt contre un **mur** (surface à abs(n.y) < 0,5
  vue par le rayon épais **et** par le rayon fin), sur un **véhicule** (`Trigger`), hors du monde (aucun sol), de
  vieillesse (10 s) ou contre un autre bonus plus fort que sa `Health`. Le « déjà touché » existe déjà par véhicule
  (`CheckCanHit` : `mVehiclesHitMajor`), donc un tir qui continue ne touche chaque voiture qu'une fois.
- **DLL `railgun.dll`** (`natif/railgun/railgun.c`, `build.bat` VS 2026 x86 `/MT`, chargée par le `d3d9.dll`
  d'AMAX depuis `amax\dlls`) : vérifie les octets d'origine des 6 sites (sinon ne patche **rien**), puis
  (1) `GetNumShotsAwarded` → `mov eax,1 ; ret 4` et les 3 copies inlinées → `nop` (le 1 posé juste avant reste) ;
  (2) `0xBECB2A` → appel d'un relais qui saute `KillPickup` si la vtable est celle du Bolt (il continue après
  une voiture) ; (3) `0xBE654B` → relais qui répond « pas un mur » pour le Bolt (pas d'explosion, le rayon de sol
  le repose derrière le mur). Autres projectiles intacts. Journal `railgun.log` (patchs, puis compteurs « voitures
  traversées » / « murs ignorés » toutes les 2 s).
- **Réglages (`railgun_install.py`, Blur_test seulement, original dans `blur_extracted\mods\railgun_backup`,
  `--remove` remet le Bolt)** : Speed 600 m/s (portée 6 km en 10 s), Radius 0,4, FallRate 2, DamageInflicted 150
  (les 3 tirs en un), Health 9999 (mines et projectiles ne l'arrêtent plus). Relecture : seul l'enregistrement #796 change.
- **Visuel** : icône, boule et impacts du Bolt réutilisés tels quels (même type). Un visuel propre passerait par
  les `SpecialFX` du niveau Normal (`RLBlindfireSpecialFX` : `ProjectileSpecialFX`, `HitEnvironmentSpecialFX`…).
- **Non vérifié / risques** : tout en jeu (voir Projet M) ; derrière un bâtiment le rayon de sol peut se poser sur
  un toit ou ne rien trouver (mort « hors du monde ») ; une seconde voiture dans le même pas de 10 m que la
  première n'est vue qu'au pas suivant (le rayon s'arrête au premier obstacle) ; les IA tirent aussi des Railguns ;
  le HUD affiche peut-être encore 3 crans ; la capacité de boss « tirs du Bolt en plus » ne donne plus rien.
- **Bonus de Blur 2 (2026-11-16, textes `.loc` et `.xex` du prototype, Fort)** : les types de `dubai.json`
  **Blindfire = Bolt** (« Bolt - Shoots three energy rounds… », `MP_BETA_SPLASHSCREEN_BLINDFIRE`) et **Bomb = Mine**
  (`CMN_BOMB` « mine ») sont les noms internes de Blur 1 (`BlindfireBalancingData`, `BombBalancingData` dans notre
  `Blur.exe`) ; Nitrous = Nitro. **Javelin** et **Icewall** sont nouveaux (absents de Blur 1 ;
  `kanzen\game\Game_Core\Pickups\Normal\PickupJavelin.cpp` / `PickupIcewall.cpp`) : Javelin vise une voiture
  (« Impaled », `ValidationDistAhead`, `TargetWidthMin/Max`, version arrière) ; Icewall crée un corps physique
  (`GracePeriod`, `LocalityRadius`, `IcewallEmpowerment`), modèles `icewall_thorn`, `icewall_init_burst`, texture
  `icewall_impact` dans le `root.pak` du 10 nov. Aucune icône ni son trouvés. Souvenir de l'utilisateur (non
  vérifié) : Icewall représenté par une étoile. Dans `pickups.bin` de Blur 1, `PickupType.Type` choisit le
  comportement codé (Bolt `0x4CF8489B` = 3).
- **Crash au chargement du lot 2 (2026-11-16, vidage `Blur.exe.10688.dmp`)** : `0xC0000005` en `Blur.exe+0x2D9EC5`
  (boucle sur un tableau : pointeur `[esi]` = **0**, compteur `0xFF595959`), pile `0x6E5F50` (chargement des
  modèles, même zone que le crash de Rio `0x6DB2EB`). Lecture : **allocation ratée, manque de mémoire (Probable)** :
  `Blur.exe` sans `LARGE_ADDRESS_AWARE` (2 Go), lot 2 = 263 modèles × ~2 Mo de textures (atlas 1 024, DXT5 pour
  58, carte matériau 1 024² partout) contre 193 × 0,7 Mo au lot 1 qui chargeait. En-têtes DXT5 identiques à ceux
  des modèles d'origine (`fence01` : longueur = 0x1C + données, mêmes champs). Correctifs : carte matériau 256²
  (`b2lit.MAT_SIZE`) et seulement sur les modèles qui ont une surface à reflet ; **`Blur_test\Blur.exe` passé en
  `LARGE_ADDRESS_AWARE`** (1 octet, `0x12E` : Characteristics 0x0103 → 0x0123 ; jusqu'à 4 Go sous Windows 64 bits ;
  original, SHA-1 `dcbd312a…` = celui d'AMAX, gardé dans `blur_extracted\mods\laa_backup\Blur.exe` ; le jeu installé
  n'est pas touché ; le fichier est en lecture seule, attribut remis). Le code n'est pas modifié : les adresses des
  DLL restent valables.
- **Vraie cause du crash du lot 2 (2026-11-16, Confirmé par mesure, corrige « manque de mémoire »)** : 2e crash
  **identique registre pour registre** avec `LARGE_ADDRESS_AWARE` (4 Go) → pas la mémoire. Le compteur `0xFF595959`
  = octets `59 59 59 FF` = une **couleur de sommet** (89, 89, 89, 255 : éclairage sans lightmap) lue comme un nombre.
  `to_dxt5` remplace la texture DXT1 par une DXT5 deux fois plus grande **après** l'assemblage : 1 024² × 11 mips en
  DXT1 = 699 064 o, **pas un multiple de 16** → tous les flux qui suivent décalés de 8 → données non alignées sur 16
  depuis `Scene` (même règle que le crash du 11/11). Mesure sur les modèles installés : **58 / 58 DXT5 désalignés,
  0 / 211 DXT1**. Correctif `blurmodel_write.realign` (appelé par `to_dxt5`) : remplissage de chaque flux recalculé
  (`_assemble`), données identiques, modèles déjà alignés inchangés. Les 58 modèles installés réalignés en place.
  Le passage en 4 Go et les cartes matériau 256² restent (marge).

### Railgun v2 : un vrai bonus à part, à la place du SuperShield (2026-11-16, construit, à installer et essayer en jeu)
Retour de l'utilisateur sur la v1 : « ça fonctionne » (journal : murs traversés). Demandes : délai avant le tir
≥ 1,5 s (plus que le Shunt), hitbox et visuel plus gros, dégâts dégressifs ×1,5 / ×1,0 / ×0,5 selon les murs et
voitures traversés, casser un bouclier, traverser mines, Shunts et « orbes », visuel blanc titane, nouveau symbole, son.
- **« Orbes » = le Bolt en français** (`common.loc`, hash 372392565 : en « BOLT », fr « ORBES » ; `hud.loc`
  3037711001 « Touché par Orbes »). **Confirmé.**
- **Le SuperShield est un bonus coupé mais câblé (Fort, code source + binaire)** : énumération 10, `PickupType`
  #652 (BaseProbability 0, `PickupSpecialFX` @162a5cac), niveau Normal #553 (uid `0x9B08F5FA`, Delay 0), entrée HUD
  `UiXtConfig.PerkDisplayParameters.superShield` (`ui.bin` #187 : texture 104, couleurs `!255 153 153 255`,
  nom 1665195695 = « SUPER SHIELD » / « SUPER BOUCLIER »), 1 tir (`GetNumShotsAwarded`), tir par le chemin normal
  (`FirePickup` → `CreatePickup`). Seuls obstacles : le tirage des bonus l'exclut en dur et l'IA ne connaît que les
  types 0 à 7 (`cPerkSkillUsage`, `m_IhavePerks[8]`). **Le Railgun prend sa place ; le Bolt redevient normal.**
- **Adresses (Confirmé, désassemblage)** :

| Adresse | Rôle |
|---|---|
| `0xB5B492` | `PickupPositionActor::SetRandomPickupType` : `cmp ebp,9` / **`cmp ebp,0Ah` (0xB5B497)** / `cmp ebp,8` → ignorer Stopwatch, SuperShield, Fan (`mov byte [esp+0x38],1` en 0xB5B4A1) |
| `0xBAAD50` | `C_PickupsManager::CreatePickup` ; switch sur le type en `0xBAADBA` (table `0xBAB5D8`, 11 entrées : Bolt [3] = `0xBAAF59`, SuperShield [10] = `0xBAB400`) ; switch Bolt par sous-type (table `0xBAB614`) ; pools `[ebp+0xA70]` |
| `0xBEE5D0` | constructeur `C_PickupBlindfireProjectile` (thiscall, 6 arguments, `ret 0x18`), appelé en `0xBAAF9F`, `0xBAB083` et par le constructeur du Bolt arrière en `0xBEED50` ; champs : `mRadius` +0x150, `mHeightFromGround` +0x154, `mSpeed` +0x158, `mFallRate` +0x15C, `mpBlindfireData` +0x56C, `mpBlindfireSFX` +0x570, `mAliveTime` +0x574 ; `C_PickupBase::mHealth` +0xB0 (constructeur de base `0xBA8DF0`, en `0xBA9192`) |
| `0xBE4E90` | constructeur `C_PickupShield` : acteur logique `mShieldTime` **+0xBC**, `mShieldHealth` **+0xC0** ; le bouclier meurt quand l'une des deux passe à 0 (`C_PickupShield::Update`) |
| `0xBAB870` | `C_PickupBase::RegisterHit` : acteur logique = `0xB915D0` (thiscall sur `[[0x11AA04C]+0xC90]+0x50`, index) ; composant bonus `[acteur+0x4C]`, `AttemptHitByPickup` = sa vtable +0x44 |
| `0xBA8CC0` | `C_PickupBase::GetDamageToApply` (dégâts contre mines / projectiles ; saute dans `GetDamageInflicted` du niveau Normal) |
| `0x47CC46` | réception `PickupPickedUp` : véhicule du message octet `[edi+8]`, type `[edi+0x14]`, composant `[esi+0x2C]` = index du véhicule ; `GetNumShotsAwarded` en `0x47CC60`, puis `HitPickUp` = vtable +0x58 |

- **DLL v2** (`natif/railgun/railgun.c`, réglages `railgun.txt`) : 11 sites vérifiés octet par octet (sinon rien) :
  tirage (SuperShield autorisé avec la probabilité `spawn`, 0,35) ; ramassage par une IA → Bolt ; entrée [10] de la
  table → drapeau « prochain Bolt = Railgun » puis cas Bolt (avant / arrière) ; constructeur du Bolt enveloppé (les 3
  appels) : un Railgun est mémorisé (32 au plus) et reçoit vitesse 600, rayon 0,8, hauteur 0,3, FallRate 2, santé 1e9 ;
  `Trigger` (entrée [18] des deux vtables) enveloppé : le `DamageInflicted` partagé du Bolt (`[+0x56C]+0x1C`) vaut
  50 × 1,5 / 1,0 / 0,5 (0, 1, 2+ obstacles traversés) **pendant l'appel seulement**, un coup est reconnu à l'octet
  +0xF0, puis bouclier cassé (`mShieldHealth` = 0 si `mShieldTime` > 0) ; `KillPickup` sauté (0xBECB2A) ; murs
  ignorés (0xBE654B), comptés une fois par 150 ms ; `GetDamageToApply` rend 9999 (mines, Shunts, Bolts détruits).
  **Hypothèse à vérifier en jeu** : les dégâts du véhicule sont calculés pendant `Trigger` (messages synchrones) ;
  sinon le Railgun ferait 50 partout.
- **Données (`railgun_install.py`)** : `pickups.bin` = Bolt d'origine, SuperShield Delay **1,5 s** (Shunt 0,5, Bolt
  0,1) ; `ui.bin` : couleurs HUD du SuperShield → `!232 236 242 255` (blanc titane ; chaîne de même longueur réécrite
  dans la zone chiffrée de l'enregistrement, seuls ces 2 champs changent) ; `common.loc` : « RAILGUN » (5 langues).
- **Son** : `railgun_fire.wav` fabriqué par l'installateur (charge qui monte pendant 1,5 s, puis claquement, coup
  sourd et résonance métallique), joué par la DLL (`PlaySound`) à la création du Railgun : pas de banque audio à
  modifier, seul le joueur en tire. Volume indépendant du réglage du jeu.
  **Son de l'utilisateur (2026-11-16, installé)** : `railgun_install.py --sound CHARGE TIR [IMPACT]` assemble
  `chargeCorvus.ogg` (1,67 s, début muet coupé → 1,5 s pile), `shootBeamPlasma.ogg` (crête 1,44 ramenée à 1) posé
  à 1,5 s, et le choc de son `blur_raygun_heavy_beam_final.wav` (repéré à 0,9 s) mêlé à −6 dB : 2,7 s, tir à 1,50 s.
  Sources et résultat dans `blur_extracted\mods\railgun_sounds` (hors du dépôt : sons tiers, les `core_assets`
  viennent sans doute de Mindustry, GPL 3) ; l'installateur prend ce fichier s'il existe, sinon le son synthétisé.
  **v2 installée dans Blur_test** (Bolt d'origine, SuperShield Delay 1,5).
  **Retouche demandée (2026-11-16, installée)** : délai **1,0 s** ; son = fin de `chargeCorvus` (1,0 s, −24 dB), puis à
  1,00 s le tir plasma (×0,7) + le **vrai tir du Shunt** du jeu, `ShuntFire` (boom puis descente, 2,3 s) + `ShuntFireLFE`
  (basses, 0,6 s, ×0,5), extraits de `root/audio/pickups.baf` par `blurbaf.py` (aussi `ShuntCharge`, `ShuntHitCar`,
  `ShuntHitWorld`…) : 3,3 s, boom −11 dB de 1,0 à 1,5 s, silence à 3,3 s. `--sound CHARGE COUCHE[:gain]...`.
  **Remix pour s'éloigner des originaux (2026-11-16, demandé)** : `--remix [NOM]` fabrique 3 variantes
  (`REMIXES`) : charge transposée (+4 / −3 / +2 demi-tons, façon bande), filtrée, modulée en anneau (porteuse qui
  monte), trémolo qui accélère, et fin « aspirée » par la queue du Shunt inversée et montée d'une quinte ; tir =
  `ShuntFire` transposé (−3 / −6 / +2), saturé (tanh), avec flanger / écho / phaser, `ShuntFireLFE` transposé, crépitement
  plasma, élargi en stéréo (retard Haas). **A_titane** installée ; B_lourd (plus grave, écho long, 4,6 s) et
  C_electrique (plus aigu, phaser, 3,2 s) à comparer.
  **Choix de l'utilisateur : A = tir avant, B = tir arrière, et tir arrière plus rapide (2026-11-16, installé)** :
  le relais du SuperShield dans `CreatePickup` lit la structure de création (`esi` : +4 sous-type, **2 = arrière** ;
  **+0x10 délai**, recopié dans le tampon en 0xBAB598) et y écrit `delay` 1,0 s (avant) ou `rear_delay` 0,5 s (arrière,
  tir défensif), réglables dans `railgun.txt` ; le sens est retenu pour le son : `railgun_fire.wav` (A, charge 1,0 s)
  ou `railgun_fire_rear.wav` (B, charge 0,5 s, le souffle inversé borné à la charge), fabriqués par l'installateur
  à partir de `railgun.txt`. `pickups.bin` redevient **identique à l'original** (le délai ne vient plus des données).
- **Pas encore fait** : projectile blanc et plus gros (il faudra cloner l'arbre d'effets du Bolt :
  `SpecialFX` @f6aba9fe → `AnimatedMeshSpecialFX` `models/perks/Blind_projectile_01.model`, `LightSpecialFX`
  (couleur), `FlareSpecialFX`, particules ; puis faire pointer `mpBlindfireSFX` +0x570 sur le clone) ; nouvelle icône
  (texture 104 du HUD, à localiser) ; visuel du bonus sur la piste (`PickupSpecialFX` du SuperShield).
- **Essai en jeu du lot 2 réaligné (2026-11-16)** : **charge** ; **reflets visibles** (cartes matériau) ; vitres
  toujours opaques (le matériau Blur 2 est un reflet, et aucun shader d'objet de Blur 1 connu ne mélange l'alpha) ;
  feuillages toujours « noirs ». Texture DXT5 des feuillages vérifiée hors jeu (décodée : feuilles vertes, trous
  alpha 0, couleur étendue) et éclairage des modèles découpés correct (couleurs médianes ×0,91) → les pixels
  transparents ne sont pas rejetés par `default_NB_NL` (sortie couleur × alpha = noir) ; le témoin `fence01`
  (`default_NB_NL_NM_NV`, même description de matériau à part le shader) découpait : le test alpha dépend du
  shader / de la passe (`E_BlendMode_SolidAlphaTest`, `FX::RenderFlags`), pas du fichier. Essai de shaders à faire.
- **Gravité v2 en jeu** : la DLL agit (voiture 0 reconnue dans la liste, entrées de zone à 165-236 km/h) mais
  « deux roues sur le mur » puis blocage : l'axe haut de la voiture reste presque vertical (y 0,8-1,0), donc une
  gravité selon −haut ne s'incline jamais. **v3** (comme le rayon de `CeilingRidingControl`) : `b2gravity.bin`
  (`b2gravity_zones.py`) = surfaces de collision des zones, un point tous les 1,5 m avec la normale de son
  triangle (275 k points, 6,6 Mo) ; la DLL prend le point le plus proche à moins de 4 m **du côté plancher** de la
  voiture (sinon plafonds de tunnel ou passerelles, normale -0,98 vue hors jeu), normale tournée vers la voiture ;
  gravité = |g| selon un mélange vertical → −normale, t = (mph − 40) / (70 − 40) (seuils Blur 2), même direction
  pour la compensation au sol. Vérifié hors jeu sur le tour roulé : normale 0,17-0,65 sur le mur du virage
  sud-ouest, 1,0 ailleurs, aucune normale négative.

### Effets visuels réutilisables pour le Railgun (2026-11-17, inventaire de `pickups.bin` et `dynamiceffects.bin`, Confirmé)
- Chaque niveau de bonus a ses effets (`SpecialFX` → composants `AnimatedMeshSpecialFX` = modèle animé,
  `LightSpecialFX` = lumière colorée, `FlareSpecialFX`, `ParticleSpecialFX` → `Particle_Event` de
  `dynamiceffects.bin`, `PostSpecialFX` = effet d'écran, `CameraSpecialFX` = secousse).
- **Orbe (Bolt)** : charge `Blind_build_01` ; projectile @f6aba9fe = `Blind_projectile_01.model` (la spirale) + lumière
  violette + halo `Barge_Flare` + **traînée `RearLightTrail`** (@c6dd8255 : 1 particule tous les 0,25 m, repère monde,
  vie **0,15 s**, taille 0,5, violet a 0,02, effet `LightTrail` : sprite `bigflare` additif, taille et alpha qui
  tombent à 0) ; impact = `Blindfire_hit_01` + `Blindfire_Pow_01` + étincelles `Perks_Impact_Sparks`,
  `bolted_particles_01`, éclats `Perks_Black_Bits_Small` + lumière rose.
- **Shunt** : charge @3b3b8c89 = `ShuntBuild2.model` + `PostSpecialFX` + secousse caméra + lumière rouge ; projectile =
  `ShuntProjectile1` + particules `Shield_Particles` + halo `Red_Flare` ; impact = `ShuntPow1/2`, `ShuntHit1`,
  `ShuntedBall1`, `ShuntRing1` (anneau) + `shunted_particles_02`.
- **Nitro arrière** : tir = `NitroReverseBlastRings.model` (anneaux de souffle). Nitro DoubleTap : `Rift2.model`.
- **SuperShield** (notre Railgun) : bonus sur la piste = `ShieldSuperPickup.model` + lumière gris bleuté ; impact
  véhicule = `BatteringRamKhan.model` + `Perks_Impact_Sparks`.
- Autres pistes : `Tracer_Effect` « Basic » (forme `BeamCapped`, texture `Tracer`, 0,1 × 10 m : un rayon, sans doute
  la visée laser du Bolt, `mLasersight` activé quand le Bolt est sélectionné) ; fumées blanches `tyre_smoke`,
  `Mine_Smoke`, `engine_smoke` (traînée qui s'efface lentement).

### Effets propres au Railgun (2026-11-17, installé dans Blur_test, à essayer en jeu)
- **Données (`railgun_fx.py`, auto-test `python railgun_fx.py`)** : un `PickupLevel` à lui (uid `0xFFFF2020`, copie
  octet par octet du niveau Normal du Bolt) accroché au champ **`Modified` du type SuperShield** (#652, seul
  enregistrement d'origine modifié) ; 16 enregistrements ajoutés dans `pickups.bin`, 3 dans `dynamiceffects.bin`
  (hashes `0xFFFF2001`… au-dessus de tous, ajoutés dans l'ordre) :
  - charge = copie de la charge du Shunt (`ShuntBuild2`, secousse caméra) avec les anneaux du Nitro arrière à la place
    de l'effet d'écran et une lumière blanc titane ;
  - éclair de tir = celui de l'orbe, en blanc ;
  - projectile = spirale de l'orbe + lumière blanche ×4 + **traînée lumineuse** (copie de `RearLightTrail` : vie
    0,15 → **2,5 s**, taille 0,5 → 1,2, une particule tous les 0,75 m, blanche ; son effet `LightTrail` copié avec des
    courbes taille / alpha qui baissent régulièrement au lieu de tomber d'un coup, visible jusqu'à 600 m) + **fumée
    blanche** (copie de la traînée `tyre_smoke` @eae1d391 : vie 2,5 s, taille 1,8, un nuage par mètre, sans vitesse
    héritée : elle reste sur la trajectoire) à la place du halo `Barge_Flare` ;
  - impact sur voiture = celui de l'orbe (Global) + **coque électrique et étincelles de la Shock** (External = vu par les
    autres, Local = vu par la victime), 3 lumières blanches, 2,5 s (2 s pour l'orbe, 4 s pour la Shock).
- **Code (Confirmé, désassemblage)** : `RLDatabase` en `0x1133220`, `GetPickupType(enum)` = `0x4811A0` (thiscall) ;
  `RLPickupType` : poignées `XtHandle` de 8 octets (table, id u16, décalage u16) : Normal +0xC, DoubleTap +0x14,
  Reversed +0x1C, ReversedDoubleTap +0x24, Mini +0x2C, **Modified +0x34**, ReverseModified +0x3C ; objet = `[table+8]` +
  décalage si l'id de la table = celui de la poignée. `RLPickupLevel` : `mBalancingData` +0x18, `mSpecialFX` +0x1C.
  `C_PickupBase::GetRLSubTypeLevel(sous-type)` = `0xBA8D00` (`ret 4`, charge et éclair de tir) ;
  `C_VehicleComponent_Pickups::GetRLSubTypeLevel(type, sous-type)` = `0x474170` (`ret 8`, effets d'impact, appelée
  pendant `Trigger` → `RegisterHitByPickup`).
- **DLL** : 13 sites. Le Railgun reçoit `mpBlindfireSFX` (+0x570) = effets du niveau Railgun (projectile, impacts) ;
  `GetRLSubTypeLevel` de base rend le niveau Railgun pour un Railgun ; celle des voitures le rend pour le type Bolt
  **pendant le `Trigger` d'un Railgun seulement**. L'adresse d'un Railgun est oubliée **avant** chaque construction de
  Bolt (mémoire recyclée). Sans niveau Railgun dans les données, les effets du Bolt restent (journal).
- **Pas encore fait** : couleur des modèles (spirale violette, coque bleue, charge rouge, anneaux verts : seules les
  lumières sont blanches), spirale plus grosse (copie du modèle), éclat sur les murs traversés, symbole.
- **Sons et mode test (2026-11-17, installés)** : `railgun.txt` `test 1` = chaque orbe ramassée par le joueur devient un
  Railgun (le tirage seul ne le donnait presque jamais avec « Random Power-ups : Off » : les emplacements gardent leur
  type). Fil audio de la DLL (MCI `mpegvideo` : volume gauche / droite, plusieurs sons à la fois ; le jeu ne fait que
  mettre en file) : **impacts** `railgun_hit_car.wav` (`blockExplodeElectricBig`) / `railgun_hit_wall.wav`
  (`blockExplodeElectric`), volume selon la distance à la voiture du joueur (`impact_range` 300 m ; point d'impact
  d'un mur = résultat du rayon fin +0x10) ; **son du projectile en vol** `railgun_loop.wav` (`beamPlasma`, avant) /
  `railgun_loop_rear.wav` (`beamPlasmaSmall`, arrière), en boucle tant que le Railgun vit, volume selon la distance
  (`loop_range` 400 m) et gauche / droite selon l'axe latéral de la voiture (+0xCC). Projectile (`C_PickupBase`,
  Confirmé par `Update` 0xBE9F50) : **+0x24 tué, +0x28 actif (après le délai), +0x80 position** (`mMatrix.AW`).
  Le craquement plasma du tir est facultatif (fichier retiré par l'utilisateur).

### Railgun v3 : retours du premier essai en jeu (2026-11-17, installé, à réessayer)
Essai de l'utilisateur (journal : 79 Railguns tirés, 37 voitures touchées, 40 murs traversés, aucun plantage).
- **Tir arrière « vers le ciel »** : le constructeur du Bolt arrière `0xBEED30` (5 arguments, `ret 0x14`, appelé en
  `0xBAAFDA`) appelle celui du Bolt puis **réécrit** `mpBlindfireData` (+0x56C, niveau Reversed : Speed 50), `mpBlindfireSFX`
  (+0x570), `mSpeed`, `mFallRate` (source `PickupBlindfireReverse.cpp`). Les réglages du Railgun sont maintenant reposés
  après lui (enveloppe en 0xBAAFDA) et +0x56C remis sur le niveau Normal du Bolt (là où les dégâts sont lus). Cause exacte
  de la montée : **à confirmer** par la nouvelle ligne du journal (déplacement en 0,3 s après le départ, y = hauteur).
- **IA** : une IA qui ramasse un Railgun reçoit un Bolt à **1 tir** (`GetNumShotsAwarded` court-circuité) et est « armée » ;
  son prochain Bolt passe par l'entrée [3] de la table de `CreatePickup` (`0xBAB5E4`, d'origine `0xBAAF59`) et devient un
  Railgun (délai, son, effets). L'IA vise avec sa logique d'orbe.
- **Sons** : mixeur maison sur 12 voix `waveOut` (fichiers chargés en mémoire au démarrage, 44,1 kHz 16 bits stéréo exigés),
  plus de MCI ni de `PlaySound` (qui coupait le tir précédent et ajoutait un retard) ; tir, impacts et boucles se superposent ;
  volume `(1 − d / portée)^0,6` et gauche / droite ; tir d'une IA entendu jusqu'à `fire_range` (400 m). Crêtes 0,8 → 0,95,
  charge ×1,5 plus forte dans le son de tir.
- **Dégâts** : 1,5 × 50 partout (`falloff 1.5 1.5 1.5`), à la demande de l'utilisateur.
- **Visuel** : la fumée blanche devient un **cœur de néon** (2e copie de la traînée de l'orbe : une particule tous les 0,2 m,
  taille 0,45, alpha 0,35, vie 2,5 s) ; animations de charge (anneaux du Nitro, `ShuntBuild2`) à **demi-vitesse**
  (`SpeedFactor` 0,5 des composants) pour couvrir le délai.
- **Hauteur de route** : le projectile suit déjà le sol comme l'orbe (même code) ; FallRate 2 à 600 m/s = même pente de
  descente par image que l'orbe (FallRate 1 à 300 m/s).
- **Vu en jeu** : le Railgun sur la piste s'affiche tantôt comme l'orbe (mode test : orbe ramassée puis changée), tantôt comme
  une **étoile** (`ShieldSuperPickup.model`, le vrai SuperShield) : motif à redessiner. Modèles toujours dans leurs couleurs.

### Railgun v4 : option LAN, tir arrière visible, mixeur logiciel (2026-11-17, installé, à essayer)
- **Option LAN (Confirmé dans le code, pas encore vu à l'écran)** : l'écran Power-up Options
  (`Screens\Multiplayer\Shared\MpCustomRacePowerups.lua`, archive BZUI) crée ses lignes par
  `CustomRace_SetupToggle(GUI.table_id, n°, texte, icône, "perk_icons")` (`MpCustomRaceHelper.lua` : clone `toggle_node`,
  `UIButtons.AddTableRow(table, nœud, n°)`), n° = `GUI.options` : powerups 1, respawn 2, random 3, bolt 4, shock 5, mine 6,
  nitro 7, barge 8, shield 9, shunt 10, repair 11 ; colonne de droite = Random, Shunt, Shield (4e place libre). À la sortie,
  `CustomRace_PowerupsTable` copie les choix dans `UIGlobals.CustomRaceSettings.powerups.{bolt…}` puis `Amax.SetupRace`.
  Plugin AMAX `amax\plugins\railgun\railgun.lua` (source `natif/railgun/railgun.lua`) : enveloppe
  `UIButtons.AddTableRow` (ajoute la ligne n° 12 « RAILGUN » juste après celle du Shield) et `Amax.SetupRace` (lit
  l'interrupteur, garde `powerups.railgun`) ; transmet le choix à la DLL par `package.loadlib("amax\dlls\railgun.dll",
  "railgun_on" | "railgun_off")` (fonctions exportées sans argument ; le chargeur ouvre `package` et pointe `cpath`
  vers `plugins\?.dll`). Off = le tirage ne donne plus de Railgun. Icône provisoire `perk_bolt`.
- **Tir arrière invisible** : le Bolt arrière du jeu n'inverse que l'axe avant (`0xBEEDE0` : AZ négatif, matrice miroir ;
  `PostDelayInitialise` reçoit un pointeur sur 4 lignes de 3 flottants AX, AY, AZ, AW). Le Railgun arrière est désormais
  un Bolt **avant** (sous-type remis à 0 dans la structure de création) tourné d'un demi-tour (AX et AZ négatifs) par
  l'entrée [2] de sa vtable (`0xEE1580`, d'origine `0xBEE6C0`).
- **Sons : cause probable des « bugs sonores »** : `waveOutSetVolume` règle le volume de toute l'application depuis Vista,
  donc aussi les sons du jeu. Remplacé par un **mixage logiciel** : une seule sortie `waveOut`, 3 tampons de 512 images
  (≈ 35 ms), 16 voix additionnées avec leur volume gauche / droite.
- **Orbes et Railgun séparés** : `test 0` (le mode test changeait les orbes ramassées en Railgun : d'où des tirs à
  0,5 de dégâts depuis une orbe, cause exacte non établie) ; le Railgun ne vient plus que de l'étoile.
- **Railgun seul activé : jamais sur la piste (2026-11-17, corrigé)**. Chaque emplacement de bonus a dans les données du niveau
  `ConstantShuffle` (+0xE3) et `ShuffleTypes` (+0x108) (`PickupPositionActor` l. 184-185 ; ce que Map Builder règle par
  emplacement : « seulement des Shunts ici », puis aléatoire). `SetRandomPickupType` le teste en `0xB5B4B8` avec
  **`test byte [edi+0x108], 1 << type`** : un seul octet, les types 8 et plus ne passent jamais (Fan, Stopwatch, SuperShield,
  donc notre Railgun). **Règle** : le Railgun peut sortir là où l'emplacement autorise l'orbe (bit 3) ; relais à la place du
  `mov eax, 1` en `0xB5B4AF`. Et quand l'interrupteur de la course perso est sur On, plus de tirage à 35 % : le Railgun
  pèse comme les autres bonus choisis. Journal : « filtered spawn draw(s) allowed it ».

### Railgun v5 : Railgun seul, sons sans doublons, tremblement au bon endroit, charge arrière (2026-11-17, installé)
Retours de l'utilisateur et de Md (clip) : son « boueux, déclenché plusieurs fois », volume de base trop fort, tremblement
pour tout le monde quand quelqu'un tire, Railgun introuvable seul, tir arrière absent du rétroviseur, charge arrière.
- **Railgun seul (Fort, code source)** : `CustomRace.cpp` met `levelState.mPickupsEnabled = false` quand aucun des 8 bonus
  d'origine n'est coché : plus aucun bonus sur la piste. Le plugin, dans ce cas, coche l'orbe et « bonus aléatoires » le temps
  de `Amax.SetupRace` (le menu garde le choix) et appelle `railgun_only` : la DLL refuse tout autre type au tirage
  (`0xB5B497`) et accepte le Railgun à **tous** les emplacements, filtres de carte compris (`0xB5B4AF`). En mode positions
  fixes, `SetRandomPickupTypeMpSetup` retire déjà les types interdits (probabilité 0) puis retire au sort.
- **Sons en double (Confirmé dans le code)** : le Railgun étant un Bolt, le jeu jouait aussi ses sons d'orbe (tir, vol, impact)
  sous les nôtres. `Audio::InterfaceController` (`0x111D1E8`) `::SendMessageToSubsystem` = **`0x535770`** (thiscall
  (sous-système, message, valeur, msg*), `ret 0x10` ; **9 = bonus**). La DLL écarte les messages du sous-système 9 dont les
  12 premiers mots contiennent l'identifiant d'un Railgun (`PickupCreationStruct` +0x14 = `mPickupId`, `C_PickupBase` +0x14
  = `mUniqueId`). Volume général des sons du Railgun : `volume` 0,7.
- **Tremblement (Confirmé dans les données)** : une entrée d'effet a 4 emplacements ; le Shunt range sa charge en **Local**
  (le tireur : secousse `CameraSpecialFX` + effet d'écran) / **External** (les autres : sans secousse) / **Internal**
  (vue intérieure) ; nous l'avions mise en Global (tout le monde). Charge du Railgun : Local = Internal = avec secousse,
  External = la secousse remplacée par la lumière blanche, Global = nul (`0xFFFFFFFF`).
- **Charge arrière** : 2e niveau du Railgun accroché à `SuperShield.ReversedModified` (poignée +0x3C) : charge arrière du
  Shunt (`ShuntBuildRev`, vitesse 4,375 pour ses 0,2 s → **1,75** pour nos 0,5 s), même Local / External. Délai arrière du
  Shunt d'origine : 0,2 s.
- **Rétroviseur** : à 600 m/s le tir arrière sort du champ en une ou deux images ; `rear_speed` 300 (celle de l'orbe).
- Reste : couleurs des modèles (spirale violette, coque bleue, charges rouges, anneaux verts), symbole sur la piste.

### Couleurs des effets : dans les animations `.cycle` (2026-11-17, Confirmé hors jeu, installé, à voir en jeu)
- Les modèles d'effets (`models/perks/*.model`) sont **gris** : textures DXT1 en niveaux de gris (saturation moyenne ≈ 1 sur
  255), couleurs de sommets blanches (`blurmesh`), pas de constante de couleur dans le matériau. Le modèle déclare un
  paramètre animé (`AnimatedParamRA` … `hlslShader18.Colour`, shaders `MeshEffectUVDistort.fx`, `MeshEffectDLayer.fx`) et
  la couleur est une piste de l'animation `animations/perks/<nom>.cycle` (`hlslShaderN.Colour`, `ColourFresnel`,
  `TL_Colour`) : **triplet RGB constant en float32 avant les courbes compressées**. Repérés : `shuntbuild2` 0x15E et
  `shuntbuildrev` 0x18B = (1 ; 0,3 ; 0,3) rouge ; `nitroreverseblastrings` 0x268 = (0,4 ; 1 ; 0,4) vert ; `shocked02` 0x225
  (0,36 ; 0,57 ; 1) et 0x22D (0,18 ; 0,48 ; 1) ; `shocksparks02` 0x291 / 0x29D ; `shocksparks03` 0x256 ; `blindfire_hit_01`
  0x1EC (0,57 ; 0,3 ; 1) ; `blindfire_pow_01` 0x2CD / 0x2D9 (violet, rose). Pas de piste de couleur dans
  `blind_projectile_01.cycle` (shader `biz_mb_lightGrafittiShader`, seulement `g_fTime`) : la spirale reste à étudier.
- **Railgun** : copies `animations/perks/railgun_<nom>.cycle` (couleur → blanc titane, même intensité maximale ;
  `railgun_fx.recolour_cycle`) et copies des enregistrements `AnimatedMeshSpecialFX` dont `AnimationFileName` pointe
  dessus (le modèle reste l'original) ; impact de l'orbe (Global) copié en blanc aussi (modèles + lumière). Les bonus
  d'origine gardent leurs couleurs.
- **Étouffement du son** des autres bonus : sans doute un effet des graphes audio du jeu (`finalsubmix` réagit aux
  tirs / impacts de chaque bonus, voir « Audio et musique ») déclenché par leurs messages au sous-système 9. Le Railgun
  n'en a pas : ses messages de Bolt sont retirés et nos sons passent hors du moteur audio du jeu.
- **Étouffement « comme le Shunt » (2026-11-17, installé, à essayer)** : graphes audio `finalsubmix.dat` (entrées
  `PerkShuntFireEventInput`, `PerkShuntHitEventInput`, `PerkBoltFireEventInput`… → `ShuntFireVolume`, `ShuntFireTimer`,
  `MusicMixerPerkDuckAmount`) et `finalperksubmix.dat` (`PerkShuntChargeEventInput` → `ShuntChargeFilterCutOff`,
  passe-bas pendant la charge). Ces noms ne sont pas dans l'exe : `PickupSubSystem.cpp` (`E_PickUpSubsystem_Fire`) crée
  l'entité audio du type de bonus et déclenche son action `PickupFire` ; c'est ce graphe-là qui joue le son **et**
  envoie l'événement au mixage final : pas d'étouffement du Shunt sans ses sons. Imitation : pendant la charge du
  **joueur**, le volume de toute l'application (`waveOutSetVolume` sur notre sortie, par application depuis Vista) descend
  jusqu'à 1 − `duck` (0,45) au tir, y reste 0,3 s puis remonte en `duck_release` (1 s) ; nos sons sont multipliés
  d'autant (genou doux au-dessus de 0,8). Pas de passe-bas (volume seulement).
- **Charge arrière** : anneaux du Nitro arrière (blancs) à la place de l'effet d'écran, vitesse 1,0 pour les 0,5 s,
  avec `ShuntBuildRev`.
- **v7 (2026-11-17, installé)** : (1) « Railgun seul » laissait des orbes : le tirage à 35 % s'appliquait encore en mode
  seul, 65 % des tirages n'avaient alors aucun type accepté et l'emplacement gardait une orbe ; plus de tirage dès que
  l'interrupteur est sur On. (2) Son de tir : seulement pour le Railgun du joueur (chacun n'entend que le sien). (3)
  Grésillements : mixeur à 4 tampons de 1024 images (~90 ms, plus de tampon vide quand le jeu est chargé), fil audio en
  priorité haute, gain de chaque voix interpolé sur un tampon (plus de clic au départ, au mouvement ni à l'arrêt d'une
  voix) ; boucles du projectile rendues continues (60 ms de fin fondus dans le début). (4) Tir arrière : la classe avant
  le fait partir du point de tir avant ; décalé de `rear_offset` (4,5 m) vers l'arrière avant le demi-tour. L'orbe
  arrière du jeu (`@e2afbeba`, maillage `@d016c65a`) n'a pas de traînée et n'exclut pas le rétroviseur ; visibilité au
  rétroviseur toujours à confirmer.
- **v8 : orbes en mode « Railgun seul » (2026-11-18, Confirmé dans le code et le binaire, installé, à essayer)**. Cause :
  `PickupPositionActor::GenerateNextPickupType` (**`0xB52D40`**, appelée par `GrantPickup` en `0xB52FB3` quand
  `mPerksRespawnRandomType`) tire un type puis **échange** `mPickupType` (**+0x1C0**) et `mNextPickupType` (**+0x1C4**).
  `mNextPickupType` reçoit le type de la carte à l'initialisation (l. 333 : orbe là où la carte en met une, NONE là où le
  type est coupé) et `SetRandomPickupTypeMpSetup` (tirage au départ) ne change que `mPickupType` : après le premier
  ramassage, chaque emplacement « orbe » de la carte remontrait **une** orbe (vraie orbe, le plugin coche l'orbe en
  coulisse). `SetRandomPickupType` = **`0xB5B2A0`** (virtuelle, vtable `0xECA020` +0x4C, `ret 8`). Correctif : en mode seul,
  les deux lectures de +0x1C4 rendent 10 (hôte `0xB52D85`, client réseau `0xB52D5C` ; drapeaux gardés, testés en `0xB52D97`).
- **Essai de la v3.1 (2026-11-17, journal par lancement)** : la gravité suit bien la paroi du virage sud-ouest
  jusqu'à 112 m (normale x ≈ 0,9 à 60-100 m), mais la voiture ne pivote pas (haut y ≈ 0,8 : deux roues) et la gravité
  saute par moments (à 47 m : x +4,5 au lieu de −6, surface voisine prise pour la paroi) ; boucle de remises en piste
  au pied du mur (−1 175 ; −648), voiture replacée à 107 km/h puis ralentie à 83. **Bug trouvé (Confirmé par
  désassemblage)** : dans `EvaluateDerivative`, `[esi+0x13A0]` est ajouté à la **force** (`[edi+0x24]`, là où la
  gravité est retirée) et `[esi+0x13AC]` au **couple** (`[edi+0xC]`) : `externalForce` = **voiture + 0x1468**,
  `externalTorque` = voiture + 0x1474. Les v2 / v3 écrivaient la compensation dans le **couple** (rotations folles au
  lieu d'une poussée vers le mur). **v3.2** : force en +0x1468, couple remis à 0 en sortie de zone, normale = moyenne
  des points à moins de 3 m de plus que le plus proche (pondérée, surfaces en désaccord écartées) puis lissée dans le
  temps (75 % de la précédente). À essayer.
- **Bonus de Marina à leur place (2026-11-17, `b2pickups.py`, appelé par `make_b2_map`)** : les deux listes de Map
  Builder (`699ADE84` solo, `73B55A31` multi, 109 `PickupPosition` chacune) réécrites par `gen_actorpack.place_pickups`
  aux **positions 3D officielles** (`dubai.json`, axes Unity → (−x, y, −z), y + 1 − 2,38), cap du tracé le plus proche,
  types : Blindfire → Bolt, Bomb → Mine, Nitrous → Nitro, **Javelin et Icewall → Railgun** (type SuperShield
  `0xB85C8D7A`, référence externe insérée triée). Marina : **41 bonus**, 41 places distinctes (avant : projetés au centre
  de la route de Map Builder, types en rotation, jusqu'à 8 au même endroit), dont 8 railguns. Appliqué à la map
  installée et à la sortie `b2_dubai_marina_lot2` (`.bak` gardé).
- **Gravité v4 : gravité de Blur 1 remplacée à la source (2026-11-17, demande de l'utilisateur ; installée, à
  essayer)**. Essai v3.2 : gravité presque horizontale sur la paroi, mais haut de la voiture bloqué vers y ≈ 0,8 (deux
  roues). Le code de course ne limite pas l'inclinaison (`RigidBody::ConstrainAxisY` / `ConstrainAxisRotationY`
  existent mais ne sont appelés nulle part ; `TumblingDetection` 0,85 ne fait que détecter) : la verticale du monde
  n'entre que par la gravité et l'appui constant. Sites (Confirmé, désassemblage) :
  - **au sol** : `ApplyGravity` inline dans `EvaluateDerivative`, **102 octets en `0x7D202C`..`0x7D2092`** (esi =
    voiture + 0xC8, edi = dérivée, force à +0x24, masse esi+0x10C, constante 9,81 en `0xEAD3D0`), précédé des tests
    `[0x10DA247]` / `[esi+0x1550]` (gardés) → `call` vers notre fonction + `jmp 0x7D2092` : force += masse × gravité
    propre à la voiture (celle écrite dans l'acteur ; hors zone exactement (0, −9,81, 0)) ;
  - **au décollage** : `Car::EndFrame` → `AddForce(masse × (0, −1, 0) × 9,81)` sur le corps Gravity (`call 0x48B4E0`
    en **`0x7C5272`**, thiscall, `ret 4` ; constantes `0xE727DC` = −0, `0xE646A4` = −1) → sauté pour une voiture dont
    la gravité est courbée ;
  - la force externe ne corrige plus que l'appui constant (C·(cd + d)).
  Octets d'origine vérifiés avant chaque patch (sinon rien n'est modifié).
- **Essai v4 (2026-11-18) : toujours deux roues et voiture « accrochée » au mur** (journal : virage sud-ouest, gravité
  presque horizontale, haut de la voiture figé vers (0,42 ; 0,75 ; 0,50) pendant toute la montée). **Cause trouvée
  dans la source (Fort, à confirmer dans l'exe)** : Blur 1 empêche **activement** de rouler sur les murs, à deux
  endroits qui ne dépendent pas de la gravité :
  1. **Roues** (`Car::CreateGravityCache`, `racingphysics/.../Car/car.cpp:597-627`) : les triangles où les roues
     peuvent se poser sont pris selon la **verticale du monde** (`normal = −Y`, `maxCosAngle = −0,25` → seulement
     n.y > 0,25, pente < ~75°). Un mur plus raide **n'est jamais un sol pour les roues** : les roues du bas restent
     sur la route, la caisse frotte le mur (= deux roues). Un mode prévu mais jamais branché existe :
     **`m_bEnableWallRiding`** (`Car::EnableWallRiding(bool)`, `car.cpp:941`, faux par défaut, aucun appelant) → la
     recherche se fait alors selon **−haut de la voiture**.
  2. **Contacts caisse / décor** (`C_RaceLogicLayer::ProcessCollisions`, `RaceLogicLayer.cpp:2433-2490`, « WallRiding
     Fix2 », `Vehicle.GamePhysicsMechanics.WallRiding.EnableFix2` = vrai) : tout contact avec |n.y| < 0,25
     (`NormalDotUpThreshold2`) devient un **mur** : matériau `Anisotropic_Wall` (ou `Anisotropic_ZeroY` en l'air),
     pénétration mini 0,05, normale ramenée à l'horizontale de la voiture si haut.y > 0,866, et **freinage**
     `vitesse × 450 (WallDragCoefficient) × échelle × courbe WallRidingSystem(mph)` (`RaceLogicLayer.cpp:2584-2599`)
     → l'« accroche ».
- **Gravité v5 (2026-11-18, installée dans Blur_test, à essayer)** : les deux verrous levés pendant qu'une voiture
  est courbée. Adresses (Confirmé, désassemblage de l'exe AMAX 1.2) :
  - **`m_bEnableWallRiding` = `Car + 0x12D5`** (`Car` = [acteur + 0x238]) : écrit seulement par
    `Car::EnableWallRiding` (`0x7BFA00` : `mov [ecx+0x12D5], al`), lu par `CreateGravityCache` en `0x7BFECD`
    (`cmp byte [esi+0x12D5]` → −`AxisY` de la voiture par l'appel virtuel +0x4C, sinon `0xE727DC`). Voisins
    trouvés dans le constructeur `Car::Car` (fin en `0x7D26BF`) : `m_copyMassVariablesToGravity` +0x12D4,
    `m_dd.noNetworkJumpCounter` +0x160C, `bNetworkJumpedThisFrame` +0x1610, **`m_dd.m_UsePhysicsGravity` +0x1618**
    (c'est le `[esi+0x1550]` gardé par la v4, esi = Car + 0xC8), `m_OverrideSteps` +0x161C, `m_OverrideIntegrationMethod`
    +0x1620.
  - **Fix2 = octet `0x1212A84`** (objet `Debug::Bool` `0x1212A60` + 0x24, comme `0x1127CF4` du coup de
    pouce en l'air), lu par `ProcessCollisions` en `0xB99AC3`. `WallDragCoefficient` = flottant `0x1212DEC`.
  - DLL : `car_wallride` met `Car + 0x12D5` à 1 tant que la voiture est courbée (0 sinon), journal « wheels:
    ground along car -up / world -Y » ; Fix2 coupé (comme le coup de pouce en l'air) tant qu'**une** voiture est
    courbée, remis ensuite. Ancienne DLL gardée : `amax\dlls\b2gravity_v4.dll.bak`.
  - Limite connue : Fix2 est global (toutes les voitures frottent normalement les murs pendant ce temps).
- **Essai v5 (2026-11-18)** : nette amélioration (on contrôle la montée et la descente sur le mur), mais toujours
  deux roues. Journal : gravité bien horizontale sur la paroi (−9,7 ; 0 ; −1,3), roues « car −up », mais le haut de la
  voiture reste à ~30-40° (y 0,74-0,87) au lieu de ~85°. Explication : les roues ne cherchent le sol que **sous**
  la voiture (2 m selon −haut) ; le mur est **à côté**, rien ne fait tourner la voiture vers lui.
- **Gravité v6 (2026-11-18, installée, à essayer)** : couple d'alignement écrit dans `m_dd.externalTorque`
  (Car + 0x1474, ajouté au couple de la dérivée, `car.cpp:723`) tant que la voiture est courbée :
  `t × m × 9,81 × (align × (haut ∧ n) − damp × ω)`, ω = rotation du haut entre deux images (horloge QPC),
  n = normale lissée de la surface. Réglages dans `b2gravity.txt` : `align 1.5`, `damp 0.6` (≈ amortissement
  critique pour une inertie de roulis ~ m × 0,8 m², à régler en jeu). Le journal d'état affiche aussi `n` et le
  couple. Remis à 0 à la sortie (comme avant). Ancienne DLL : `b2gravity_v5.dll.bak`.
- **Essai v6 (2026-11-18)** : quatre roues sur le mur possibles **à basse vitesse** ; au-dessus, « le jeu force à
  être plat ». Journal : sous 40 mph (t = 0, rien d'appliqué) la voiture tient ~60° (haut.y 0,47-0,55) ; au-dessus,
  malgré 11-13 kN·m de couple, haut.y reste à 0,75-0,86. Cause probable : l'**appui aérodynamique** de Blur 1
  (`car.cpp:731-737`), `−AxisY × m × 9,81 × f(vitesse)` tant qu'une roue avant touche, qui croît avec la vitesse et
  plaque la voiture sur ses deux roues (Fort, déduit du code et du journal).
  Exe (Confirmé) : `f` = `Car::CalculateSpeedDependentDownforceFactor` **`0x7C2F00`** (thiscall, sans argument, ne
  lit que la voiture, résultat dans st0, `ret`) ; appelée en `0x7D20DD` ; masse utilisée = `[Car + 0x740]`
  (`0x7D20B1`). `m_step` commence à Car + 0x12D8.
- **Gravité v7 (2026-11-18, installée, à essayer)** : la DLL appelle `0x7C2F00` et ajoute à `externalForce`
  `F × (haut − press × n)` (F = m × 9,81 × f × t) : l'appui est retourné vers la surface, un « aimant » qui croît avec
  la vitesse. Réglage `press 1` dans `b2gravity.txt` (0 = comme le jeu). Journal d'état : `press … N`. Limite :
  compensé aussi quand les roues avant décollent (le jeu ne l'applique alors pas). Ancienne DLL : `b2gravity_v6.dll.bak`.
- **Essai v7 (2026-11-18)** : pas d'évolution ; rupture nette vers **20 mph** : en dessous la voiture monte sur le mur
  (journal : 15-30 km/h, haut.y 0,28-0,33, ~73°) **sans aucune aide de la DLL** (« too slow ») ; au-dessus le jeu la
  redresse (deux roues). Or la DLL n'agissait qu'au-dessus de 40 mph (t) : entre 20 et 40 mph, l'anti-mur d'origine
  (Fix2 + roues selon −Y du monde) était encore actif. Le seuil de 20 mph vient sans doute de la courbe
  `WallRidingSystem` (freinage de Fix2 selon les mph, données de course) — non lue (Plausible).
- **Gravité v8 (2026-11-18, installée, à essayer)** : dans une zone, sur une surface et au-dessus de 1 m/s, Fix2 coupé
  et roues « car −up » **à toute vitesse** (`wallon[]`) ; gravité / couple / appui progressifs entre `mph_min 15` et
  `mph_max 35` (réglables dans `b2gravity.txt`, avant 40 / 70 de Blur 2). Ancienne DLL : `b2gravity_v7.dll.bak`.
- **Essai v8 (2026-11-18) : la tenue sur le mur à haute vitesse fonctionne ; c'est l'entrée qui échoue (Confirmé,
  journal)**. Monté sur le mur à 26 km/h (haut ≈ normale), puis Nitro : à 153-170 km/h la voiture **reste collée**,
  haut.y 0,12-0,27, aligné à ±0,05 sur la normale (n.y 0,17-0,33), couple faible (1,5-4 kN·m), appui redirigé 12 kN.
  Le seul échec est le **passage route → mur** au-dessus de ~20 mph.
- **Cause : le raccord de la surface de collision est trop serré (Fort, `b2gravity.bin`)**. Coupes du premier mur
  (z = 320 / 380 / 440) : sol à y ≈ 2, plateau à y ≈ 15-17, banquette à ~35° (n.y 0,82-0,87), puis paroi presque
  verticale (n.y 0,0-0,2) ; le passage de ~35° à ~80° se fait sur **2 à 5 m**. Pour suivre une courbe de rayon
  R ≈ 4 m, il faut une accélération v²/R : à 25 km/h ≈ 1,2 g (ça passe), à 180 km/h ≈ 64 g (impossible pour les
  ressorts : la voiture tape le raccord et reste à l'angle de la banquette, deux roues). Le seuil observé (~20 mph =
  9 m/s → v²/R ≈ 2 g) colle. Unity (Blur 2) franchit ce raccord avec son rayon `CeilingRidingControl` qui réoriente
  la voiture, pas par le contact physique.
  Pistes : (a) adoucir le raccord dans la collision générée (congé de grand rayon) ; (b) dans la DLL, réorienter la
  voiture et sa vitesse d'après la normale **devant** elle (comme le rayon de Blur 2) — offsets du corps à trouver.
- **Gravité v9 « rail » (2026-11-18, piste b retenue, installée, à essayer)** : normale lue **devant** la voiture
  (à `vitesse × ahead`, 2-15 m, `ahead 0.15` s), puis sur le corps `RacingPhysics::Car` : haut tourné vers cette
  normale (au plus `turn 4` rad/s × t, les trois lignes d'axes tournées ensemble) et part de la vitesse qui entre
  dans la surface couchée le long d'elle (norme gardée, quantité de mouvement = masse × vitesse réécrite).
  Corps (Plausible, **vérifié en jeu par la DLL avant toute écriture**) : lignes AX/AY/AZ de 16 octets à
  Car + 0xC8 / 0xD8 / 0xE8 (AZ lue par `0x7C2F00`), vitesse Car + 0x138 (lue par `0x7C2F00`), quantité de
  mouvement Car + 0x118 (ordre de la source `momentum, angularMomentum, velocity`). Contrôle au premier passage à
  plus de 8 m/s : haut ≈ haut de l'acteur (+0xD8), vitesse ≈ vitesse de l'acteur (+0x13C), quantité de
  mouvement ≈ masse × vitesse ; journal `rail: layout OK / MISMATCH`. Le calcul statique laissait un doute de
  0x10 (taille de `Axis::Point3_D` avec ses doubles). `turn 0` coupe le rail. Ancienne DLL : `b2gravity_v8.dll.bak`.
- **Essai v9 (2026-11-18)** : `rail: layout MISMATCH, rail off (up dot -0.027, velocity diff 0.07 of 25.4 m/s,
  momentum diff inf)` → **vitesse confirmée à Car + 0x138**, mais Car + 0xD8 n'est pas l'axe haut et Car + 0x118
  n'est pas la quantité de mouvement : le rail n'a rien écrit. L'utilisateur : redressement à partir de 20 mph,
  parfois si brutal que la voiture fait un salto et finit sur le toit.
- **CAUSE DU REDRESSEMENT À 20 MPH TROUVÉE (Confirmé : source + exe)** : `C_VehicleActor` attache chaque voiture au
  monde statique par une **contrainte Gravity `RotationalLimit`** (`VehicleActor.cpp:6963-6972`, si `g_ConstraintCar`) :
  roulis et tangage limités à **±`Vehicle.ConstraintCarAngle` = 30°** (lacet libre, ordre ZXY). C'est l'angle où la
  voiture restait bloquée depuis la v4 (haut.y ≈ 0,866 = cos 30°). `UpdateConstraint` (`VehicleActor.cpp:1354-1399`,
  exe **`0x436DB3`**) : échelle 0 si vitesse < **`Constraint.LowSpeedThreshold` = 10 m/s (22 mph)**, ou si
  `m_FakeVehiclePhysics` / `m_ConstraintFatallyDamaged` / `m_HeavyCollision` ; échelle 1 après
  **`ConstraintTimeOnGround` = 2 s** avec ≥ 2 roues au sol. Quand elle revient alors que la voiture penche plus de 30°,
  le solveur la ramène d'un coup : **le salto**. Explique aussi le Nitro (contrainte encore coupée après la montée lente).
  Exe : objets `Debug::Float` `LowSpeedThreshold` `0x1127950` (valeur `0x1127974`), `ConstraintTimeOnGround`
  `0x11278F0` (valeur `0x1127914`), `ConstraintCarAngle` `0x1124A80` (valeur `+0x24`) ; acteur : `m_pConstraint`
  +0x220 (échelle à contrainte +0x40, `SetScale` = vtable +8), `m_GroundedTimer` +0x224,
  `m_ConstraintFatallyDamaged` +0x376, **`m_HeavyCollision` +0x377** (lu seulement en `0x436E1E`, effacé en
  `0x436E4E`, initialisé en `0x452CAD`).
- **Gravité v10 (2026-11-18, installée, à essayer)** : `m_HeavyCollision` = 1 à chaque image tant que la voiture est
  sur une surface de zone → le jeu coupe lui-même la contrainte (échelle 0, chronomètre à 0). Journal
  « 30 deg tilt constraint held off / left to the game ». Après la sortie, le jeu la remet après 2 s au sol.
  Ancienne DLL : `b2gravity_v9.dll.bak`.
- **Essai v10 (2026-11-18) : LE ROULAGE SUR LES MURS MARCHE dans Blur 1 (Confirmé, en jeu)** — « très prototype »,
  transition route → mur pas lisse. Ce qui fait coller, ensemble (chaque pièce seule ne suffisait pas) :
  1. gravité de la voiture tournée vers −normale de la surface, remplacée à la source (v4 : `0x7D202C`, `0x7C5272`) ;
  2. roues qui cherchent le sol sous la voiture, `m_bEnableWallRiding` Car + 0x12D5 (v5) ;
  3. anti-mur des contacts « Fix2 » coupé, octet `0x1212A84` (v5, dès 1 m/s en v8) ;
  4. couple d'alignement sur la normale (v6) et appui aérodynamique retourné vers le mur (v7, `0x7C2F00`) ;
  5. **contrainte de rotation ±30° coupée** (v10, `m_HeavyCollision`) — le dernier verrou, celui du « deux roues ».
  L'hypothèse du raccord trop serré (essai v8) était fausse : c'était la contrainte. À faire : transition plus douce,
  DLL liée à la carte (aujourd'hui zones et `b2gravity.bin` de Marina actifs sur toutes les cartes, en coordonnées
  du monde), essais avec les IA (tracés, zones de réapparition, zones roulables).
- **Gravité v11 (2026-11-18, compilée, à installer quand Blur est fermé)** : zones liées à la carte. Ligne
  `start -435 473 60` (grille officielle de Marina, rayon 60 m) : après un chargement (première vue ou saut de plus
  de 300 m), la DLL attend que la voiture du joueur soit immobile et n'arme les zones que si elle est à moins de 60 m
  de ce point ; journal « map check: … zones ARMED / off (other map) ». Sans ligne `start` : comportement d'avant.
  Une seule carte par copie de la DLL (fichiers par carte quand une 2e route de Dubaï sera portée).
  **Installée** le 2026-11-18 (12 h 18).

## Atlas 3D de Dubaï (2026-11-18, `b2viewer.py` + `viewer/dubai/index.html`, publié en artifact)
- `b2viewer.py` lit les 29 MeshCollider de Blur2DubaiTest (`b2collision.colliders`, axes du jeu) et classe les
  triangles : **noms réels** `physics_main_part_NNN_<suffixe>_collision` / `physics_route_N_part_000_<suffixe>_collision`
  (suffixes `17f` route, `8017f` autre roulable, `15d` murs, `5d` / `15f` / `20000` autres). Roulables séparés par la
  normale : route (n.y ≥ 0,5), **raides** (|n.y| < 0,5, candidats murs), **face vers le bas** (n.y ≤ −0,5 : dessous de
  pont **ou** haut de looping, le sens des faces Unity n'est pas fiable). Allègement par regroupement de sommets
  (grille 1 m) : route 137 562 triangles, raides 56 659, vers le bas 33 232, murs 39 969, barrières des routes 1-4
  392 / 174 / 60 / 4 342. Sortie `viewer/dubai/dubai.bin` (Int16 xyz en dm autour du centre (−608 ; 255 ; −106),
  Uint32 index) + `.b64.txt` (même chose en base64 : les artifacts ne servent pas de binaire) + `dubai.json`
  (couches, tours roulés, grilles officielles, zones de gravité). Données régénérées, non versionnées.
- Circuits : les 4 routes ont un tour roulé (Business Bay 3,89 km, Dubai Island 3,15, Construction 3,59,
  Marina 3,55). Pas de tracé « supposé » à faire pour Dubaï ; une ville sans tour demandera le couloir entre ses
  barrières `physics_route_N`.
- Page : vue 3D (three.js 0.147), choix du circuit (cadrage + barrières de la route), profil de hauteur, nombre de
  triangles raides et vers le bas à moins de 15 m du tour (repère murs / looping), couches à afficher.

## Business Bay (Dubaï route 1, le looping) pour Blur 1 (2026-11-18, construite, installation en attente)
- **Le tour roulé au looping** (`lap_route1_business_bay.csv`, t 526-534) : entrée vers (418 ; −694) en roulant vers
  −x, montée de 12 à 182 m en 2,5 s (jusqu'à 453 km/h), **décrochage en haut** (66 km/h en (458 ; 182 ; −725)),
  chute presque verticale sur la descente du looping, sortie par une voie décalée de ~25 m (z ≈ −665) toujours vers
  −x : looping en tire-bouchon. Le tour ne décrit donc pas la boucle entière.
- **Tracé `blur2_aid/dubai/dubai_route1_trace.json`** (nouveau) : tour rééchantillonné à 12 m (325 points), la plage
  du looping (points 240-263, jusqu'à 179 m) remplacée par une ligne au sol de (427 ; 13 ; −701) à (366 ; 17 ; −634)
  → 308 points, h max 82 m. Sinon Map Builder ferait une rampe de 180 m dans le looping ; la boucle vient de la
  collision Unity. Risque : la ligne IA / le tube de course restent au sol, la voiture est à 170 m au-dessus en
  haut de la boucle (~2,5 s) alors que `HandOfGodParameters.OffSplineTimer` = 1,5 s → réapparition possible.
- **Build** (`make_b2_map --decor --track`, même commande que l'éditeur, sortie
  `blur_extracted\mods\b2_dubai_business_bay`, journal `build.log`) : 154 fichiers, 102 modèles de décor dans 111
  places, collision Unity 89 064 triangles (≤ 150 m du tour) → 350 objets, `level.levelphysics` 4,8 Mo ; 44 bonus ;
  départ `start_m` 3 650. **Bug corrigé** : 1er essai en échec au décor (`No module named 'BlurImportExport'`) :
  `paths.py` de Map Builder lu par `cpmodel` (via `b2lit`) avant que `blurmodel_write` ne pose `BMB_INSTALLED=1`
  → `make_b2_map.py` pose `BMB_GAME` / `BMB_INSTALLED` dès son chargement.
- **Zones de gravité** (`b2gravity_zones.py --route 1`, généralisé : tour `lap_routeN_*.csv`, tracé
  `dubai_routeN_trace.json`, et **position « sous une surface »** = surface la plus proche à moins de 3 m et
  au-dessus de la voiture, sans test de sol, pour le haut du looping) : 29 zones, 141 851 points de surface, décalage
  y −0,82 ; zone du looping x 413..543, y −34..216, z −766..−637. Fichiers `natif/b2gravity/business_bay/b2gravity.txt`
  / `.bin` avec les réglages de Marina et `start 90 -174 60`. Les fichiers de `natif/b2gravity/` restent ceux de
  Marina. Une seule map par emplacement `flat_earth` : installer Business Bay remplace Marina (réinstallable depuis
  `b2_dubai_marina_lot2`).
- **Essai v11 (2026-11-18) : zones jamais armées sur Marina** (« je n'arrivais plus à rouler sur les murs ») :
  `map check` à (0, 0, 0) (voiture pas encore placée), puis voiture arrêtée en (−641 ; 10 ; 504), à 208 m de
  `start -435 473`. **La grille de Map Builder n'est pas à `start_m`** : sur Marina la voiture apparaît à 124 m le
  long du tracé, soit ~270 m après `start_m` 3 454 (tour de 3 603 m). (0 ; 0 ; 0) aussi à écarter.
- **Gravité v12 (2026-11-18, installée)** : (0, 0, 0) ignoré ; lignes `track x z` (le tracé de la map, un point tous
  les ~30 m, branches comprises : Marina 136, Business Bay 103) ; zones armées si la voiture arrêtée après le
  chargement est à moins de 40 m de l'un d'eux. Lignes `start` retirées. Journal « map check: … m from this
  map's trace ». Ancienne DLL : `b2gravity_v11.dll.bak`.
- **Installé dans Blur_test (2026-11-18, 14 h)** : Business Bay par l'installateur de l'éditeur (154 fichiers
  vérifiés ; 159 fichiers de Marina laissés en place, ex. `nfs_102.model`…, plus référencés). Zones de Business Bay
  dans `amax\dlls\b2gravity.txt` / `.bin` ; celles de Marina rangées dans `amax\dlls\marina\`.
- **Essai v12 (2026-11-18, Business Bay) : zones jamais armées** : un seul contrôle, sur une voiture arrêtée en
  (276 ; 93 ; 41), à 93 m du tracé et à 93 m de haut (probablement la voiture du menu / garage, déjà dans la liste
  des véhicules), puis plus rien : la grille est à moins de 300 m de ce point, seuil de nouveau contrôle de la v11.
- **Gravité v13 (installée)** : nouveau contrôle à chaque arrêt dès que la voiture est à plus de 30 m du dernier
  endroit contrôlé (menu, grille, réapparition). Ancienne DLL : `b2gravity_v12.dll.bak`.
- **Essai v13 (2026-11-18, Business Bay)** : contrôle OK (menu refusé 3 fois, grille (80 ; 10 ; −143) acceptée à
  13 m du tracé), roulage sur la paroi de la zone x 382..475 / z 47..216 (haut aligné sur la normale à 181 km/h),
  mais **traversée du mur** : à (432 ; 21 ; 189) choc (181 → 134 km/h, couple 28,7 kN·m) au pli de la paroi
  (normale qui tourne de ~15°), puis haut de la voiture opposé à la normale (passée derrière), chute jusqu'au sol de
  secours de Map Builder (y = −5, `NFS_FLOOR_Y`). Triangles de la paroi bien orientés vers la voiture à cet endroit
  (vérifié : +0,9 m du bon côté). **Cause (Fort)** : collision sans épaisseur et solide d'un seul côté — Gravity
  ignore un triangle dès que le centre de la voiture est derrière son plan (`ConvexTriangle.inl` l. 97, sortie
  anticipée) ; plaquée par ~2,3 g (gravité + appui redirigé), la voiture passe après un choc. Pas la v13. Le
  `HandleTunneling` du jeu (joueur seulement : rayon ancienne → nouvelle position, recalage sur la normale du
  triangle touché) n'a pas suffi.
- **Correction (`b2collision.py`, `BACKSTOP` = 1 m)** : chaque triangle raide ou tourné vers le bas (n.y < 0,5) reçoit
  une copie 1 m derrière, même sens : un centre passé derrière le premier plan est encore devant le second, qui le
  repousse. Business Bay reconstruite avec et **installée** (2026-11-18) : 137 533 triangles (89 064 + ~48 000 de
  couche arrière), 732 objets, `level.levelphysics` 10,2 Mo (Marina : 12,8 Mo, accepté par le jeu). À essayer.
- **Essai avec la couche arrière (2026-11-18)** : même choc au même endroit, puis `NO SURFACE within 4 m` à
  (452 ; 27 ; 172) et réapparition **sous la map** en (460 ; −5 ; 153) (même point et ~107 km/h dans deux parties :
  c'est la réapparition du jeu, pas une chute). **Vraie cause (Fort)** : le tracé de course venait du tour Unity, qui
  **montait sur ce mur** (points 85-94, h 3,5 → 23,1 → 3,5) : Map Builder posait sa route (tuiles vidées mais
  collision et ligne de réapparition) **en l'air à côté du mur**. Le choc à (433 ; 19 ; 190) = point 87 du tracé
  (h 17) ; la réapparition se fait sur cette ligne. La route sous la chute existe bien (17f, y 4,4, n.y vers le haut).
  **Règle pour toute route tirée d'un tour roulé** : le tracé suit la route au sol, pas la voiture sur un mur ni dans
  un looping. Correction : points 85-94 remis à h 3,5 (`dubai_route1_trace.json`, ancienne version `.v1`). Les
  autres bosses du tracé (points 137-145, +5,7 m ; 266-285, 18 → 9 m ; 174-191, 82 → 28 m) sont de vraies routes
  (profils réguliers) et restent. Essais écartés : sol le plus haut par centres de triangles à 4 m (faux sur les
  longues rampes : 50 m de trou), rayon vertical seul (dents de scie autour du mur).

## Les 4 routes de Dubaï : tracés sûrs pour la réapparition (2026-11-18, `b2trace.py`, `b2install.py`)
- **Vérification de réapparition** (`b2trace.py N --check TRACE`, demande de l'utilisateur : « pas sous la map ni
  bloqué ») : chaque point du tracé (ligne principale **et embranchements**) est un endroit où le jeu peut remettre
  la voiture ; il lui faut un sol réel (triangles |n.y| > 0,7, rayon vertical) à ±3 m. Avant correction : route 1
  64 / 308 points à risque (dont **ma correction manuelle 85-94 à h 3,5 : aucun sol à 3,5 m là**, sol à 11,6 ou
  41,6 m), route 2 30 / 263, route 3 48 / 300, Marina 49 / 276 + 2 sur ses embranchements (51 / 337).
- **Recollage** (`b2trace.py N --snap TRACE`, en place, `.bak` gardé) : chaque point posé sur le sol sous lui le plus
  proche en hauteur (≤ 6 m) ; sans sol (la course passe **sur** le mur : virage sud-ouest de Marina jusqu'à 74 m,
  chute de Business Bay) → déplacé sur le sol le plus proche à 40 m en 3D (pied du mur), champ `moved_m`. Résultat :
  **0 point à risque sur les 4 routes** ; déplacés : route 1 54 (max 29 m), route 2 17 (10 m), route 3 32 (29 m),
  Marina 39 + embranchements (34 m). Limite : la ligne de course s'écarte de la paroi aux endroits déplacés.
- **Tracés des routes 2 et 3** générés par `b2trace.py N` depuis le tour roulé : points hors route (mur, sous une
  surface, en l'air) remplacés par la ligne entre les points de route autour, puis recollés. Route 2 : 14 passages
  corrigés ; route 3 : 24. Route 1 garde le tracé manuel (au looping, la ligne entre rampe d'entrée h 20 et rampe
  de sortie h 38 passerait en l'air dans la boucle), recollé. Marina garde le sien (retouché dans l'éditeur),
  recollé.
- **Chemins secondaires** : seule Marina en a (6 embranchements, 61 points : IA officielle X360 + éditeur). Routes
  1 à 3 : ligne principale seule (pas d'IA officielle pour elles) ; à tracer dans l'éditeur ou à rouler.
- **Zones de gravité par route** : `natif/b2gravity/<route>/b2gravity.txt` + `.bin` (`business_bay`, `dubai_island`,
  `construction`, `marina` ; les anciens fichiers de Marina à la racine y sont déplacés). `b2gravity_zones.py` écrit
  maintenant le fichier complet : zones, réglages (`SETTINGS`), points `track` du tracé (embranchements compris).
- **Installation** : `b2install.py N` = map dans l'emplacement `flat_earth` (installateur de l'éditeur) + zones de la
  route dans `amax\dlls` ; refuse si Blur est ouvert. Les 4 routes se remplacent l'une l'autre. Copie aussi
  `natif\b2gravity\b2gravity.dll` si elle diffère (l'ancienne en `b2gravity.dll.precedente.bak`). Lanceur :
  `Jeux_WII\Installer route Dubai.bat` (`b2install.py --etat` = route installée).
- **Réapparitions sur le circuit (essai 2026-11-18)** : cause probable, les tracés des routes 1-3 n'ont que la ligne
  principale → un chemin secondaire est « hors tracé » (`OffSpline`, 1,5 s) ; aussi sur les murs. Conseil de la
  communauté : couper HandOfGod (le système de réapparition). **Interrupteur (Confirmé, exe)** :
  `Vehicle.Components.HandOfGod.Enabled` (`Debug::Bool` persistant, objet `0x1129D98`, valeur **`0x1129DBC`**,
  testée par HandOfGod en `0x455BE7` et `0x45651F`). Critères de la source (`VLC_HandOfGod.h`) : Crashed, Tumbled,
  Stuck, StuckOffGround, OffSpline, NotFacingForwards, Flipped.
- **Gravité v14 (compilée, installée par `b2install.py`)** : HandOfGod coupé tant que les zones sont armées (une
  map de Dubaï), sauf **filet de sécurité** : remis tant que la voiture du joueur est sous y = −2 ou quasi immobile
  (< 1 m/s) depuis 4 s, jusqu'à ce qu'elle roule de nouveau (> 5 m/s) ; journal « respawn safety ». Global : les IA
  perdent aussi leur réapparition pendant ce temps. Remis à sa valeur d'origine sur une autre map.
- **« Des murs et des routes sans hitbox, contrairement à Unity » (2026-11-18, Confirmé)** : les `MeshCollider`
  Unity bloquent des deux côtés, les triangles de Blur seulement du côté de leur normale ; or **14 % (Business Bay)
  à 26 % (Marina) des triangles à moins de 20 m du tour lui tournent le dos** (routes `17f` 11-25 %, murs `15d`
  29-45 %, `8017f` 46 % sur Marina) → traversables depuis la route. Autres causes possibles mais secondaires :
  collision coupée à 150 m du tour, barrières des autres routes retirées.
- **Correction (`b2collision.py`, `ORIENT` 60 m, `ORIENT_BOTH` 20 m)** : chaque triangle à moins de 60 m du tour (3D,
  décalage y compris) est retourné vers le point du tour le plus proche ; si le tour passe des deux côtés à moins
  de 20 m (mur fin entre deux routes, pont avec une route dessous), les deux faces sont gardées ; la couche arrière
  (`BACKSTOP`) ne s'ajoute qu'aux surfaces à une seule face, après le retournement. Le journal du build donne
  « orientation: N triangles turned…, M kept with both faces ». Les 4 routes reconstruites avec (2026-11-18) :
  route 1 8 780 retournés / 1 146 à deux faces (10,4 Mo), route 2 12 461 / 1 019 (8,3 Mo), route 3 36 781 / 2 879
  (15,3 Mo), Marina 38 048 / 3 517 (14,3 Mo). À essayer (installer avec `Installer route Dubai.bat`).
- **Retour en arrière (2026-11-18, demande de l'utilisateur : « c'est devenu chaotique »)** : retournement des faces
  **désactivé** (`ORIENT` = 0, le code reste) et 4 routes reconstruites comme juste avant (tracé sûr, couche arrière,
  pas de retournement). La DLL v14 reste. Le comportement en jeu du retournement n'a pas été décrit en détail.
- **Correction de l'analyse ci-dessus (2026-11-23, Fort : code + simulation, pas encore vu en jeu)** :
  `addramp.mesh_object` **réenroule chaque triangle écrit pour que sa normale pointe vers le haut**. Le sens Unity
  n'arrive donc pas dans le jeu. Le retournement `ORIENT` était défait à l'écriture, la copie « deux faces » devenait
  un doublon de même sens, et `BACKSTOP` est réenroulé lui aussi. Pour un mur presque vertical, la face gardée suit
  le signe d'une inclinaison minuscule : murs `15d` de Business Bay face au tour à 51 % une fois écrits (73 % dans
  Unity). Les barrières `physics_route_N` (n.y = 0, gardées telles quelles) restent bonnes à 89-100 %. Hypothèse pour
  la différence Marina / Business : barrières contre murs `15d`. Détail et plan : `docs/AUDIT_ATELIER_MAPS.md`.
- **Premières captures en jeu (2026-11-23, Business Bay, `poscapture.py`, 4 captures « traversable »)**,
  comparées aux colliders Unity à moins de 8 m (décalage y −0,82) : **toutes sur des surfaces roulables `17f` en
  paroi** (wall-ride), aucune sur un mur `15d`. Capture 4 (805 ; 51 ; −473), 187 km/h, sur `physics_main_part_003_17f` :
  dans le sens Unity, la voiture est devant 100 % des 13 triangles, et leur normale suit l'axe haut de la voiture ;
  **dans le sens écrit (réenroulé vers le haut), seulement 38 %** → la voiture est derrière 62 % des triangles et
  passe au travers. Captures 2 et 3 (461 ; 28 ; 162 / 462 ; 23 ; 147) : voiture déjà derrière la paroi `17f`
  (capturée après la traversée). Capture 1 : aucune surface à moins de 8 m (déjà tombée). **Fort** : la cause est le
  réenroulement de `addramp.mesh_object`, pas une propriété du moteur. Les captures sont dans
  `blur_tools/captures/Business_Bay/session_2026-11-23_13-32-14/`.
- **Couche arrière retirée (2026-11-23, demande de l'utilisateur)** : `BACKSTOP` = 0 dans `b2collision.py` (copie
  à 1 m posée sur le mauvais côté à cause du réenroulement, et sur des éléments mal choisis). Business Bay
  reconstruite sans elle ; l'ancienne collision est gardée dans
  `blur_extracted/mods/b2_dubai_business_bay/level.levelphysics.avec_backstop.bak`.
- **Écrivain corrigé et parois orientées (2026-11-23, accord de l'utilisateur ; Business Bay reconstruite et installée,
  à essayer en jeu)** : `addramp.mesh_object(..., keep=True)` garde le sens donné (plus de réenroulement vers le
  haut ; les autres appelants gardent l'ancien comportement). `b2collision` : `ORIENT` 60 m réactivé **pour n.y < 0,5
  seulement** (murs `15d`, parois roulables, surplombs, haut du looping), tourné vers le point du tour le plus proche
  à plus de 0,3 m du plan, deux faces si le tour passe des deux côtés à moins de 20 m ; sols (n.y ≥ 0,5) et triangles
  sans tour à moins de 60 m : vers le haut comme avant. `BACKSTOP` 1 m remis, derrière la face orientée seulement.
  Vérifié hors jeu (simulation de l'écriture) : parois et surplombs à moins de 30 m du tour de Business Bay tournés
  vers lui à **97 %** (95-99 % à toutes les hauteurs, looping compris ; 43-82 % avant) ; à la capture 4, voiture devant
  100 % des triangles (38 % avant). Build : 5 535 triangles retournés, 815 à deux faces, 110 291 triangles,
  494 objets, 6,9 Mo. Retour : `level.levelphysics.sans_backstop.bak` (couche arrière retirée, ancienne écriture) ou
  `.avec_backstop.bak` dans `blur_extracted/mods/b2_dubai_business_bay/`.
- **Murs `15d` (même cause)** : ancienne écriture 38-56 % du bon côté ; un même objet partagé par plusieurs routes
  passe là où ses triangles sont petits (000_15d sur Business Bay : aucun > 10 m²) et casse là où ils sont grands
  (004_15d sur Construction : 442 triangles > 10 m², 001_15d sur Dubai Island : 127). La nouvelle écriture les oriente
  aussi. Autre cause de « murs inexistants » : collision écrite seulement à ≤ 150 m du tour (orientée à ≤ 60 m).
- **Tracés et `Routes_17f`** : les tracés viennent des tours roulés, nettoyés par `b2trace` avec toutes les surfaces
  (critère d'inclinaison, sans distinguer `17f`). Points sur une route `17f` (≤ 4 m) : Business Bay 91 %, Dubai
  Island 89 %, Marina 88 %, Construction 77 % (8 % sans surface à 4 m : en l'air ou hors route).
- **Recalage des tracés (2026-11-23, `b2recale.py`, hors jeu, rien construit ni installé)** : chaque point posé sur
  le sol de route (`17f` / `8017f`, n.y ≥ 0,5) au niveau le plus proche du **tour roulé Unity** (choix de l'étage :
  pont, rampe, route dessous), puis centré entre les bords de la bande de route qui contient la position du tour
  (balayage en travers ±40 m, même niveau ±3 m), lissage 3 points. Sorties à côté des tracés actuels
  (`*_trace_recale.json`, champ `controle` par point). Déplacement médian 3,8-4,8 m, max 17-19 m (le tour suit la
  trajectoire de course, à la corde, le recalage la remet au milieu). Points signalés : sans route 19 / 4 / 4 / 1
  (routes 1-4 : looping et mur de Business Bay surtout), déplacés > 8 m 66-89 par route, zones trop larges pour
  trouver les bords (places, parkings : point laissé) 7 / 3 / 38 / 18. Largeur mesurée médiane 22-44 m : peut
  inclure des trottoirs au même niveau, à vérifier. Vérification : `blur_blender/traces_recalees.blend`
  (`blender -b --python b2blender.py -- recale`), à ajouter à `dubai.blend` par Fichier > Ajouter > Collection.
- **Parties roulées du 2026-11-23 (chemins secondaires)** : journaux `blur2_aid/journaux/Player_2026-11-23_15-16-57`
  (route 1), `15-24-23` (2), `15-32-17` (3), `15-38-09` (4) ; 3 à 4 tours par route, chacun par un chemin
  différent (pas « un tour puis les détours »). `b2paths.py ROUTE LOG` : tour principal = celui qui recouvre le
  mieux le tour d'origine (route 1 : 3 964 m, 2 : 3 229, 3 : 3 514, 4 : 3 567), chemins secondaires = morceaux des
  autres tours à plus de 15 m (3D) du principal, entre deux retours à moins de 6 m, ≥ 80 m, sans doublon : 6 / 5 /
  10 / 7. Tout recalé sur les routes 17f (`b2recale`). Sortie `*_trace_v2.json` (pas encore utilisée par les
  builds), vue `blur_blender/traces_v2.blend` (`-- recale _v2`). À vérifier : la règle des 15 m en 3D peut prendre
  pour un chemin secondaire un passage sur une paroi au-dessus de la route ; beaucoup de points « sans route »
  (99 / 19 / 79 / 82 : parois, looping, ponts).
- **Chute de Dubai Island (Confirmé, journal + colliders)** : la voiture monte sur la route haute `17f` (y 11 → 19,
  vers (20 ; 967) → (−49 ; 1012)), la collision s'arrête vers x −50 / z 1012, la voiture tombe vers (−65 ; 1018) puis
  plusieurs remises (R) entre x −66 et −25, z 1024-1029 : **aucune collision, d'aucun type, à 6 m**. Dans les
  meshes visibles d'Unity, `draws_d0084` (nom repris par plusieurs objets) a une structure à étages sans
  collision juste à l'ouest (x −157..−90, z 950..1023, niveaux y 12,8 / 17,8 / 27,2, 1 275 m² de surfaces plates).
  La route haute visible continue donc sans collider dans les données Unity elles-mêmes : la collision manque dès
  la source (pas une perte de notre conversion). Correctif possible : pansement `ROUTE` dans Blender, ou collision
  tirée de ce mesh visible.
- **Collision tirée des meshes visibles (2026-11-23, `b2visfill.py`)** : dans une zone donnée, triangles visibles
  tournés vers le haut (|n.y| > 0,6, aire ≤ 1 500 m²) sans collider à 2 m -> `blur2_aid/dubai/complements_collision.npz`,
  ajoutés par `b2collision.colliders()` sous le nom `complement_<mesh>_<k>_17f_collision` (route roulable pour toute
  la chaîne : build, `b2recale`, `b2blender`). Zone de Dubai Island (x −200..−20, z 930..1060) : 10 morceaux
  (`draws_d0036` route au sol y ≈ 10,4, `d0084` / `d0085` structure à étages, `d0088` / `d0090` y ≈ 17-18,6,
  `d0093`, `d0086`…). Vérifié sur le journal : les remises (R) à (−35 ; 1028) et (−26 ; 1029) tombaient sur
  `draws_d0036` sans collision, maintenant couvert (sol à y 10,3-10,6). Le 1er décrochage (bout de la route haute,
  x −56..−79, z 1015..1023) passe au-dessus d'une zone **sans aucune surface, même visible** : vraie sortie de route.
  Pas encore construit ni essayé en jeu.
- **Grilles de départ (2026-11-23, Fort : code de Map Builder + mesure)** : la case 0 officielle (journaux Unity
  « spawned at route N at decoded StartPosition slot 0 », = les valeurs `STARTS` déjà connues) n'était pas sur
  nos tracés : 26 m (Business Bay), 18 m (Dubai Island), 11 m (Marina), **127 m sur Construction** (la grille est sur
  une autre route, un chemin secondaire). Et Map Builder (1.0.0 : `gen_aid.race_lines`, `gen_actorpack.move_grid`)
  prend `start_m` sur **sa** route lissée (pas de 4 m, Catmull-Rom), dont les distances diffèrent des nôtres, et pose
  la 1re rangée `NFS_GRID_GAP` = 8 m **derrière** la ligne, en 2 colonnes à ±5 m, rangées de 8 m. Corrections :
  `b2paths` tire le tracé principal vers la case 0 (raccord en cosinus sur ±120 m ; sur Construction, le chemin
  secondaire qui passe par la grille devient le principal) ; `make_b2_map.mb_start_m` mesure `start_m` sur la route
  de Map Builder (point le plus proche de la case 0 + 8 m) et `mb_branch_m` remesure `from_m` / `to_m` des chemins
  secondaires de la même façon. Vérifié hors jeu : milieu de la 1re rangée à 0,5-1,0 m de la case 0 sur les 4 maps.

## Système de bonus : étude complète (2026-11-17, lecture seule) → `POWERUPS.md`
Référence complète des bonus dans **`docs/POWERUPS.md`** (19 parties), valeurs et effets de chaque niveau dans
`docs/POWERUPS_DONNEES.md` (généré par `powerups_dump.py`). Découvertes nouvelles :
- **Prototypes jamais compilés** dans la source : BlackHole, Bombard, Jump, Magnet, Teleport, Trap, Ghost, Grab, Pulse,
  Rift, Flash, Bomb « Upgraded » (dans `amax.vcproj`, mais aucune de leurs variables `Perks.*` dans `Blur.exe`).
  **Confirmé** (chaînes absentes). L'entrée HUD de la Mine porte encore les couleurs `Flash_*`.
- **DoubleTap** : maintenir « Utiliser » 0,5 s (`Perks.ChargeTime`) avec 2 bonus du même type et l'amélioration
  `mUpgrades.Double*` ; consomme 2 bonus. Coupé par `bool do_charging = false;` (`VLC_Pickups.cpp:757`). **Fort**.
- **Shock** : chaque tir passe par le sous-type DoubleTap, qui n'est qu'un aiguillage vers `C_ShockManager`. Celui-ci
  crée 3 dômes de niveau **Normal**, devant la cible, sur l'`.aid`. **En réseau, c'est l'hôte qui place les dômes.**
  Un coup de Shock = freinage forcé selon la courbe `BalancingGraph` (vitesse / 200 mph). **Fort**. Cela explique
  l'essai « DoubleTap partout » sans effet sur la Shock.
- **Dégâts** : toujours `DamageInflicted` du niveau Normal (sauf Mini, Decoy, Nitro arrière mineur) ; coup mineur de
  Shunt / Shock ÷ 2. Réactions des voitures = animations scriptées `FakeVehiclePhysics` (pas de force). **Fort**.
- **Vitesse du Shunt** : `Perks.Shunt.MaxSpeed` 110 m/s, guidage `HomingTurnRate` 65 °/s dans 50 m (codé en dur). **Fort**.
- **IA** : `C_VehicleComponent_Pickups_AI::Update()` = `return;`. Les données `AIPickupController` de `pickups.bin`
  sont donc mortes. L'IA active (`cPerkSkillUsage`, `air.bin`) va chercher les bonus projetés sur ses `.aid` (25
  nœuds devant, hauteur −0,5 à +2 m, si réserve < 3) : un emplacement ajouté est vu sans code. **Fort**.
- **Rétroviseur** : il coupe les particules et les lumières dynamiques (`Mirror.cpp:66-67`) mais dessine les
  maillages d'effets (aucun `ExcludeFromMirror` dans `pickups.bin`, 169 / 212 exclus des reflets). Les traînées n'y
  sont donc jamais visibles. **Fort** (code) / **Confirmé** (données).
- **Réseau** : pair à pair ; chaque machine simule le projectile.
  - Coup décidé **par la victime** par défaut, mais **par le tireur** pour le Bolt, la Barge et la Mine lancée
    (`IsDefenderCentric`).
  - Type et sous-type tiennent dans 1 octet (4 + 4 bits : types 11-15 libres) ; délai ×100 dans 1 octet
    (≤ 2,55 s).
  - Options LAN : `NetRaceSettings.m_Pickups` en `U16` (8 bits libres).
  **Fort**.
- **Audio** : entités nommées en dur par type (`gAudioPickupString`, aucune pour SuperShield / Fan / Stopwatch),
  actions `PickupFire` / `PickupDoubleFire` / `PickupHitCar`…, valeur `IsFocusCar` (son du tireur ≠ son des autres),
  4 projectiles audibles au plus, occlusion par rayon. Tout est local à chaque machine. **Fort**.

## Icônes des bonus dans le HUD (2026-11-17, lecture seule) → `POWERUPS_HUD.md`
- **Planches** (`root.pak` `ui\data\ui_common.bpr`, **Confirmé**) :
  - `perk_sheet` (DXT1 128 × 1024, cases 0-9) et `perk_sheet_inverted` (DXT5) ;
  - `perk_sheet_support` (DXT1 128 × 512, cases 100-104) et `perk_sheet_support_inverted` ;
  - une case = 128 × 96 px, aucune place libre ;
  - `mod_gift` (5 symboles de mods).
- **Découpe** par les gadgets de `ui.bin` `hud_objects` (`Perks_MainHUD`, `Perks_MainAttached`, `ai_perks`) :
  V = `pos.v` + `size.v` × index (`size.v` 0,09375 / 0,1875). Les index ≥ 100 passent sur la planche support, avec
  index − 100 (`UIPerks2.cpp`, `UIPerks.cpp`, **Fort**).
- **L'index n'est pas le n° du bonus** : `GetPerkInfo(type, nbTirs)` choisit une entrée nommée de
  `PerkDisplayParameters` :

| Bonus | Case |
|---|---|
| Mine | 0 |
| Barge | 1 |
| Shunt | 2 |
| Shock | 3 |
| Nitro | 4 |
| Bolt 1 / 3 / 2 tirs | 5 / 6 / 9 |
| Shield | 7 |
| Repair | 8 |
| Bolt avec le mod (4 à 1 tirs) | 100-103 |
| **SuperShield = étoile** | **104** |
| Fan, Stopwatch | aucune icône |

  Le sous-type (DoubleTap, Reversed…) ne change jamais l'icône.
- **Affichage** :
  - carrousel 3D derrière la voiture en caméra extérieure ;
  - carrousel du HUD en caméra pare-chocs et en écran partagé ;
  - une icône au-dessus de chaque adversaire (`ai_perks`) ;
  - couleur du bonus sur la barre de course.
- **Inutilisé** : formes vectorielles `perk_*_x2` (Mine, Barge, Shunt, Shock, Nitro) dans `perk_icons.ipf`, jamais
  référencées (DoubleTap, **Hypothèse**) ; symboles de mods et halo désactivés par les données (`slot_effect` à 0).
  L'icône de la Mine porte encore les couleurs `Flash_*`.
- **Icône du Railgun** : remplacer la case 104 dans les deux planches support (données seules). Une entrée HUD de
  plus demande une DLL (`GetPerkInfo`). Planche contact : `perk_icons.py`.
- **Vérification dans `Blur.exe` (2026-11-17, Confirmé, `hud_exe_probe.py`)** :
  - `GetPerkInfo` = `0xC55320` (thiscall, `(type, amount, extraBoltMod)`, `ret 0xC`, table `0xC553E0`) ; Fan /
    Stopwatch → NULL ; SuperShield → +0x2D0 ; branches du Bolt identiques à la source ;
  - `UIPerkInfo` = 0x48 o en mémoire, `PerkDisplayParameters` = 0x480 o à `[0x124291C]` + 0x70 ;
  - seuil `cmp …, 0x64` dans `UIPerks::Render` (`0xC57FD1`, vtable `0xEE99F0`) et `UIPerks2::Render` (`0xC592B8`,
    vtable `0xEEAFF0`), V = index × size.v + pos.v ;
  - `GetTextureParam` (`0x74B270`) vérifie ses bornes ;
  - aucune différence avec la source.
- **Essai en jeu (2026-11-17, Confirmé, captures)** : `shield.texture_index` 7 → 104 (copie `Blur_test_hud`, un seul
  octet de `ui.bin`).
  - Étoile dans les deux carrousels (extérieur et pare-chocs) et au-dessus des IA : seuil 100 et planche support
    validés en jeu.
  - Les bonus **posés sur la piste** ont leurs propres textures, intégrées au modèle
    (`models\perks\pickups\shieldpickup.model` : `icon_shield_01`, `icon_shield_01_inverse`) : `ui.bin` n'y change
    rien.
  - `gamedata_boot.pak`, resté actif, contient aussi `ui.bin`, mais c'est le fichier en clair qui est lu.

- **Planche support agrandie (2026-11-17, Confirmé en jeu, captures)** : `perk_sheet_support` et son inversée en 128 × 1024 (`hud_support_atlas.py`), `size.v` 0,09375 dans `Perks_MainHUD`, `Perks_MainAttached` et `ai_perks`, Bouclier → index **105** : la nouvelle case s'affiche dans les deux carrousels et au-dessus des IA, en version normale et inversée. Ajouter des icônes au HUD est donc possible **sans toucher à l'exe**. Cases 106-109 pas encore essayées. La couleur du dessin est ignorée (`IntensityAsAlpha`) : seule compte `colour_fill`.
- **Planche support à 10 cases validée en jeu (2026-11-17)** : cases 105 à 109 affichées chacune avec sa forme, dans les carrousels et au-dessus des IA, en versions normale et inversée (captures dans `hud_support_atlas\captures`, une par index pour 106-109, le reste rapporté OK par l'utilisateur). Ajouter des icônes au HUD est possible **par les seules données**.
- **Bonus posés sur la piste (2026-11-17)** :
  - chaque type a son modèle `models\perks\pickups\<type>pickup.model`, avec ses textures **intégrées** (Bouclier :
    `icon_shield_01` et `_inverse`, DXT1 256², en niveaux de gris, non partagées) ;
  - la couleur vient du shader et de la lumière de l'effet ;
  - `boot.pak` contient 718 fichiers, tous identiques à ceux de `root.pak` (modèles et `.cycle` des bonus compris).
    Pour qu'un modèle modifié posé en clair soit lu, il faut sans doute aussi mettre `boot.pak` de côté (à confirmer
    en jeu).

  Essai : `shield_pickup_icon.py` / `ESSAI_HUD_SHIELD_PICKUP.md`.
  - **Confirmé en jeu (capture)** : le Bouclier posé sur la piste affiche le triangle « 6 » (textures réinjectées, copie `Blur_test_hud_pickup` sans `boot.pak`, jeu démarré normalement). Ramassage, Bouclier de 6 s et réapparition pas encore capturés.

## Comportement et interactions des bonus (2026-11-17, lecture seule) → `POWERUP_BEHAVIOUR_STUDY.md`

Ce qui manquait à `POWERUPS.md` (source fuitée, sauf mention) :

- **Fan et Stopwatch ne sont pas des bonus utilisables** : pastilles des défis de fans et du temps des points de
  contrôle, rejetées par `HitPickUp`, ramassées par le joueur 0 seulement. D'où `GetPerkInfo` = NULL (normal).
  `FansToGain` / `TimeToGain` de `pickups.bin` ne sont lus nulle part (vestiges).
- **Bouclier** : bloque tout coup passant par `AttemptHitByPickup` sauf le Nitro arrière ; ne s'use plus, sauf par la
  Shock (100 de dégâts contre 50 de santé : elle le casse). La Réparation passe à travers.
- **Bonus contre bonus** : chacun prend les dégâts de l'autre selon `Health` / `DamageInflicted` (Bolt 50/50, Shunt et
  Mine 100/100) → 2 Bolts pour détruire une Mine ou un Shunt. La Barge détruit Shunt, Bolt et Mine dans son ellipse.
- **Nitro** : un Shunt ou une Mine reçus coupent le Nitro en cours (`DisableActiveNitrous`).
- À vérifier en jeu : plan T1-T7 du document (non lancé).

### Comportement des bonus, v2 : essais T1 à T8, mods de carrière et multijoueur (2026-11-17, lecture seule)

Détails : `POWERUP_BEHAVIOUR_STUDY.md` (v2).

- **Essais T1 à T8 (en jeu)** : tous cohérents avec la source. Nitro arrière qui traverse le bouclier, Shock qui le
  casse, 2 Bolts par Mine, bouclier testé à l'impact, Barge qui détruit Shunt, Bolt et Mine, Shunt et Mine qui coupent
  le Nitro, Repair à tout moment, Mine de 60 s même après le départ de son poseur.
- **Mods de carrière = capacités `Boss_*`** (même système que les mods multijoueur, `Slot4`) :
  - **boss IA** : mod porté par la voiture (`amax.bin` `AmaxVehicle.BossAbilitySlot`) ;
  - **joueur** : un seul mod (`mSpEquippedAbility`), actif seulement en épreuve solo de course ou de boss.
- **Valeurs** :
  - Overbolt : 4 Bolts ;
  - Quad Shock : 4 dômes ;
  - Super Shunt : +50 dégâts (0,5 × `HealthIncrement` 100) ;
  - Armor Plating = **`BossRepairBonus`** : −50 contre Barge, Shunt et Mine ;
  - Titanium Shield : bouclier DoubleTap de 12 s, santé 50, poids « Ultra » et écart `JINK_SHIELD` au contact ;
  - Scatter Shot : sous-types `MOD` → 3 Bolts `SUB_MOD` à ±2°, pile vidée ;
  - Fan Nitro : un Nitro tous les 500 de score ;
  - Nitro Rift : coup NITROUS 2,5 s, 30 m, qui traverse les boucliers.
- **Shielding Efficiency** (multijoueur) : durée × 1,8, santé +100 (50 → 150). Le bouclier survit à 1 dôme de
  Shock : c'est l'explication de l'exception vue en ligne. *(Corrigé en v3 : la « réduction » d'AMAX était le patch
  du 1er avril 2025, annulé le 4 avril. AMAX utilise de nouveau les valeurs de 2010.)*
- **L'explosion d'une Mine est un effet visuel** sans zone de dégâts. Un contact entre deux Mines est sans effet. Une
  Mine lancée qui touche une Mine : dégâts croisés.
- *(Corrigé en v3 : le Shock et la Mine n'ont **aucune** interaction, ce qu'a confirmé le joueur et ce qui est cohérent
  avec la source. L'ancienne « contradiction Shock contre Mine » venait d'une mauvaise interprétation.)*
- **Correction de `POWERUPS.md` §11** : la masse de 10 000 (`C_PickupDoubleShield`) n'est jamais appliquée, car
  la classe n'est jamais créée.

### Comportement des bonus, v3 : recherche communautaire, AMAX, noms des mods (2026-11-17, lecture seule)

Détails : `POWERUP_BEHAVIOUR_STUDY.md` (v3).

- **AMAX = valeurs de 2010.** Le « BLUR AMAZING BALANCE PATCH » était un poisson d'avril, actif du 1er au 4 avril 2025
  et changé côté serveur (`misc_mod_settings`, `AbilityValue`). AMAX a écrit ensuite : « back to the good old Blur from
  2010 ».
- **Shielding Efficiency** : le bouclier bloque 2 dômes de Shock et casse au deuxième. Confirmé par le code, les
  données, le texte du jeu et deux joueurs en 2010.
- **Noms internes des mods multijoueur** :
  - Adaptive Shielding = `SafetyNet` : Shunt, Barge ou Mine arrêtés par le bouclier → le même bonus en réserve ;
  - Safety Net = `ShieldedBoosters` : réparation ;
  - Magnetic Field = `RoadSweeper` : rayon de ramassage × 1,3.
- **Défis officiels = interactions voulues** :
  - Master Exploder : une Mine lancée détruit une Mine ;
  - Rear Guard : une Mine, un Bolt ou Shunt arrière, ou une Barge qui arrête un projectile → Bolt contre Bolt prévu ;
  - une Barge touche jusqu'à 5 voitures.
- **« Nitro Rift » désigne aussi le Nitro arrière** (frein aérien, défis « reverse Nitro Rift »), à distinguer du mod
  de Carver.
- **Réserve pleine** : le bonus est refusé, et le Nitro de Fan Nitro, Front Runner ou Drifter est perdu. Un bonus
  n'est déposé sur la piste que s'il a toutes ses munitions.
- **Shock** : un dôme touche une seule voiture, et sa sphère intérieure est désactivée.
- **Show Down** : Shannon en `Opel_AstraExtreme_Stock_Shannon`, sans mod (données et guide).
- Pas de mods de carrière en Destruction (source + joueurs de 2010).
- **Fréquence d'images** : `FakePhysics`, rotation des bonus et Nitro arrière dépendent du FPS sur PC (ébauche
  fps-unlocker d'aibot) ; BlurRebuilt dit le contraire sur la fréquence de référence (30 ou 60).
- Aucun mod communautaire public ne modifie les bonus.

## Audit du Railgun et extension des bonus (2026-11-18, lecture seule) → `POWERUP_EXTENSION_ARCHITECTURE.md`

- **Les 17 sites de `railgun.dll` v7** ont leurs octets d'origine dans le `Blur.exe` installé (`dcbd312a…`, exe
  d'AMAX) **et** dans `Blur_test\Blur.exe` (`cd1d1bdc…`, seul l'octet `LARGE_ADDRESS_AWARE` change). La DLL
  installée est identique au build du dépôt. Dernier journal : 220 tirs, 106 voitures touchées, 211 murs, 23 boucliers,
  tir arrière à l'horizontale (Confirmé).
- **`CreatePickup` borne le type à 10** : `cmp eax,0Ah ; ja 0xBAB5CC` en `0xBAADB0`. Les types 11 à 15 ne créent aucun
  objet. Dans la table `0xBAB5D8`, les types 6 (Repair), 8 et 9 vont à `0xBAB5CB`, sans objet (Confirmé, désassemblage).
- **Prototypes coupés** (BlackHole, Bombard, Jump, Magnet, Teleport, Trap, Ghost, Grab, Pulse, Rift) : **non compilés**.
  Leurs chaînes `Perks.*` sont absentes de `Blur.exe`, alors que celles des classes vivantes (`Perks.BlindfireShotgun.*`,
  `Perks.DoubleShield.Mass`) y sont. C'est un ancien système (`C_PickupFireX` / `C_PickupHitX`, `mLevels[]`, impulsions
  réelles) (Confirmé).
- **La réserve ne garde pas le sous-type** (`PickupStore` : type, tirs, munitions infinies, `mPickupGroupId`,
  distance ; source). Pour plusieurs bonus personnalisés derrière le type 10, l'identité doit être tenue par la DLL
  (clé `mPickupGroupId`) ; le HUD (`GetPerkInfo(type, nbTirs, modBolt)`) ne voit pas la case.
- **Limites du Railgun v7** (code) :
  - cases `rails[32]` libérées seulement au recyclage du pool ;
  - dégâts posés dans les données partagées du Bolt pendant `Trigger` ;
  - un seul joueur local (`is_human`) ;
  - jamais essayé en réseau.

### Bonus et décor (2026-11-18, lecture seule) → `POWERUP_ENVIRONMENT_INTERACTIONS.md`

- Trois chemins vivants poussent le décor, tous par `C_DynamicObjectApplyImpulseMsg` :
  - rayon « transparent » des projectiles (Shunt, Bolt, Mine lancée ; `CheckCollisions` `0xBE6200`) ;
  - sphère de la Barge (`0xBE6970`, au plus 3 objets : `Perks.Barge.MaxObjectsToDamage` `0x123BE94`) ;
  - sphère de la Shock (`0xBE75D0`, 3 objets : `0x123C038`) (Confirmé pour les adresses).
- `PerkForceEffects` (`pickups.bin` #868) : toutes les entrées lues ont `DamageScale` 0 → aucun bonus ne casse le
  décor, ils le poussent et l'électrisent. Les entrées à dégâts (explosions de Mine et de Shunt) ne sont lues que par
  `C_ActorUtils::RegisterForceEffectWithActors`, sans appelant vivant connu.
- L'explosion de la Mine ne pousse rien. Le Nitro et le Shield n'ont aucun chemin vers le décor.
- Poussées calculées localement sur chaque machine, rien n'est trouvé dans le réseau.
- Barge et Shock poussent l'objet seulement s'il est déjà dans `mDynamicsHit` (`!inserted`) : poussée probablement
  continue (hypothèse).

### Extension des bonus : mort d'objet, HUD par case et Barge (2026-11-19, lecture seule) → `POWERUP_EXTENSION_ARCHITECTURE.md`

- **Mort d'un objet (libération du pool)** : `0xBA9D00` (`C_PickupsManager::Delete(C_PickupBase* pPickup)`, Confirmé).
  Calling convention `__thiscall`, saut selon `mClassType = [pPickup+4]`. Point d'accroche direct pour libérer un
  bonus personnalisé dès sa destruction sans attendre la réutilisation mémoire.
- **HUD et identité par case** : `0xC59293` dans `UIPerks2::Render` (appel `call 0xC554C0`, Confirmé). À cet endroit,
  l'adresse de la case `&m_pPickupInfo->mPickupStore[i]` est calculée dans `eax`, avec son identifiant `mPickupGroupId`
  à `[eax+0x10]`. Hookable pour renvoyer un `C_UIPerkInfo` sur-mesure par case.
- **Barge (`C_PickupBarge`)** :
  - VTable `0xEE0D58` (18 méthodes virtuelles) ;
  - Constructeur `0xBE9230` (appelé en `0xBAB0BE` dans `CreatePickup`) ;
  - `Update` `0xBE8360` (méthode 6) ;
  - Test d'ellipse `IsInsideEllipse` `0xBE6FB0` (rayons en `[barge+0x14C]` et `[barge+0x150]`) ;
  - Poussée du décor `0xBE6970` (`CheckDynamicObjects`).



### Map Builder : 64 morceaux de route par carte ; orientation et chemins retirés (2026-11-23, vérifié)
- Map Builder accepte au plus **64 modèles de route par carte** (`road_mesh.uids`, `assert k < 64`). Chaque chemin
  secondaire ajoute ses morceaux de route et ses bordures. Avec les chemins v2 : Business Bay 73, Marina 83,
  Construction 62, Dubai Island 49. `make_b2_map.track()` retire les chemins les plus courts jusqu'à 64 : 3 pour
  Business Bay, 4 pour Marina. Seule la route de Map Builder et le chemin de l'IA disparaissent ; le décor visible
  Blur 2 reste.
- Piège (vérifié en jeu, Business Bay, fin de looping, (490 ; 0,5 ; −683)) : si un chemin retiré l'est aussi pour la
  collision, l'orientation ne voit plus de tracé dans le looping. Les faces sont tournées vers la route principale :
  86 murs 15d et 33 surfaces 17f à l'envers. La voiture traverse et reste coincée entre la face et le BACKSTOP
  (1 m). Correction : les CSV de collision couvrent **tous** les chemins, même ceux retirés de Map Builder.
- Grille Dubai Island : la route 17f s'arrête environ 16 m derrière la case 0 officielle, donc les rangées 3 et
  suivantes tombaient dans le vide. Grille avancée de 80 m, vers (−464,5 ; 471,5) : sol vérifié sous les 20 places.
- Taille des cartes construites : collision Business Bay 113 460 triangles / 519 objets, Dubai Island 108 978 / 533,
  Construction 214 310 / 945, Marina 193 743 / 804 (au plus 255 triangles par objet). Décor : jusqu'à 32 000
  triangles par modèle (Dubai Island 141 modèles, Construction 177).
- Gravité « qui ne s'active plus au même endroit » (2026-11-23, journal b2gravity.log) : `map_gate` revérifie la carte
  à chaque arrêt de la voiture (après plus de 30 m parcourus) ; à plus de 40 m de tous les points `track`, les zones
  sont coupées jusqu'au prochain arrêt près du tracé. Arrêt dans le looping de Business Bay, à 52 m du tracé
  principal → « zones off (other map) ». Les `track` venaient de l'ancien tracé, sans chemins secondaires.
  `b2gravity_zones.py` lit maintenant le tracé v2 : 224 points `track` au lieu de 103 pour Business Bay, et quelques
  zones en plus sur les chemins secondaires (29→32, 11→13, 28→30, 27→28).
- Kanzen LA River (communauté, uKER, vidéo https://www.youtube.com/watch?v=-clKkHBjQ5A, signalé 2026-11-23,
  Probable) : carte inédite de Blur 2, version « déchets toxiques, post-apocalyptique » de LA River, avec de très
  nombreux chemins alternatifs. uKER la montre en mouvement : il a donc un moyen de l'afficher (à demander : une
  version Unity comme Blur2DubaiTest ?). Archive X360 d'août : `kanzen_la_river`, 91 Mo, rendu non décodé chez nous.
- La route de Map Builder **a une collision**, même avec `NFS_NO_WALLS` : ses morceaux de route bloquent (2026-11-23,
  Business Bay, suivi de position et b2gravity.log). Le tracé du chemin 3 qui descend le looping a donné une rampe
  invisible de 30 m de large en travers de la paroi (y 124 → 0) : choc de 142 à 57 km/h vers y = 47, puis voiture
  coincée dessous. `make_b2_map.flatten_loops` aplatit, pour Map Builder seulement, les tronçons de pente > 1 (loopings,
  murs) ; le tracé de la collision garde ses hauteurs.
- Surfaces noires du décor : l'alpha des textures Unity (brillance) faisait passer l'atlas en transparence 1 bit,
  rendue en noir par le shader. `b2lit` passe en RGB les modèles hors découpe (`_AlphaTest` reste en DXT5).
- Découpage des triangles raides > 8 m² (`b2collision.split_steep`), limité à 40 m du tracé : sans cette limite,
  Marina montait à 828 k triangles / 88 Mo. Collisions actuelles : Business Bay 185 k / 14 Mo, Dubai Island 125 k /
  8 Mo, Marina 376 k / 28 Mo (taille maximale supportée par le jeu : inconnue).
- `poscapture.py grille` : position de la voiture → case 0 de la route installée (`blur2_aid/dubai/grilles.json`),
  lue par `make_b2_map` quand `--grid` est omis (pas encore essayé en jeu).

### Atlas (Blender) : grille et bonus placés à la main (2026-11-24, vérifié hors jeu)
- `b2atlas.py` + `Jeux_WII\Atlas Blur (Blender).bat` : `atlas_<Route>.blend` = copie de `dubai.blend` + collection
  ATLAS : 20 `Place_NN` (instances de `car01.model` + flèche jaune = avant) et les bonus (instances des vrais
  `models/perks/pickups/<type>pickup.model`, lus par l'add-on BlurImportExport de Map Builder ; Bolt n'a pas de
  modèle de bonus dans le jeu : `xppickup` à la place). Panneau « Atlas » (touche N) : ajouter un bonus au curseur 3D,
  poser au sol (rayon vers le bas sur la collision), exporter → `blur2_aid/dubai/atlas/route_N.json`
  (axes du jeu sans dy ; l'ancien gardé en `.precedent`).
- `make_b2_map` : si l'atlas existe, `b2atlas.apply` écrit les 20 `StartPosition` (listes #15 et #98 de l'actorpack :
  20 acteurs `StartNumber` 0-19) et les bonus (via `b2pickups.apply`) à ces places ; sinon les bonus officiels.
  Vérifié sur une copie de l'actorpack de Construction : positions écrites = positions voulues.
- Disposition de départ : rangées de 8 m le long du tracé, 2e colonne en miroir de la case officielle. Business Bay :
  14 places sur 20 au sol ; derrière la case 0, la route remonte la sortie du looping (y 8 → 48 en 60 m), les 6
  autres sont nommées `_HORS_ROUTE`, à placer à la main.
- Éléments transparents rendus noirs (même jour) : 627 matériaux `InspectionSurface` sans écriture de profondeur
  (`_ZWrite` 0 : vitres, décalques, voiles) gardent leur alpha (modèles découpés), 193 effets (`_MeshEffectMode` ≠ 0,
  files 3004-3005) sont retirés (`b2bake`).
- Sol de secours de Map Builder (`NFS_FLOOR_Y`) passé de −5 à −100, seuil « sous la carte » de la DLL de gravité
  (`HOG_FLOOR`) de −2 à −90 : la sortie du looping de Business Bay descend à −5,5 (surfaces Blur 2 jusqu'à −20).

## Caméra de poursuite et murs / looping (2026-11-24, lecture de la source, Indice : pas vérifié dans l'exe)
- **Le « haut » de la caméra est celui du monde, pas celui de la voiture.** `C_Camera::GetLookQuat`
  (`mercury/library/graphics/camera2/source/Camera.cpp:151`) construit l'orientation avec `(0, 1, 0) ^ direction` ;
  `C_ChaseCamera2` (`.../stock/ChaseCamera2.cpp:108`) monte la caméra de `height` en **y monde**. Seul le point de
  départ du rayon anti-mur (`safeHeight`, l. 112) est dans le repère de la voiture. `C_AmaxChaseCamera` n'ajoute
  qu'avance / FOV selon l'accélération et des rotations d'effets.
- Conséquences attendues avec la gravité collée : sur un mur, horizon gardé à plat et caméra placée « au-dessus » en
  y monde (donc vers ou dans la paroi, puis rapprochée par le rayon) ; dans un looping, quand la direction de visée
  devient verticale, le produit vectoriel tend vers 0 → caméra qui bascule d'un coup (ou valeur invalide).
- Piste : dans la DLL de gravité, remplacer `(0, 1, 0)` de `GetLookQuat` et de `height` par un « haut caméra »
  lissé (vers le haut de la voiture dans une zone, retour vers y monde à la sortie), caméra du joueur seulement.
  Adresse de `GetLookQuat` dans `Blur.exe` à trouver (constante 1.0 et produit vectoriel ; appelée depuis la
  fonction qui lit `Camera2.Chase2.Tilt`).
- **Adresses dans `Blur.exe` (Confirmé, désassemblage, même jour)** : `C_ChaseCamera2::OnUpdate` = **`0x590440`**
  (thiscall, esi = caméra ; trouvée par la lecture du booléen `Camera2.Chase2.DeferredRaytrace`, objet `0x11429D8`,
  valeur `0x11429FC`, en `0x591085`). `C_Camera::GetLookQuat` = **`0x58B4D0`**, cdecl `(quat *sortie, vec3 *dir)`,
  rend `sortie` ; n'appelle que `_copysign` (import `0xE53328`) et lit 4 constantes. Seul appel de la caméra de
  poursuite : **`0x590F2B`**. Caméra : objet suivi (position, puis orientation) en +8, orientation `m_Orient` +0x38
  et `m_Shaken` +0x48, `m_Safe` +0x134, `m_Want` +0x140, handle de rayon +0x130. Copie des réglages
  (`GetParam` `0x58D8C0`) sur la pile en `[esp + 0xB0]` : `distance, height, fov, tilt, …`, hauteur lue en
  `[esp + 0xB4]` (`0x590FE1`). Le rayon anti-mur part de `0x591071`.
- **Caméra v16 (`b2gravity.c`, compilée, installée dans Blur_test, à essayer en jeu)** : appel `0x590F2B` redirigé ;
  par caméra, un « haut caméra » qui tourne vers le haut de la voiture suivie quand elle est sur une surface de zone
  (`veh_on`, même règle que les roues), retour vers y monde sinon, en douceur (part `1 − exp(−dt / cam_tau)` de
  l'angle par image). Orientation reconstruite avec ce haut (axe latéral de l'image précédente gardé si la visée
  est parallèle au haut : plus de bascule en haut du looping) ; `m_Want += height × (haut − Y)` en `0x591071` (les
  16 octets remplacés sont rejoués par le stub). En y monde, c'est la fonction du jeu qui tourne (rien ne change
  hors des murs). Patchs posés seulement s'il y a des zones. Réglages `cam <0..1>` (part du haut de la voiture,
  0 = coupé) et `cam_tau <s>` (0,3) dans `b2gravity.txt` ; journal « camera: … ». Convention du quaternion
  vérifiée au premier appel contre la fonction du jeu (sinon caméra laissée au jeu).
- **Vérification hors jeu (Confirmé)** : `natif/b2gravity/test_cam.c` copie le vrai `GetLookQuat` de `Blur.exe` et
  compare : même quaternion que le jeu sur 2 000 directions (convention trouvée), haut caméra sur un mur, axe
  latéral gardé en haut de looping, lissage (suivi, haut opposé, retour). Tout passe. Ancienne DLL :
  `b2gravity_v15.dll.bak`. Non vérifié : le rendu en jeu, l'écran partagé (une caméra par joueur, 4 au plus).
- **Essai v16 (2026-11-24, Business Bay) : la caméra ne s'est jamais activée (Confirmé, journal)** : une seule ligne
  « camera 0 back to world up » au chargement, aucun « follows » alors que la voiture était courbée (virage à
  233 km/h, haut du looping y 180). Ce que l'utilisateur a vu = la caméra d'origine. **Cause (Fort, source)** : l'objet
  suivi par la caméra est la position **anticipée** de la voiture (`VehicleFeed.cpp:319` : position + vitesse lissée ×
  `g_futureFeedPredictionTime` + accélération), plusieurs mètres devant à haute vitesse ; la DLL cherchait la voiture à
  moins de 8 m.
- **Caméra v17 (compilée, testée hors jeu, installée dans Blur_test, à essayer)** : voiture la plus proche à moins de
  60 m ; haut visé = **opposé de la gravité appliquée** à la voiture (déjà lissé, fondu selon la vitesse), plus le haut
  de la carrosserie ; **maintien 0,5 s** si la surface est perdue dans une zone (raccord, bosse, tube) ; réglage
  `cam_h` (0..2, multiplie la hauteur de la caméra pendant le suivi, pour les tubes) ; journal « cam N: … » toutes les
  0,5 s pendant le suivi. `test_cam.c` : voiture trouvée à 20 m de l'objet anticipé, maintien et retour. Ancienne DLL :
  `b2gravity_v16.dll.bak`.
- **Essai v17 (2026-11-24, Business Bay) : la caméra suit (Confirmé, journal), mais le looping reste instable.**
  L'objet de la caméra est à **29 à 39 m** devant la voiture à 200-250 km/h. Dans la boucle, le haut de la caméra
  traîne de 20 à 35° derrière celui de la voiture (lissage 0,3 s contre une boucle de 2-3 s). Au sommet, à
  (447 ; 179 ; −712), « NO SURFACE within 4 m » : gravité remise vers le bas, voiture sur le toit qui tombe,
  220 → 143 km/h, et caméra revenue d'un coup à la verticale.
- **Sommet du looping de Business Bay : il n'y a AUCUNE géométrie (Confirmé, données Unity)** : aucun point de
  `b2gravity.bin` à moins de 15 m, aucun sommet de collider à moins de 12 m (compléments compris) et aucun mesh
  visible entre (418 ; 173 ; −692) et (457 ; 177 ; −711), soit environ 43 m. Les morceaux visibles et les collisions
  s'arrêtent de part et d'autre (`physics_main_part_004_17f` / `draws_d0153` à x 415-418, `part_003_17f` /
  `draws_d0158` à x 457-470). Le haut du tire-bouchon du prototype est un **trou franchi en l'air, sur le toit**.
- **v17b (compilée, testée hors jeu, installée dans Blur_test, à essayer)** :
  - **Maintien de gravité en l'air** : une voiture courbée qui perd la surface dans une zone garde sa dernière
    gravité pendant `air_hold` ms (800 par défaut ; le trou se franchit en ~0,7 s à 220 km/h). Pendant ce temps,
    l'appui en vol vers le bas, la poussée de décollage et la contrainte des 30° restent coupés. Journal « off the
    surface in a zone: gravity held » / « gravity hold over ».
  - **Caméra** : compensation du retard (vitesse de rotation du haut visé mesurée, cible prise `cam_tau` × vitesse en
    avance, au plus 0,8 rad) → retard de 0,8° au lieu d'environ 43° sur une boucle simulée de 2,5 rad/s
    (`test_cam.c`). Voiture reconnue par la distance au trajet position → position + vitesse × 1 s (≤ 10 m) : une IA
    près du point anticipé n'est plus prise pour le joueur. Suivi maintenu pendant le maintien de gravité.
  - Ancienne DLL : `b2gravity_v17.dll.bak`.
- **Essai v17b (2026-11-24) : la voiture passe AU-DESSUS du looping (Confirmé, journal ; cause = v17b)**. Au
  sommet, la gravité maintenue est celle du mur, donc **vers le haut**, vers la route manquante (`g (-0.5, 9.1,
  3.6)`). En 0,5 s, la voiture monte de y 173 à 185 et se pose sur le dessus de la partie descendante, à
  (464 ; 191), en passant de 184 à 100 km/h. Les deux bords du trou sont presque au même niveau (y 173 → 177 sur
  43 m).
- **v17c (compilée, installée dans Blur_test, à essayer)** : pendant le maintien, gravité × `air_g` (**0 par défaut
  = apesanteur** : la voiture file tout droit au-dessus du trou ; 1 = comportement v17b). `remember()` garde
  l'échelle de la gravité au lieu de la ramener à 9,81 (sinon l'apesanteur redevenait la gravité normale au
  contact du sol). Ancienne DLL : `b2gravity_v17b.dll.bak`.
- **Retour en arrière (2026-11-24, demande de l'utilisateur : « touche plus à la gravité, remets comme avant »)** :
  maintien en l'air (`air_hold`, `air_g`) et changement de `remember()` retirés. **La gravité est de nouveau celle
  de la v15**, ligne pour ligne (aucune ligne de la v15 modifiée). La caméra reste (compensation du retard,
  reconnaissance par la trajectoire, maintien caméra 0,5 s). Installée dans Blur_test. Le trou au sommet du looping
  de Business Bay reste un problème de données ou de collision, à traiter un jour côté carte, pas côté gravité.

## Bonus sur les murs et loopings de Blur 2 (2026-11-24, source lue, adresses dans l'exe)
- **Les projectiles (Shunt, Bolt, Mine lancée) ne connaissent que le haut du monde (Fort, `PickupProjectileBase.cpp`)** :
  - suivi du sol : rayon **vertical** de +`TraceLengthUp` (2 m) à −`TraceLengthDown` sous la position visée, et seule
    la **hauteur y** est recalée (`CheckFall`, l. 357-371 : y = sol + rayon + `HeightFromGround`, chute limitée par
    `FallRateMin` + `FallRateDot` × (1 − |n.y|)) ;
  - direction : **composante verticale bornée à ±0,1** (`UpdateCollisionBody`, l. 234-235) et repère construit
    autour de y monde → un projectile ne monte jamais une paroi ;
  - mur = triangle dont |n.y| < `Perks.Projectile.Angle` (`CheckIsValidWallCollision`, l. 664-673) → rebond si
    rasant (`ReboundAngle`), sinon explosion ;
  - aucun sol sous lui (rayon + recherche jusqu'à `TraceSearchMax` au-dessus) → « tombé hors du monde », détruit
    (l. 202-206).
  - **Conséquence sur Dubaï** : un projectile tiré sur une paroi est recollé au sol au pied du mur, détruit ou pris
    pour un mur ; à l'envers (looping, tube), il ne peut pas exister.
- **Adresses (Confirmé, désassemblage)** : variables `Perks.Projectile.TraceLengthUp` (valeur `0x123B9F4`) et
  `TraceLengthDown` (`0x123BA2C`). `KickOffAlignProjectileToGround` = **`0xBE4800`** (appelée en `0xBE4B57`),
  `AlignProjectileToGroundImmediate` = **`0xBE4900`** (appelée en `0xBEAE93`), `AlignProjectileToGround` =
  **`0xBE5D30`** (appelée en `0xBE7D22`). À relever : `CheckFall`, `UpdateCollisionBody`, `CheckIsValidWallCollision`.
- **Piste (non codée)** : dans une zone de `b2gravity`, remplacer « haut du monde » par la normale de la surface
  sous le projectile (même nuage de points `b2gravity.bin` que la gravité) : rayon le long de −normale, recalage le
  long de la normale, direction gardée tangente à la surface, « mur » jugé par rapport à cette normale. Hors zone :
  code du jeu inchangé. Mine posée : à poser sur la surface sous la voiture, pas 5 m plus bas.
- **Nitro sur un mur (Fort, source + exe)** : l'utilisateur, « un Nitro en descente verticale fait décoller du mur ».
  Le Nitro passe par `FakeVehicleSpeedState::Update` (`FakePhysics.cpp:720-747`, **`0x488B20`**, thiscall (acteur
  voiture, dt, corps), eax = corps). Poussée = AZ × `Perks.FakePhysics.Speed.AccelerateForce` (**300**, valeur
  `0x112E8AC`) × masse × (2 sous la moitié de la vitesse cible), **puis composante y mise à 0** ; stabilisation
  latérale = AX × −(vitesse latérale × `AccelerateStabiliseRate` 10, `0x112E91C`) × masse, y à 0 aussi. En
  descente sur une paroi, AZ est presque vertical : une fois y retiré, il ne reste que sa petite part horizontale,
  soit **30 à 60 g vers l'extérieur du mur** dès que le nez s'en écarte (gravité de mur : 1 g). Dans l'exe, la force
  n'est ajoutée qu'en x (corps + 0x124) et en z (+ 0x12C) ; AX au corps + 0, AZ + 0x18, masse + 0x13C ; blocs
  `0x488D3E..0x488D9B` (poussée) et `0x488DAC..0x488E00` (stabilisation ; `0x488E00` sert aussi d'arrivée à la
  branche de freinage, gardée).
- **v18 (compilée, octets vérifiés contre l'exe dans `test_cam.c`, installée dans Blur_test, à essayer)** : les deux
  blocs passent par la DLL. Pour une voiture courbée sur une surface de zone, on retire la composante **le long de la
  normale de la surface** au lieu de y : la poussée reste le long du mur. Toute autre voiture : y retiré, comme le
  jeu. Journal « nitro: vehicle N boosted on a surface… ». Ancienne DLL : `b2gravity_v17d.dll.bak`.

## Rendu du décor de Blur 2 : feuilles noires, scintillement, ombres, soleil (2026-11-28, code corrigé, pas vu en jeu)
- **Feuilles / grillages noirs : CAUSE TROUVÉE (Fort : source + octets + captures du 2026-11-28, à confirmer en
  jeu)**. Captures : palmiers dans un carré noir, palissade perforée à trous noirs → aucune découpe, pas un bord
  sombre. La découpe n'est ni dans le shader ni dans la texture : c'est la **passe de rendu** de la primitive,
  déduite de son `BlendState` (`renderlistbuild.cpp GetRenderPass` : `AlphaTestEnable` ou `AlphaToMaskEnable` →
  `RENDER_PASS_ALPHA_TEST` → passe Punch du jeu, test d'alpha à 128 ; sinon passe pleine, alpha ignoré, le shader
  sort couleur × alpha = noir). Dans le `.model`, chaque primitive porte son `BlendState` sérialisé
  (`archive.inl`) : `RA` + u32 SrcBlend 1 + u32 DestBlend 5 + u32 BlendOp 0 + u8 AlphaBlend + u8 AlphaTest +
  u8 AlphaRef + u8 AlphaToMask + u32 CullMode (1) + u32 ZBias. `fence01` : tubes `00 00 00 00`, bâche découpée
  (G7) `00 01 00 01` ; notre gabarit `sign_wetfloor` : `00 00 00 00` (2 primitives). Correction :
  `blurmodel_write.alpha_test` écrit `00 01 00 01` dans toutes les primitives des modèles DXT5 (découpés).
  `b2lit.bleed` fait doublon avec `to_dxt5` (couleur étendue sous les trous déjà faite) ; l'éclairage des palmiers
  est bon (Marina : médiane 1,0). Réglages possibles plus tard dans ce même mot : **ZBias** (décalques, à la place
  du décalage de 5 cm) et **CullMode** 0 (deux faces sans doubler les triangles).
- **Vitres « à travers lesquelles on voit »** (ex. `dam_constructionhut_glass_alpha`, `_AlphaTest`, sans reflet) :
  alpha bas partout → **trou complet** dans Blur, alors qu'Unity mélange (verre teinté). Les vitres à reflet
  (`_EnvironmentCube`) restent opaques (alpha forcé à 255). Pas de mélange possible avec ce shader ; piste : motif
  en damier (transparence par trame).
- **Scintillement (Fort : données Unity)** : aucun LODGroup dans Blur2DubaiTest (écarté). 434 matériaux `_ZWrite` 0,
  file 2501, `_AlphaTest` 1 = **décalques** posés sur route et murs : Unity les dessine après, sans écrire la
  profondeur ; dans Blur, modèles découpés à la même profondeur → z-fighting. `b2bake.lift` les décolle de
  `DECAL_LIFT` = 5 cm vers leur face visible (produit vectoriel du sens Unity, inversé si la matrice est miroir).
- **Textures partagées (Confirmé, comptage)** : 16 des 439 textures servent à un matériau opaque et à un matériau
  découpé ; le premier rencontré décidait pour tous (trous dans des murs, découpes pleines). Clé de texture de
  `b2bake.extract` = (texture, alpha gardé).
- **Zones noires (Confirmé, mesure Business Bay, 1,39 M sommets)** : lumière < 0,06 (affichée ~6 % de l'albedo) sur
  9,6 % des sommets, < 0,016 sur 3 % ; 0,8 % des triangles seulement sans lightmap. Unity relève ces zones par son
  exposition automatique. `b2lit.LIGHT_FLOOR` = 0,15 (réglage) : lumière minimale par sommet.
- **Soleil trop fort (utilisateur)** : le terme soleil compte peu (B.y ≈ 0), c'est l'exposition : `EXPOSURE` 2,2 → 1,8.
- `b2track.MAPS` pointait encore sur les anciens tracés (sans chemins secondaires) et l'ancienne grille de Dubai
  Island : corrigé (`*_trace_v2.json`, grille (−464,5 ; 471,5)). Builds du 24/11 gardés en `files_2026-11-24.bak`.
- **Découpe confirmée en jeu (utilisateur, 2026-11-28)** : avec `blurmodel_write.alpha_test`, palmiers et palissade
  perforée laissent voir à travers (« ça fonctionne »).
- **Reverses qui tombent dans le vide après une map de Dubaï (Confirmé, empreintes)** : un build de Dubaï embarque
  `amax.bin`, `multiplayer.bin`, `cityandroutenames.loc`, `ui_frontend.bpr` faits par Map Builder sur **sa base**
  (`bmb_game/Blur Map Builder/base/unpacked/gamedata/xt`, datée du 26/10, sans les reverses) ; l'installer remplaçait
  ceux du studio des reverses (grilles et références d'origine → chutes, comme le 26/11). Corrigé : base de Map
  Builder = fichiers de `reverse_studio16` ; `Blur_test` remis à ces fichiers ; anciens gardés dans
  `blur_extracted/mods/_partages_avant_2026-11-28/`. Les 4 maps reconstruites contiennent les 92 routes et les 657
  fiches de `multiplayer.bin` du studio 16 (vérifié). **Règle** : après chaque nouveau studio des reverses, recopier
  ses `amax.bin` / `multiplayer.bin` / `cityandroutenames.loc` dans la base de Map Builder avant tout build de map.
- `b2track.MAPS` : grille de Marina = case 0 officielle (−435 ; 473) ; l'ancienne (portique, −647 ; 509,5) donnait
  `start_m` 216 au lieu de 3 632.

## Travaux d'autres IA sur le jeu en ligne (Antigravity, OpenCode, 28-29/11 ; relus le 2026-11-30)
- **Où** : hors du dépôt. `Jeux_WII/Blur_Online_Test` (copie AMAX pour jouer en ligne : `Blur.exe` + `d3d9.dll`
  de `blur-hooks-rs` + `amax/dlls` ; **4 liens symboliques vers le vrai jeu** : `UI`, `audio`, `levels`, `models` →
  tout outil qui écrit là écrit dans le jeu d'origine), `Jeux_WII/blur-hooks-rs_work` (clone de
  `tobii-dev/blur-hooks-rs`, non commité : journal et `CreateDevice` sans plantage), `Jeux_WII/CrashCaptures`
  (rapports « Mission 1-58 », binaires candidats et sauvegardes).
- **lua_hooks.asi** (Missions 38-39) : `CStr::to_str().unwrap()` paniquait sur une chaîne Lua non UTF-8 ;
  `cstr_to_lossy` (6 sites de `src/hook/api.rs`), candidat dans `CrashCaptures/Mission39/ReleaseCandidate`, posé dans
  `Blur_Online_Test`.
- **Erreur AMAX « error loading module 'amax.plugins.plugins' » (cause trouvée, Confirmé par les octets)** : le
  `plugins.lua` du jeu installé commence par un **BOM UTF-8** (`EF BB BF`), que Lua 5.1 refuse → aucun plugin ne se
  charge. Message de 152 octets, octet invalide à l'index 150 = `0xEF` de `near 'ï'`. Écrit par
  `Set-Content -Encoding UTF8` de Windows PowerShell 5 (installateurs `drone_pack` et `lan_pack`). Source unique : `lan_pack/install.ps1` (`drone_pack/make_pack.sh`
  en tire `drone_pack/install.ps1`, ignoré par git) ; correction (`WriteAllText` sans BOM + retrait d'un BOM présent,
  testée sous PS 5) confiée à la session du pack, copie générée de `drone_pack` déjà corrigée à la main. Le fichier du jeu installé reste à réparer par l'utilisateur.
- **photocam (Missions 44-56)** : « Drone Camera 2 », cinématique du Shock (machine à états ciel → maintien → retour
  sur le meneur 2 s → mode choisi pendant le Shock avec 0-9), touche J idempotente, `SkyTime` 0,5 / `SkyDown` 0,6.
  Code relu : cohérent (`NMODES` = `M_DUEL` = 10, tableau de 11). Source la plus récente :
  `CrashCaptures/Mission56_J_Activation_Work/photocam.c` (pas dans le dépôt) ; `Blur_test` a la DLL de la mission
  53, `Blur_Online_Test` celle du dépôt (v0.6 du 28/11). Mission 58 : collision de la caméra (« Two Sphere ») au
  stade de la conception.
- **Rapatriement (2026-11-30)** : `natif/photocam/photocam.c` = version de la mission 56 (commit `33409fe` ; compile,
  `test_drone` tout ok, DLL de même taille que la candidate 56, pas installée). Changements des clones tiers gardés
  sur une branche locale `correctifs-blur-re`, non poussée : `CrashCaptures/Mission38_Work/blur-lua-loader`
  (`c278d71`, cstr_to_lossy) et `blur-hooks-rs_work` (`33eb589`).

## Bonus maison : consolidation STAB-02 à STAB-09 (2026-11-30 / 12-01) → `docs/powerups/`

Rapports complets : `docs/powerups/` (RECOVERY-01, STAB-02 à STAB-08, référence native, matrice, feuille de route
`POWERUPS_MASTER_ROADMAP.md`). Ce qui suit est le résumé des découvertes.

- **Multi-Manager versionné** (commits `6ebcb09` = état joué du 20 au 30 nov., DLL `84d74d0c` ; `7e97502` = STAB-02 +
  Lua STAB-08). DLL installée dans Blur_test : `1cb7d4fc`, 20 patchs + crochet `Delete`, épinglée, threads créés
  après les patchs (plus de plantage si le chargement est refusé). **Confirmé** en jeu : 85 tirs / 85 destructions
  (30 nov.).
- **Tous les emplacements de bonus d'origine ont un type fixe** : 1 647 / 1 647 (listes solo), 1 654 / 1 654 (multi),
  aucun `ConstantShuffle`. En carrière, le jeu ne tire jamais au sort, donc **le Railgun ne peut pas y apparaître**.
  En course perso (multijoueur), `ForceRandomisePickups` → `SetRandomPickupTypeMpSetup` retire au sort tous les
  emplacements (bonus aléatoires) ou seulement ceux d'un type décoché. **Confirmé** (données + source privée).
- Le Railgun a un poids parce que le type 10 est **absent** de `mPickupProbabilities` (`fProb` = 1). Le compteur
  `draws` ne compte que les emplacements `ConstantShuffle` : ses 0 sont normaux. `mOverrideNonRandomPickups` existe
  mais n'est **jamais** mis à vrai. **Confirmé** (source privée).
- **Mode Railgun seul** : chaque écran de course perso relit les réglages natifs à son entrée
  (`Mp_ReadCustomRaceSettings`, `MpGuiBank.luac`) et `Amax.SetupRace` est appelé à chaque sortie. Les valeurs
  injectées par la Lua (Bolt + aléatoire) étaient donc relues comme un vrai choix (`lan_on` 3 → 2). **Confirmé**
  (bytecode). Corrigé dans `railgun.lua` (STAB-08, enveloppe de la relecture), installé, **non validé en jeu**.
  Les clients LAN reçoivent toujours « Bolt + aléatoire ».
- Noms des bonus d'origine en **MAJUSCULES** dans `common.loc` : `RAILGUN` est conforme. Deux noms par type :
  `PickupType.LocString` et `ui.bin loc_id_name` (SuperShield : 21130432, absente des `.loc`). **Confirmé** (données).
- Couleur HUD du Railgun **perdue** : le `ui.bin` de Blur_test (28 nov.) est l'original (rose). **Confirmé**.
- Rétroviseur : lumières **et** particules coupées pour tous les bonus ; `mirror_particles` ne rendrait que les
  particules. Ce qui doit se voir dans le rétroviseur doit être un maillage. **Fort**.
- Tir d'une IA silencieux (charge et tir joués seulement pour un humain), sons hors moteur (pause et volumes du jeu
  ignorés). **Confirmé** (code).
- Décalages `LevelState` +0xC6 / +0xC8 / +0xD0 et acteur +0xE6 utilisés par la DLL : **non vérifiés** dans l'exe.

## Bonus maison : validation P0 en jeu (2026-12-01) → `docs/powerups/P0_VALIDATION_REPORT.md`

- **CONFIRMÉ** : moteur du Railgun stable en charge : 225 tirs (92 voitures, 267 murs, 22 boucliers), 225 destructions, aucun plantage, son et image fluides, Alt+Tab sans incident. Carrière sans Railgun ; 8 bonus cochés + aléatoire OFF = aucun Railgun (prévision STAB-06 juste).
- **CONFIRMÉ** : `restore_user` (STAB-08) garde le vrai choix à l'écran (Bolt et Aléatoire non cochés après une course « Railgun seul »).
- **CONFIRMÉ (défaut)** : après la première course, plus aucune ligne `lan_on` dans `blur_mods.log` (7 × `lan_on = 2` au menu, puis rien). Conséquences : Railgun Off ignoré (Railguns présents) et « Railgun seul » = Railguns + Bolts.
- **HYPOTHÈSE forte** : `package.loadlib(".\amax\dlls\railgun.dll")` échoue (chemin relatif au dossier courant, qui changerait au chargement d'une course ; erreur visible seulement dans la console AMAX). Aucun module n'importe `SetCurrentDirectory` en clair. Correctif proposé : garder en cache les fonctions `railgun_*` résolues au menu.
- **CONFIRMÉ** : le rétroviseur ne montre pas la lumière du rayon, seulement le projectile (même limite que fumées et phares).
- Retour utilisateur audio : le tir d'une IA ne s'entend pas ; il faut séparer le tir comme le Shunt (`ShuntCharge` audible par le tireur seul, `ShuntFire` entendu des adversaires) pour `railgun_fire` et `railgun_fire_rear` ; boucles de vol trop faibles.
- STAB-10 (2026-12-01) : `railgun.lua` 0.3 résout `railgun_on/off/only` une fois au menu et les garde (DLL épinglée) ; installé dans `Blur_test` (`013c5790…`), **à valider en jeu** (rapport `docs/powerups/POWERUPS_STAB10_LUA_DLL_CACHE_REPORT.md`, fiche §6).
- **CONFIRMÉ** (validation STAB-10, 2026-12-01) : après le correctif, `lan_on = 3` puis `2` arrivent à la DLL après des courses ; Railgun Off et Railgun seul corrects sur la piste. Le chemin relatif de `package.loadlib` était bien la cause.
- **CONFIRMÉ (code)** : `armed[32]` (IA armée d'un Railgun converti en Bolt) n'est jamais remis à zéro entre deux courses : un Railgun non tiré passe à la course suivante, même en carrière, sur le prochain Bolt d'origine de ce numéro de véhicule (observé : une IA tire un Railgun en carrière). Correctif proposé : STAB-11, vider `armed[]` dans `Railgun_SetLanOn`.
- STAB-11 (2026-12-01) : `Railgun_SetLanOn` vide `armed[]` à chaque préparation de course (journal : `lan_on = N (race setup: AI railguns cleared)`) ; DLL `F3F25A3E…` installée dans `Blur_test`, **à valider en jeu** (rapport `docs/powerups/POWERUPS_STAB11_AI_ARMED_RESET_REPORT.md`).
- **CONFIRMÉ** (validation STAB-11, 2026-12-01) : Railgun seul (72 tirs) puis carrière : 0 Railgun en carrière, `armed[]` vidé à la préparation (`lan_on = 2 (race setup…)`). Le cas exact de la fuite (IA finissant avec un Railgun non tiré) n'est pas prouvé reproduit.
