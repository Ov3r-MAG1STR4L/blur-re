# Blur : cahier des charges

Les projets envisagés, ce qu'il faut pour chacun, et comment savoir qu'ils sont réussis.
Les faits techniques sont dans [CONNAISSANCES.md](CONNAISSANCES.md) ; ce document n'en recopie que ce
qui sert à décider.

Dernière mise à jour : 2026-10-19.

## Règles communes à tous les projets

1. **Le jeu installé n'est jamais modifié.** Toute modification se teste dans une copie du dossier du jeu,
   lancée hors ligne.
2. **Rien de ce qui change le gameplay ne va en ligne** (AMAX) sans accord explicite : risque d'écarts
   entre joueurs.
3. **Lecture avant écriture** : un format n'est réécrit qu'une fois qu'on le relit à l'identique
   (aller-retour octet pour octet, ou relecture par notre propre parseur sans erreur).
4. **Une hypothèse reste une hypothèse** tant qu'elle n'a pas son test de validation (voir chaque projet).
5. Chaque découverte met à jour `CONNAISSANCES.md` dans le même commit que le code.
6. **Copie de test coupée du réseau** : la copie garde le chargeur Lua d'AMAX (`d3d9.dll`, `lua_hooks.asi`,
   plugins dont `solo`), mais **jamais** `amax_auth.asi`, `amax_pfp.dll`, `blur_rpc.dll` ni `amax\config`
   (redirection des serveurs). Un fichier modifié ne peut donc pas atteindre une partie en ligne. Le script le
   vérifie à chaque `-Run` (accord de l'utilisateur le 2026-10-19 ; sans le plugin `solo`, impossible de
   lancer une course perso seul).

### Fichiers à risque

| Catégorie | Fichiers | Risque |
|---|---|---|
| Démarrage | `Blur.exe`, `d3d9.dll`, `amax/`, `cache/*.pak` (signés : `.sig`) | jeu ou AMAX qui ne démarre plus |
| Solo **et** en ligne | `racingphysics.bin`, `amax.bin`, `pickups.bin`, `multiplayer.bin` (`pack_version`, `matching_version`), `levels/*`, `actorpack.xt`, `finalracebook.bin`, `air.bin`, `events/*.csv` | triche, désynchronisation entre joueurs |
| Surtout solo | `singleplayer.bin`, `events/*_easy\|medium\|hard.csv`, `splitscreen.bin` | faible hors ligne |
| Cosmétique, local | textures, skins, `.loc`, interface | faible (mais dans des `.pak` signés) |
| Progression | sauvegarde, fans, rang | à ne pas toucher (synchronisée par AMAX ?) |

Classement établi à partir des données ; l'effet réel en ligne n'est **pas vérifié**.

## État des capacités

| Capacité | Lire | Écrire |
|---|---|---|
| `.pak` | oui | pas besoin pour l'instant : sans `gamedata.pak`, le jeu lit tout en clair (testé en jeu). Le pak passe AVANT un fichier en clair |
| `.bin` / `.xt` (KSLF) | oui, à 100 % | oui : reconstruction, valeurs, clonage, ajout à une liste. **Testé en jeu** (route + listes ajoutées, chargées et jouées) |
| `.loc` (textes) | oui | oui : ajout de textes par clé (`blurloc.add_text`, utilisé par le bandeau de musique, testé en jeu) |
| Textures de `.model` | oui | oui (réinjection, jamais testée en jeu) |
| `.aid` (IA / logique de piste) | oui, à 100 % de la structure | oui : réécriture identique (33/33) et **inversion testée en jeu** (Haruna) |
| `.level*` (géométrie, collision) | structure ; collision lue (`bmb_levelphysics`, format Gravity d'après la source) | oui : rampes et murs ajoutés à la collision (`addramp`, testé en jeu), niveaux complets via le Map Builder (projet J) |
| `.bpr` (images d'interface) | oui | oui : remplacement et ajout d'images (`blurbpr.rebuild`, testé en jeu : pochettes) |
| `.baf` (sons) | oui | oui : ajout et remplacement de morceaux ADPCM (`blurbaf`, testé en jeu : playlists) |
| Mémoire en course | position, vitesse, rotation, voiture, profils IA | (lecture seule, par règle) |

---

## Projet A : cartographie des données de course (en cours)

**Objectif** : lire en direct tout l'état d'une course, de façon fiable.

**Déjà fait** : liste des véhicules, voiture de chacun, position, vitesse, orientation, profils IA (paliers).

**Reste à trouver**, par priorité :

1. Classement en course (1er, 2e…)
2. Palier IA actif (lequel des 10)
3. Bonus détenus par chaque voiture (et leur utilisation)
4. Tour en cours, progression sur la piste, état de course (départ, course, arrivée, épave)
5. Accélérateur et frein du joueur

**Méthode** : `deeprec.py 40` (enregistre les objets véhicule, pilote, physique et tout ce qu'ils pointent)
pendant une séquence jouée et notée par l'utilisateur : 0-10 s gaz à fond ; ~10 s freinage fort 2 s puis
roue libre 2 s ; ramasser un bonus, le garder, l'utiliser ; un dépassement ; position du HUD notée au début
et à la fin. Puis analyse hors ligne.

**Validation** : chaque donnée doit coller à ce que montre le HUD, ou à une grandeur mesurée, sur au moins
2 courses différentes. Piste pour le classement : la ligne logique des `.aid` (projet B) donne une progression
de référence, à comparer aux champs candidats.

**Livrable** : `blur_live.py list` affiche les nouvelles données ; tableau à jour dans `CONNAISSANCES.md` §5.

---

## Projet B : données de piste (`.aid`), validation en course

**Objectif** : confirmer en jeu ce que le décodage des `.aid` laisse penser.

**Étapes** :

1. Enregistrer une course sur Amboy (`blur_live.py recall` ou `deeprec.py`).
2. Superposer les positions des voitures au tracé (attention : Z inversé dans les `.aid`).
3. Vérifier que les IA suivent les tronçons, et lesquelles prennent les jonctions.
4. Relier le passage des portes (Start, InterOne, InterTwo) aux changements de tour ou de chrono (`+0x638`).

**Validation** : écart moyen voitures ↔ tracé inférieur à la largeur de route ; passage de la porte Start
au même moment que le changement de tour au HUD.

**Inconnues à lever en chemin** : le rôle de `+0` des lignes et de `+36`/`+40` des nœuds, les valeurs des
règles de jonction, le bit 0x400.

---

## Projet C : Haruna en sens inverse : **fonctionne en jeu** (2026-10-19)

**Objectif** : une course qui monte Haruna (la route d'origine descend), jouable avec des IA.

**Ce qu'il faut** :

| Élément | Travail | Bloquant actuel |
|---|---|---|
| `.aid` inversé | inverser l'ordre des nœuds de chaque section, échanger Start et Finish, inverser la ligne logique et sa table | écrire un `.aid` ; comprendre et retourner les champs orientés des nœuds (directions, décalages gauche/droite) |
| Grille de départ | 20 positions en bas, orientées vers le haut | écrire un `actorpack.xt` (KSLF) |
| Route et épreuve | nouvelle route dans `amax.bin` (un emplacement libre existe : `JPN_MHaruna_0`), texte `.loc`, vignette ; pour l'afficher : ajout à `MultiplayerConfig.routes` (course perso) et/ou une épreuve dans un palier de `SP_TierData` | écrire du KSLF |
| `Routes` de `.levelphysics` | sans doute pour les remises en piste | format non décodé |
| Décor | flèches, barrières, bonus et déclencheurs pensés pour la descente | à évaluer en jeu |
| Chargement | fichiers en clair prioritaires sur les paks (lu dans le code) | à confirmer sur une copie |

**Avant tout** : repérer les circuits inversables (sauts et rampes à sens unique) hors jeu, via les noms de
tronçons (`*Ramp*`) et les ruptures de hauteur le long des 11 lignes des `.aid`.

**Tri des routes (2026-10-19, hors jeu, sur indices)** — détail dans `blur_extracted/routes/reversibility.json` :

| Verdict | Routes |
|---|---|
| Saut sur la boucle principale : non inversable tel quel | `uk_brighton_2` (déclencheurs de saut + remise en piste en cas d'échec) |
| Doute | `usa_la_downtown_1`, `usa_la_downtown_6` (`Building_TopofJump` à 40 m du tracé) |
| Rampe ou saut seulement sur un raccourci : inversable sans ce raccourci | `usa_amboy_1`, `usa_la_longbeachdocks_3`, `usa_la_river_3`, `usa_la_river_6` |
| Aucun indice de saut | les 26 autres, dont **`jpn_mharuna_1`** |

Limites : « aucun indice » ne veut pas dire inversable. Une bosse, une marche, une barrière ou un raccourci à
sens unique sans objet nommé passent inaperçus, et les hauteurs des `.aid` sont parfois aplaties. Montées les
plus raides à l'envers (pente de la descente d'origine, sur les hauteurs des `.aid`) : Sausalito 1 (34 %),
Russian Hill (33 %), Gracia 1 (31 %), **Haruna (29 %)**. Seul un essai en jeu (copie hors ligne) tranche.

**Fait (2026-10-19, hors jeu)** : `aidreverse.py` génère `jpn_mharuna_7.aid` (dans
`blur_extracted/mods/haruna_reverse/`, avec `comparaison.png`). Vérifications :
relu intégralement ; points des 11 lignes au même endroit (écart max 1e-6 m) ; même convention d'axe latéral que
le jeu ; longueurs conformes au nouveau trajet (écart médian 4 mm) ; départ en bas (~500 m), arrivée en haut
(~1050 m), portes et intermédiaires échangés ; table logique valide ; inverser deux fois redonne l'original
(à des arrondis près). Incertitude restante : le champ « virage » (+0) des lignes, changé de signe par hypothèse.

**Fait aussi (hors jeu)** : `make_haruna_reverse.py SORTIE` produit les 4 fichiers du mod, rangés comme dans le
dossier du jeu (`blur_extracted/mods/haruna_reverse/files/`) :
`gamedata/levels/jpn_mharuna/jpn_mharuna_7.aid`, `gamedata/levels/jpn_mharuna/actorpack.xt` (+ listes #67 solo et
#68 multi : 20 voitures en bas, tournées vers le haut, textes Start/Finish échangés), `gamedata/xt/amax.bin`
(+ route `JPN_MHaruna_7`, copie de `_1` avec ces deux listes), `gamedata/xt/multiplayer.bin` (route ajoutée à la
course perso). Relecture complète : seuls ces ajouts changent, toutes les références se résolvent (`grille.png`).
Choix et limites : hauteur des voitures = sol estimé (cônes et lampadaires proches) + 1 m ; écartement latéral
réduit de moitié car la route fait 20 m en bas contre 40 m en haut (aucun chevauchement) ; zones « Hand of God »
laissées en haut ; nom affiché « Ascent » / « Montée » (texte `CRN_MOUNT_HARUNA_2` laissé par les devs) ; vignette identique.

**Copie de test** : `make_test_copy.ps1` (simulation par défaut ; `-Run` pour agir ; `-Restore -Run` après le test).
Il sauvegarde d'abord `%APPDATA%\bizarre creations\blur\save` + `settings.xml` (**sauvegarde partagée entre toutes
les installations** : la copie de test écrit dans la même), copie le jeu dans `Jeux_WII\Blur_test` avec **AMAX hors ligne**
(voir règle 6) et pose les fichiers du mod. `-Update -Run` met à jour une copie existante (AMAX + mod) sans
refaire la sauvegarde. Simulation vérifiée : 125 fichiers / 7,28 Go, rien d'écrit.

**Reste pour le projet C** : vérifier le texte d'arrivée replacé ; bonus et HUD (ci-dessous) ; puis d'autres routes.

**Déroulé du test en jeu** (dans la copie) :
1. le jeu démarre-t-il (AMAX hors ligne : choisir « Skip » à la connexion) ?
2. Online → Local Network → Custom Game (F1 pour lancer seul) → Game Settings : lieu « Mount Haruna »,
   circuit « Ascent » / « Montée » (= notre route) ?
3. départ en bas, voitures tournées vers le haut, IA qui montent ?
4. passage des points intermédiaires puis arrivée en haut ?
5. noter tout comportement bizarre (remise en piste, voitures qui tombent, IA qui braquent à contresens).

**Première étape proposée** (faite) : écrire `Haruna_reverse.aid`, puis le relire avec `blurroute.py` (aucune erreur,
jusqu'au dernier octet) et le tracer. Cette étape ne touche pas au jeu.

**Validation finale** : la course se lance depuis la copie du jeu, les IA montent sans se bloquer, l'arrivée
est détectée en haut.

---

**À faire plus tard (demandé le 2026-10-19)** :
- déplacer les **bonus** (power-ups) pour le sens montant (listes de l'actorpack de la route) ;
- corriger le **HUD** (mini-carte, textes de départ/arrivée…) pour le sens inversé.
- idée : **vignette animée** (flèche qui bouge). Pas de GIF possible dans un `.bpr` (textures fixes) : il faudrait
  plusieurs images + un plugin Lua AMAX qui les alterne dans l'écran du menu (scripts des menus pas encore trouvés).

## Projet D : DoubleTap (combiner deux bonus)

**Objectif** : savoir si le DoubleTap coupé peut être réactivé.

**Étapes** :

1. Lire les réglages DoubleTap de `pickups.bin` (`pickups/PickupLevel/...`) et les comparer aux versions normales.
2. Dans Ghidra, trouver le code qui lit le champ `DoubleTap` des `PickupType`, et voir s'il est encore appelé.
3. Selon le résultat : modification des données seulement, ou du code (bien plus lourd).

**Validation** : en jeu (copie), deux bonus identiques donnent l'effet DoubleTap défini dans les données.

**État (2026-10-19)** : données complètes ; effets vivants via les capacités de boss ; déclencheur « deux bonus »
inaccessible sans modifier l'exe (chargeur de `debug_values.xml` orphelin). Essais possibles par les données :
(1) « tout en DoubleTap » (`PickupType.Normal` → niveau DoubleTap) ; (2) capacité de boss sur n'importe quelle voiture.

---

## Projet E : skins de voitures

**Objectif** : modifier la livrée d'une voiture.

**État** : extraction et réinjection des textures faites (`blurtex.py`), **jamais testées en jeu**.
La Focus RS voulue au départ n'a pas de texture de livrée (peinture par shader).

Voitures avec une texture de livrée, donc modifiables tout de suite : bmw_1seriestii_race_natalya,
chevrolet_camaross_stock_rymer, corvette_zr1, foose_stallion, nissan_skyliner34ztune,
opel_astraextreme_shannon, renault_meganesportr26, lotus_exigecup260, nissan_350znismo, ford_gt,
ford_supervan, hhr, bmw_1seriestii_stock.

**Validation** : la texture modifiée apparaît en jeu (copie, fichiers non empaquetés).

---

## Projet F : partage avec la communauté (plus tard)

**Objectif** : publier le décodeur KSLF (`blurxt.py`) et la doc des formats, qui manquent à la commu.

**Avant de publier** : nettoyer le code, retirer nos notes de travail personnelles, choisir une licence.
Ne publier aucun fichier du jeu. Le dépôt reste privé tant que ce n'est pas décidé.

---

## Projet G : choix des chemins par les IA (embranchements) — à faire

Constat (2026-10-22, Concrete Basin = LA River 3) : au premier pont après la grille (~370 m du départ), le raccourci à
gauche (`bank`, jonction `JunctionSidebank`) n'est pris que par 7 à 12 IA sur 19 au premier tour (13 à 16 sur une course
de 3 tours) ; celles de tête passent à droite, le joueur les double toutes en coupant. Chaque jonction a une règle :
type 5 (3 valeurs) ou 9 (2 valeurs), ou aucune (drapeaux 0x40). LA River 3 : `JunctionSidebank` 5 [3, 0, 3],
`JunctionsSwerve` 5 [4, 0, 3], `Junctionside` 9 [3, 5], `Junctionjump` 5 [2, 0, 2], `Junctionbridge` 5 [4, 0, 4],
`JunctionLeftBank` / `JunctionSide` sans règle.

Étapes :
1. Lire dans l'exe (lecture seule) le code qui applique ces règles : sens de « type 5 / 6 / 9 / 2 » et des valeurs
   (probabilité ? condition de place, de vitesse, de nombre de voitures ?).
2. Mesurer la vitesse réelle de chaque branche (enregistrements du joueur et des IA).
3. Régler les règles pour que les IA prennent le chemin le plus rapide (données du circuit seulement), un essai mesuré.
4. Plus tard : inverser aussi les jonctions pour les routes à raccourcis (Russian Hill : parking retiré pour l'instant).

**Retour en jeu (2026-11-26)** : sur les reverse, les IA suivent une seule trajectoire et ne prennent aucun autre
chemin (seuls Tokyo 2 / 4 gardent leurs embranchements, `KEEP_BRANCHES`) : le Shunt, qui suit le réseau `.aid`, se
perd dans les chemins secondaires. **Consigne de l'utilisateur** pour refaire les chemins IA : ne jamais ouvrir un
endroit inaccessible dans le sens inverse (ex. le parking de Russian Hill) ; vérifier chaque branche en jeu.

## Projet H : corrections des routes inversées — avant les prochains circuits

**Test en jeu du premier lot (2026-10-24)** : Bayshore Route, Urban Belt, Central Sprint et Highrise Ring ont été
testées dans `Blur_test`. Défauts observés : vignettes blanches pour toutes les routes inversées ; sur Tokyo
Bayshore Reverse, la voiture traverse le sol et tombe dans le vide ; texte de grille à l'envers ; bonus orientés
dans le mauvais sens. Le comportement des IA n'a pas encore été évalué.

**Tokyo corrigé (2026-10-24, confirmé par l'utilisateur en jeu)** : le placement vertical des 40 véhicules a été
recalé sur les hauteurs interpolées des lignes du `MainLoop` en conservant l'écart de la grille originale. Le
contrôle hors jeu donne +0,34 à +0,97 m au-dessus des lignes ; `RouteNumber=2` est conservé et les UID clonés sont
distincts du pack source.

**Lot suivant installé, test en attente** : Sausalito 1 Reverse et Sausalito 2 Reverse. Le build contient aussi les
neuf routes déjà installées afin de préserver les références de menu, les actorpacks partagés et les vignettes.

**Retour de test Sausalito (2026-10-24)** : Sausalito 1 Reverse fonctionne ; en Sausalito 2 Reverse, tous les véhicules tombent
dans le vide avant le lancement de la course. `RouteNumber=2` est conservé et le bloc Route 2 de la collision existe ; les UID des deux listes clonées sont uniques et absents du pack source. Comparaison au `MainLoop` : la grille multi reverse reste proche (1,5 à 1,8 m horizontalement, hauteur relative -1,5 à +1,2 m) ; les places solo 13 et 15 sont à environ 28 m et 21 m des lignes (la grille solo source est à environ 12 m et 6 m). Le bloc Route 2 est lisible comme un petit mesh type 0, mais aucune surface de ce mesh ne se trouve sous les grilles ; il ne donne donc pas la vraie hauteur du sol. Cause non confirmée : vérifier quelle liste de départ le Custom Game sélectionne et mesurer le sol réel au spawn avec `trackrec.py` si nécessaire.

Ordre de travail :
1. Corriger et tester les vignettes de toutes les routes inversées (rebuild BPR à entrées ajoutées déjà validé hors jeu).
2. Tokyo est confirmé corrigé par l'utilisateur; si la chute réapparaît, mesurer la vraie hauteur en roulant avec
   `trackrec.py` (le bloc collision Route 2 reste de type 2 et non décodé).
3. Remettre les textes de grille dans le bon sens.
4. Orienter les bonus selon le sens inverse.
5. Vérifier le comportement des IA sur les quatre routes ; si elles roulent correctement, mesurer puis améliorer
   leurs trajectoires. Ne pas faire cette amélioration avant discussion avec Claude.

**Validation attendue** : Sausalito 1/2 se sélectionnent et roulent sans défaut; toutes les vignettes sont visibles,
textes et bonus sont orientés dans le sens de course, puis les IA suivent les circuits. Pas de nouveau lot et pas de
commit avant ces corrections et la validation en jeu.

## Projet I : passer à la musique suivante avec un bouton — fait (validé en jeu le 2026-10-26)

**Demande** : pendant une course, permettre au joueur de passer au morceau suivant sans attendre la fin du morceau.

**Point de départ confirmé dans `music_controller.dat`** : le graphe possède `InGameLicensedMusicNextTrackScript`,
qui sélectionne l'index suivant et appelle `InGameLicensedMusicPlayScript`. `RaceStartScript` démarre la lecture au
départ. Aucun lien entre une entrée clavier/manette et le script suivant n'est encore établi dans les plugins Lua du
projet.

Étapes :
1. Trouver, sans modifier `Blur.exe`, une API ou un événement AMAX/Lua pour détecter un bouton pendant une course.
2. Relier cet événement au mécanisme suivant de la playlist, en arrêtant proprement le morceau en cours et sans
   déclencher plusieurs morceaux simultanément.
3. Tester clavier et manette dans la copie hors ligne, avec les playlists originale et personnalisée.

**Contraintes** : ne rien modifier dans le jeu installé ni dans `Blur.exe`; conserver le comportement normal en
ligne et ne tester que dans `Blur_test`. Solution et faisabilité à discuter avec Claude avant implémentation.

**Précisions de l'utilisateur (2026-10-26)** : une touche clavier ou manette pour **passer** le morceau et une pour
**pause / reprise** ; **délai de 2 s** entre deux appuis (anti-spam) ; **un son court comme indicateur**. Candidats
parmi les sons jamais utilisés par le jeu (78 sur 2 732, voir CONNAISSANCES) : `FE_Left` / `FE_Right` / `FE_Move`
(bips de menu, `frontendui.baf`), `HUD_PerksCountdown` (`ingameui.baf`).

## Projet L : popup « morceau en cours » — fait (bandeau publié, v1.1 du pack musique, 2026-11-13)

**Demande (communauté, 2026-11-13)** : afficher le titre du morceau quand la musique change en course.
**Étude (voir CONNAISSANCES, « Étude : popup »)** : l'affichage est probable (cloner un élément texte du HUD,
`ChangeText` avec une clé `.loc` écrite par le pack) ; le Lua ne peut pas savoir quel morceau joue. Piste : le Lua
choisit le morceau via l'option `music_type` si le moteur transmet n'importe quelle valeur au graphe.
Étapes : 1. sonde en jeu (`music_type` 2/3, texte `.loc` et clé absente) ; 2. selon le résultat, conception
(qui enchaîne les morceaux, gestion des pauses) ; 3. intégration au pack. Rien à promettre avant l'étape 1.

## Projet J : circuits d'autres jeux dans Blur — à étudier (session à part)

**Idée de l'utilisateur (2026-10-26)** : importer des circuits d'autres jeux de course à structure proche (NFS Hot
Pursuit Wii, Split/Second) comme nouvelles cartes de Blur, en usage personnel uniquement (rien de ces jeux dans le
dépôt ni partagé).

Chaîne envisagée :
1. Extraire la géométrie du circuit (modèle + textures) de l'autre jeu : le plus difficile, propre à chaque jeu
   (Hot Pursuit Wii : `Jeux_WII\NFS_HP_WII_TOOLS`, `nfs_extracted`).
2. Convertir et nettoyer (Blender : échelle, route séparée du décor).
3. Construire la carte avec Blur Map Builder (MDPRO) : rendu, collision, `.aid` ; ne garder que ses fichiers produits
   (pas son exe modifié).
4. Poser la carte dans `Blur_test` comme les routes inversées (ville, route, menu, vignette, nom, tracé lumineux).

Limites attendues : géométrie Wii basse définition, tracé IA à retoucher, pas d'objets dynamiques ni d'effets.
**Première étape** : un circuit simple de Hot Pursuit Wii, voir ce qui s'extrait et ce que Map Builder accepte.

**Rendre les cartes NFS plus belles (shaders de Blur, plan du 2026-10-27)** : nos objets partent tous du gabarit
`sign_wetfloor.model` (`default_NB_NL_NV.fx`, le shader de 643 objets de Blur). Les beaux shaders des circuits
(`Road_*`, `RoadTwoSpec*`, `SpeedTree*`, `Puddle_*`, `default_LN_*`…) ne sont que dans `levels/*/level.levelrender`
(non décodé). Étapes : (1) essayer, dans Blur_test, des gabarits d'objets à autre shader : `AnimatedNeon_NL_NV`
(néons, ex. `trafficlighttypef`), `Water_NL_NV` (rivières, `dynamicwaterlevel`), `default_NL_NV` (avec relief,
`sunlounger`) ; (2) plusieurs matériaux par modèle ; (3) éclairage d'ombre précalculé dans les couleurs de sommets ;
(4) à plus long terme : décoder `.levelrender` pour la route et les bâtiments éclairés.

## Projet K : feuille de route reverse et IA (2026-11-09)

Ordre décidé par l'utilisateur :
1. **Murs et rampes pour toutes les maps reverse** : généraliser ce qui a été fait sur Route 66 (murs invisibles,
   rampes ajoutées à la collision comme East River Run), map par map.
2. **Tracés des IA** : l'utilisateur roule des tours sur chaque reverse (`trackrec.py`) ; ces tours servent de
   ligne de course IA (`.aid`) à la place de l'inversion automatique.
3. **IA entraînée** : essayer d'entraîner notre propre pilote (lecture seule de la mémoire pour l'état ; entrées
   clavier/manette simulées ; Blur se met en pause sans focus, donc fenêtre au premier plan ou copie dédiée).
4. **Buff des IA via les paramètres de Blur** : profils IA (`rldatabase.bin`, profils déjà repérés en mémoire),
   sans patch d'exe, testé dans `Blur_test` uniquement.

   **Idée de l'utilisateur (2026-11-09)** : un agent qui observe la façon de jouer des joueurs sur une longue période
   (trajectoires, mouvements, esquives, usage des bonus) puis « fusionne » ces données avec l'IA du jeu.
   Faisabilité : l'IA de Blur est pilotée par des données (lignes `.aid`, profils et paramètres), pas par un modèle
   qu'on peut remplacer sans patch d'exe. La fusion passe donc par la traduction des données observées :
   - trajectoires → lignes de course `.aid` (moyenne des meilleurs tours par segment) ;
   - mouvements / esquives → paramètres d'agressivité, de dépassement, d'évitement des profils IA ;
   - bonus → fréquence et contexte d'usage (quel bonus, à quelle distance, cible devant/derrière) → paramètres d'armes des profils.
   À faire : (a) identifier en mémoire l'état des bonus et les événements de tir ; (b) enregistreur long
   (`trackrec.py` étendu) ; (c) cartographier quels paramètres de profil IA influencent quoi (un essai mesuré par paramètre).
   **Fusion, pas copie (2026-11-09)** : pour éviter 19 clones, chaque IA garde son profil d'origine et on le
   mélange avec le style du joueur selon un poids propre à chaque IA (ex. 20 % à 80 %) ; lignes `.aid` variées
   (plusieurs tours du joueur, décalages latéraux) ; usage des bonus mélangé de la même façon.
   **Décision (2026-11-09)** : le joueur roule toujours en physique d'origine (pas de modif de `racingphysics.bin`).
   Les IA reprennent son style « simplifié » : géométrie, freinages, bonus, esquives ; dans les grands virages serrés
   où leur adhérence les avantage, elles gardent leur propre passage.
   Collecte : uniquement en LAN / `Blur_test` ou sur ses propres courses, jamais via lecture mémoire pendant les
   parties en ligne AMAX (risque anti-triche, données d'autres joueurs).

## Projet M : bonus « Railgun » (idée de l'utilisateur, 2026-11-16) — prototype installé, à essayer en jeu

**Objectif** : un tir unique, très rapide, longue portée, qui traverse murs et véhicules (touche toutes les voitures
sur sa ligne). Détails techniques : CONNAISSANCES, « Bonus Railgun ».

**Faisabilité** : un 12e type de bonus demande de réécrire le jeu (énumération `E_PICKUP_TYPE` partout). Prototype :
**le Bolt devient le Railgun** dans Blur_test (`railgun_install.py`, `natif/railgun`), réversible (`--remove`).

**Validation en jeu (copie)** :
1. un Bolt ramassé = **1** tir ; `railgun.log` dit « patched » 6 fois ;
2. tir sur deux voitures alignées : les deux sont touchées (compteur « vehicle hit(s) passed through ») ;
3. tir contre un mur / dans un virage : le tir continue derrière (compteur « wall hit(s) ignored ») ;
4. pas de plantage sur 3 courses avec IA ; noter ce qui gêne (tir qui meurt derrière les bâtiments, IA trop fortes).

**v1 validée en jeu par l'utilisateur (2026-11-16)**. **v2 (construite)** : bonus à part à la place du SuperShield
(Bolt rendu normal), délai 1,5 s, hitbox 0,8, dégâts 50 × 1,5 / 1,0 / 0,5, bouclier cassé, mines / Shunts / orbes
détruits, HUD blanc titane, nom RAILGUN, son de charge et de tir. Validation v2 : le Railgun apparaît sur la piste et
au HUD ; tir 1,5 s après l'appui ; journal « railgun(s) fired / vehicle hit(s) / wall(s) / shield(s) downed » ;
moins de dégâts sur la 3e voiture traversée ; les IA ne gardent jamais de Railgun.

**À faire (demandes de l'utilisateur, 2026-11-17)** :
- **Visuel** : charge = mélange de la charge du Shunt (`ShuntBuild2.model`, effet d'écran, secousse caméra) et des
  anneaux du Nitro arrière (`NitroReverseBlastRings.model`) ; projectile = spirale comme l'orbe mais plus grosse,
  blanc titane, avec une traînée bien visible qui s'efface lentement en particules le long de la trajectoire ;
  impact = perte de contrôle comme l'orbe (déjà le cas : le Railgun est un projectile Bolt), effet d'impact aussi
  sur les murs et objets traversés ; nouveau symbole (HUD case 104, bonus sur la piste `ShieldSuperPickup.model`).
- **Options LAN** (écran « Power-up Options » de la partie perso : Nitro, Barge, Shunt, Bolt, Repair, Shield, Mine,
  Shock) : ajouter une ligne « Railgun » On / Off qui pilote son apparition.
- **Son d'impact** sur voitures et objets : l'utilisateur cherche un son (un seul pour les deux, ou deux).

**Suite possible** : visuel propre (SpecialFX du niveau Normal) ; Railgun rare (une partie des Bolts seulement :
crochet sur l'attribution du bonus) ; jamais en ligne (gameplay différent entre joueurs).

## Projet N : playlists de la communauté (LAN puis en ligne) — plan (2026-11-26)

**Objectif (utilisateur)** : toutes nos maps jouables par la commu, en LAN et depuis le menu du mode en ligne, dans
des tuiles à elles : « Reversed Maps » (« Votre GPS fonctionne bien pourtant… »), « Blur 2 » (« À vos risques et
périls » / « Vous devez faire le jeu ! »), puis les nouveaux power-ups (courses et arènes).

**Base technique (Fort, `multiplayer.bin`)** : une tuile du menu multi = un `MultiplayerEvent` (nom et description
`.loc`, `icon_name`, `image_name` `PL_…`, liste de `MultiplayerRace` : route, tours, classes, power-ups, IA…). Les
tuiles affichées = `MultiplayerConfig.online_playlists` (en ligne), `system_link_playlists` (LAN),
`splitscreen_playlists`. `MultiplayerFeature` (`IsPlaylist`) donne les catégories (community_events, hardcore…).

### Distribution : un seul zip, le pack LAN étendu
- **2026-11-30 : un dépôt public dédié, comme Blur music** (l'utilisateur ne veut pas d'un zip seul) :
  `blur-reversed-maps` (README EN / FR, releases, avis de mise à jour), zip construit par `lan_pack/make_zip.py`.
  Préparé et testé hors jeu, publication sur accord de l'utilisateur.
- On garde `lan_pack/` (installateur / désinstallateur réversibles déjà testés) et on en fait le « pack commu » :
  un zip, `Installer.bat`, `Desinstaller.bat`, `LISEZMOI.txt`, sauvegarde de chaque fichier remplacé.
- Le pack se construit depuis un build validé (`make_pack.sh`), jamais depuis `Blur_test` (qui contient des essais
  et peut être écrasé, voir les grilles du 2026-11-24).
- **Numéro de version du pack** affiché dans la description des tuiles (« Reversed Maps v1 ») et écrit dans un
  fichier du pack : tous les joueurs d'une partie doivent avoir la même version (sinon routes ou listes absentes →
  plantage probable).
- Modules installables séparément plus tard (reverse, Blur 2, power-ups) si le zip devient trop gros.

### Étapes
1. **Valider le build en cours** (grilles réparées, murs/rampe en bloc `Route` dédié) : l'utilisateur l'essaie.
   Rien d'autre ne part dans le pack avant.
2. **Tuile « Reversed Maps » en LAN** : nouvel événement (clone d'un `MultiplayerEvent` de course), 25 courses
   (une par reverse, réglages de Powered-Up Racing), textes FR/EN/autres langues, image `PL_…` réutilisée d'abord
   puis image propre (`ui_frontend.bpr`). Ajouté à `system_link_playlists`. Construit par `make_reverse` (pas à la
   main dans `Blur_test`). Test : partie LAN seul (plugin `solo`), puis à deux PC.
3. **Pack commu v1** = étape 2 dans le zip ; essai d'installation / désinstallation sur une copie propre du jeu.
   **Décision (2026-11-26)** : LAN d'abord (AMAX ensuite). La v1 garde ce que le pack LAN a déjà : 19 IA en course
   perso (plugin `ai19`, `max_ai_per_console` 19) et la difficulté montée d'un cran (Normal / Difficile / Hardcore,
   fichiers `multiplayer_*.csv` : courses perso LAN et multi seulement, pas la carrière). Exception à trancher :
   `AI_STEERING` (`air.bin`, anti-zigzag) touche tous les profils, carrière comprise.
4. **Power-ups** : tuiles « Nouveaux power-ups : courses » et « … : arènes » (pas dans Community Events, probablement
   piloté par le serveur). Les power-ups passent par la DLL (`natif/`) : elle doit les activer **seulement** dans ces
   tuiles (lire l'événement en cours), pas partout. LAN uniquement (rappel Projet M : jamais en ligne tant que tous
   les joueurs n'ont pas la même DLL). Une même course peut être dans plusieurs tuiles si besoin.
5. **Blur 2** : préalable = un emplacement de niveau par map de Dubaï (aujourd'hui les 4 routes passent par
   `flat_earth` une à la fois, `b2install N`). Ensuite tuile « Blur 2 » comme l'étape 2.
6. **En ligne (AMAX)** — à étudier avant tout essai :
   - le serveur envoie-t-il `BlurTU1_bin.ts` (`TitleManagedStorageSettings`) qui remplacerait notre `multiplayer.bin`
     en ligne ? (capturer ce que reçoit le client, lecture seule) ;
   - comment le serveur regroupe les joueurs : par identifiant de playlist (`CommunityGroupId` dans les journaux),
     par `pack_version` / `matching_version` ? Il faut qu'un joueur sans le pack ne tombe jamais sur une reverse ;
   - **accord de l'équipe AMAX** avant de proposer une tuile moddée en ligne (leur serveur, compte de
     l'utilisateur). Aucun essai en ligne depuis le jeu principal ; jamais de lecture mémoire en ligne.
   Puis : ajout à `online_playlists`, essai à deux joueurs équipés du pack.
   **Indice (2026-11-26)** : le poisson d'avril d'AMAX (2025, réglages des mods changés « sur le serveur », sans
   téléchargement) montre que le serveur peut envoyer des données de `multiplayer.bin`. La tuile en ligne peut donc
   venir d'AMAX (et notre tuile locale être remplacée en ligne), mais les fichiers des maps (actorpack, `.aid`,
   collision, routes d'`amax.bin`) et la DLL des power-ups restent chez le joueur : le zip reste nécessaire. Piste :
   proposer nos maps au projet « Blur community patch » d'AMAX (voir `POWERUP_BEHAVIOUR_STUDY.md`, section 6).

**Risques** : nouvelle entrée dans les listes de playlists = format peut-être limité (taille du menu, images) ;
`amax.bin` / `multiplayer.bin` réécrits par d'autres outils (Map Builder) → `maplock`-like contrôle avant de packer.

## Journal

| Date | Avancée |
|---|---|
| 2026-09 | Format `.pak` résolu, `.loc` décodé, textures extraites et réinjectées |
| 2026-10-18 | KSLF résolu (noms, valeurs, références) ; chaîne mémoire des véhicules ; position, vitesse, voiture ; profils IA en mémoire |
| 2026-10-19 | Orientation ; formats « CP » des niveaux ; `.aid` décodés en entier (33/33) ; restes du DoubleTap ; dépôt GitHub créé |
| 2026-10-19 | Nœuds `.aid` compris : en-tête (position, largeur, axe latéral avec dévers) + 11 lignes parallèles (fraction, hauteur, longueur) |
| 2026-10-19 | Menus : listes explicites (`MultiplayerConfig.routes` = 30 routes jouables, paliers de carrière) ; 70 routes déclarées pour 33 `.aid` |
| 2026-10-19 | KSLF : encodeur des noms (aller-retour identique, 49 fichiers) ; modification de valeurs sur place (`blurxt.py --set`), non testée en jeu |
| 2026-10-19 | Écrivain KSLF complet : reconstruction identique (49/49), clonage, ajout à une liste ; test « JPN_MHaruna_7 » ajoutée au menu de course perso (hors jeu) |
| 2026-10-19 | Tri des 33 routes pour l'inversion : 1 saut sur boucle (Brighton 2), 2 doutes, 4 rampes sur raccourci, 26 sans indice (dont Haruna) ; hauteurs `.aid` parfois aplaties |
| 2026-10-19 | Système de fichiers : le dossier du jeu (couche 0) est consulté avant les paks (couche 1) ; chemins où poser nos fichiers |
| 2026-10-19 | Écriture des `.aid` : réécriture identique des 33 fichiers (`blurroute.build`) |
| 2026-10-19 | Haruna inversé généré (`aidreverse.py` → `jpn_mharuna_7.aid`) et vérifié hors jeu |
| 2026-10-19 | Mod Haruna inversé complet hors jeu : grilles en bas (actorpack), route `JPN_MHaruna_7`, menu course perso (`make_haruna_reverse.py`) |
| 2026-10-19 | Script de copie de test hors ligne (`make_test_copy.ps1`), sauvegarde Blur protégée ; simulation OK |
| 2026-10-19 | 1er essai en jeu : la montée n'est pas sélectionnable. La copie sans AMAX n'a plus le plugin `solo` (partie perso seul, F1). Menu course perso lu dans le code. Route renommée « Ascent » (texte inutilisé des devs), Index 3 |
| 2026-10-19 | Copie de test : AMAX hors ligne (chargeur Lua + plugin `solo`, sans module en ligne), `-Update` |
| 2026-10-19 | 2e essai : le menu affiche seulement « Descent ». Lu en mémoire : 30 routes, pas de `JPN_MHaruna_7` → fichiers en clair ignorés. Essai suivant : chemin `gamedata/gamedata/...`, puis Process Monitor |
| 2026-10-19 | Process Monitor : le pak passe avant le dossier (en clair = secours pour fichiers absents). Copie de test : les 588 fichiers de `gamedata.pak` posés en clair, pak à mettre de côté |
| 2026-10-19 | Sans `gamedata.pak` (tout en clair) : le jeu démarre, 31 routes au menu, « Ascent » (`JPN_MHaruna_7`) chargée. `make_test_copy.ps1` le fait seul |
| 2026-10-19 | 1re course « Ascent » : départ sur la grille d'origine (en haut), chute dans le lac. Uids des acteurs clonés renouvelés (`make_haruna_reverse.py`) |
| 2026-10-19 | 2e course : départ sur notre grille du bas, mais chute à travers la route (`RouteNumber` 7 = pas de physique de route). Passé à 1 |
| 2026-10-19 | 3e course : route solide, mais une colonne hors route et le fond de grille au-delà de la collision. Grille centrée et resserrée |
| 2026-10-19 | Descent enregistrée en roulant : le nœud `.aid` est un bord de la route. Inversion `.aid` corrigée (lignes IA exactes), grille replacée sur le sol mesuré |
| 2026-10-19 | **Ascent fonctionne en jeu** (départ, IA, bonus). Textes Start/Finish replacés selon la règle de l'original (Finish était ~90 m trop loin) |
| 2026-10-19 | `Tester le mod.bat` / `Jouer en ligne.bat` : sauvegarde et restauration automatiques autour des tests (essais à blanc OK) |
| 2026-10-19 | Format `.bpr` (images d'interface) décodé et réécrit ; image de présentation « Ascent » ajoutée (`JPN_MHaruna_7`) ; copie de test : `root.pak` aussi en clair |
| 2026-10-19 | Image Ascent noire (ajoutée en fin de fichier) → emplacement d'un doublon réutilisé. Grilles avancées à la porte, textes Start/Finish replacés, mesures sur l'axe central |
| 2026-10-19 | `.bpr` : changer la taille des noms décale toutes les images (corruption). Correctif : remplacement en place d'un doublon. Relevé des lignes Start/Finish en Descent en cours |
| 2026-10-19 | `.bpr` : les données commencent juste après les noms (décalage de 1 392 o corrigé, vu grâce à l'image en jeu). Image Ascent régénérée, logo en bas à gauche |
| 2026-10-19 | Image Ascent vue en jeu. Lignes peintes mesurées en Descent : textes et grille calés dessus. Encodeur DXT1 maison (flèche plus lisse) |
| 2026-10-19 | Images OK en jeu, textes OK. Arrivée trop tôt / grille dans la porte : portes Start/Finish déplacées sur les lignes peintes (`move_gate`) |
| 2026-10-19 | Portes déplacées : départ et arrivée « mieux mais pas parfait » (petit écart restant, jugé acceptable). Ascent utilisable |
| 2026-10-19 | Générateur commun `make_reverse.py` (toutes les routes en une passe ; Haruna identique à l'octet). 2e route : **Brighton 1 inversée** (`UK_Brighton_1R`, « Route 1 Reverse »), 1re boucle, vérifiée hors jeu |
| 2026-10-19 | Brighton 1R en jeu : ligne/porte OK, mais grille multi dans l'ancien sens (places `NewStartPosition*` ignorées). Places reconnues par leur type ; corrigé |
| 2026-10-19 | **Brighton « Route 1 Reverse » fonctionne en jeu** : bon sens, bien placés. 1re boucle inversée. Suite : routes à une jonction (support des jonctions dans `aidreverse`) |
| 2026-10-19 | Limite d'IA en LAN : `max_ai_per_console` 4 → 19 (seul : jusqu'aux 18 IA du menu). Plus de 20 voitures : limite moteur, non |
| 2026-10-19 | **18 IA seul en LAN : confirmé en jeu** (`max_ai_per_console` = 19). Au-delà de 20 voitures : limite du moteur |
| 2026-10-19 | Scripts Lua des menus trouvés dans `Blur.exe` (archive BZUI, 144 scripts) et extraits. Plafond Max AI 18 = constante ; plugin AMAX `ai19` livré avec le mod de test |
| 2026-10-19 | **19 IA en course perso seul (20 voitures) : confirmé en jeu** (plugin `ai19` + `max_ai_per_console`) |
| 2026-10-19 | Essai 49 IA : le jeu coupe à 20 voitures (plafond moteur). Retour à 19 |
| 2026-10-19 | IA, essai 1 : référence Hard mesurée (Brighton 1, 3 tours). Profils Difficulty 1-10 identiques. CSV « élite » (Tier 10 Skills partout) prêt |
| 2026-10-19 | IA, essai 1 : profil élite = mêmes temps que la référence (< 1 s). Rythme imposé par le Race Director. Suite : essai 2 (rattrapage / plafond de vitesse) |
| 2026-10-19 | IA, essai 2 prêt : ligne des facteurs à 1,2 pour toutes les IA (Hard), profils d'origine |
| 2026-10-19 | **IA, essai 2 : facteurs 1,2 → IA nettement plus rapides** (médiane −13 s sur 3 tours). La ligne des facteurs = plafond de vitesse |
| 2026-10-19 | IA, essai 3 : facteurs 1,5 ≈ 1,2 (gain saturé, limite physique des IA). Plafond utile ~1,2 |
| 2026-10-19 | IA : essais clos, jugés **échec** par le joueur (testé sur une autre carte : le rattrapage n'est pas vraiment corrigé, un autre paramètre est en jeu). Copie remise au Hard d'origine. Suite : DoubleTap |
| 2026-10-19 | DoubleTap : données complètes, effets recyclés en capacités de boss, déclencheur d'origine orphelin. 2 essais par les données proposés |
| 2026-10-19 | DoubleTap, essai 1 : `pickups.bin` Normal → niveau DoubleTap pour Mine, Shunt, Shock, Bouclier, Nitro (10 octets) ; dans la copie |
| 2026-10-19 | DoubleTap essai 1 : les IA utilisent les bonus DoubleTap sans souci, mais **plantage dès que le joueur utilise un bonus**. Recherche bonus par bonus (Bouclier seul d'abord) |
| 2026-10-19 | DoubleTap : Bouclier seul OK pour le joueur. Test suivant : Bouclier + Nitro |
| 2026-10-19 | DoubleTap : Nitro en DoubleTap = pas de plantage mais aucun effet (réglages d'un autre type ; la faille passe par la capacité BossNitroRift). Test suivant : Bouclier + Mine |
| 2026-10-19 | DoubleTap : Mine OK pour le joueur (dure ~3 s, mêmes dégâts que la normale). Test suivant : Bouclier + Shunt |
| 2026-10-19 | DoubleTap : **Shunt = plantage** quand le joueur l'utilise (réglages incomplets). Test suivant : Bouclier + Shock |
| 2026-10-19 | DoubleTap, bilan : Bouclier 12 s OK ; Mine OK mais éphémère ; Shock sans différence ; Nitro sans effet ; Shunt plante. Faille du nitro : voie BossNitroRift |
| 2026-10-19 | Restes de développement : menu de débogage complet (verrou `UIGlobals.DevMode`), triche chrome inachevée, mode « Motor Mash » coupé, notes de devs ; pistes IA « coupées » = doublons |
| 2026-10-20 | Hard « sans bridage » (facteurs 1,2 + profil 900 pour toutes les IA) et « Evil Shannon » (avatar + profil ultime) dans la copie, à tester |
| 2026-10-20 | Vitesse des IA : sujet clos. Freinage après nitro expliqué (vitesse cible calculée au chargement depuis la physique de chaque voiture, frein forcé au-dessus) ; aucun levier « IA seulement » en course perso sans toucher à l'exe ; en carrière, `OverrideAISurfaceValue` 1,5 testé sans effet sur le freinage (retiré). Gardé : direction amortie, Hard sans bridage, meute de rivales. Outils `racegaps.py`, `aispeedrec.py` |
| 2026-10-20 | Musique : banques `.baf` décodées / encodées (`blurbaf.py`), contrôleur JBOA compris en partie ; 24e morceau de course ajouté et entendu en jeu (`make_music.py`). Suite : musique qui réagit aux actions (nitro, épave, place) |
| 2026-10-21 | Musique : sélecteur limité à 32 (coupé en deux), départ de course corrigé, 8 morceaux retirés (36 au total). Lecture du code de Blur Map Builder (MDPRO) : signature des paks, `.aid` complet, insertion triée dans les `.bin` |
| 2026-10-22 | Russian Hill Route 1 Reverse OK en jeu ; projet G (choix des chemins par les IA) ajouté |
| 2026-10-23 | New York à l'envers OK en jeu : Route 2 Reverse et East River Run (rampe invisible ajoutée à la collision) |
| 2026-10-23 | Passation : docs/PASSATION.md (règles, méthode, tâches en cours dont l'option musique « non » à 3 niveaux) |
| 2026-10-23 | Musique : modes oui / partiel / non implémentés ; variables type 20 référencées depuis les objets type 42, reconstruction et relecture JBOA réussies |
| 2026-10-23 | Essai en course, mode « non » : effets sonores persistants lors de l'activation des bonus sauf nitro et bouclier ; son également modifié à très faible niveau de vie. Identifier puis neutraliser ces deux sources dans `finalsubmix.dat` |
| 2026-10-24 | BPR agrandi : ajout de vignettes avec offsets relatifs alignés sur 16, aller-retour sans ajout byte-identique et 226 images originales préservées avec un ajout. Premier lot de quatre routes inversées installé hors ligne |
| 2026-10-24 | Tokyo Bayshore Reverse corrigé par recalage des grilles sur les hauteurs des lignes MainLoop ; correction confirmée en jeu par l'utilisateur |
| 2026-10-24 | Sausalito 1 Reverse et Sausalito 2 Reverse générées et installées avec le lot précédent ; test en jeu en attente |
| 2026-10-26 | Vignettes blanches expliquées (liste chaînée du `.bpr` terminée par 0 sur l'ancienne dernière entrée) et corrigées : **vignettes OK en jeu** |
| 2026-10-26 | Toutes les routes inversées générées (30, dont Seafront Strip, The Money Run, Harbor Freeway) : 60 routes au menu, **toutes se lancent** |
| 2026-10-26 | Chutes au départ : la course perso utilise la grille **multi**. Sol mesuré en roulant les routes d'origine (`trackrec.py --all`) ; grilles recalées dessus (`gridreverse`, clé `ground`) pour City Breach, Speedway, Highland Charge, Stormdrain Surge, Bay Area Tour (à vérifier en jeu) |
| 2026-10-26 | Projet I : plugin `musicctl` (suivant / pause par l'option « Musique », via `MusicTypeResetScript`) ; L3/R3 à remplacer par des touches libres. Liste des 78 sons inutilisés (`docs/SONS_INUTILISES.md`) |
| 2026-10-26 | Projet J : `.stm` de Hot Pursuit Wii décodés (route séparée du décor, `stm2obj.py`, Dubaï exporté) ; Map Builder n'importe pas de maillage (ligne centrale `map.json`) ; prochaine étape : tracé HP → `.blurmap` |
| 2026-10-26 | Projet J : route 1 de Dubaï (Hot Pursuit) → Map Builder (dossier séparé) → fusion par-dessus nos mods (`make_nfs_map.py`), installée dans Blur_test, à tester en jeu |
| 2026-10-27 | Projet J : textures HP décodées (CMPR, C8), matériaux des maillages, générateur de `.model` de taille libre (`blurmodel_write.py`) ; 1er immeuble HP installé dans Dubai Loop, à tester |
| 2026-10-27 | Projet J : **route de Dubaï (Hot Pursuit Wii) visible et roulable dans Blur** (collision HP, 11 modèles générés de même taille, identifiants uniques ; crash 0x6DB2EB résolu) |
| 2026-10-27 | Projet J : décor HP de Dubaï chargé en jeu (122 modèles) ; restent la liaison des textures du décor et les performances (découpage par zone, distance d'affichage, LOD) - en pause |
| 2026-10-27 | Projet J : NFS Studio, réglage par rangée de bonus (nombre 1-9 et type, champs `n` / `type` de Map Builder), affiché sur le cube ; à vérifier en jeu |
| 2026-10-27 | Projet J : UV HP = s16 / 2048 (prouvé par le VAT des captures FIFO), corrige les textures répétées 2×2 |
| 2026-10-27 | Projet J : shaders de Blur recensés (objets vs `.levelrender`) ; plan pour embellir les cartes NFS (gabarits néon / eau / relief, multi-matériaux, ombre précalculée) |
| 2026-10-27 | Projet J : transparence des textures HP gardée en jeu (DXT1 1 bit) ; plantes sans collision ; à vérifier en jeu |
| 2026-10-28 | Projet J : arbres sur le shader des plantes de Blur (transparent noir en jeu) ; tracé sous le sol de référence accepté (voiture en vol corrigée) ; à vérifier en jeu |
| 2026-10-28 | Projet J : carte noire et lenteurs : shader des plantes annulé, nature retirée du décor, modèles à la taille réelle, collision à 40 m, réglages avancés repliés dans NFS Studio. **EN PAUSE, à reprendre** : reconstruire Location45 (NFS Studio relancé), tester en jeu (noir, fluidité, décor) ; si encore lent : atlas 512x512 (CELL 64), VERTS plus bas ; ensuite gabarit néon, lumières / animations (lampadaires) |
| 2026-10-28 | Voitures : jantes dans `wheels/<voiture>.model`, phares = éléments `e_*Light*` (shaders `veh_Light`, textures on/off), transparence via `veh_Alpha` / `veh_Glass` ; demandé par Splat (LBPU, Vehicle Maker) |
| 2026-11-02 | Projet J, étape 0 (reproductibilité) : correctif Map Builder versionné (`vendor/map_builder/`, s'applique sur un zip 1.0.0 propre), chemins centralisés dans `config.py`, Dubaï reconstruit 3 fois (2 avant, 1 après) : 139 fichiers identiques octet par octet. Problèmes restants dans `docs/NFS_STUDIO_REPRO.md` §5. **En attente de validation** |
| 2026-11-02 | Projet J, étape 1 (diagnostic P1, Dubaï) : grillage = alphaTest sur les vitres à envmap (studio) et vitres retirées par see_through (export, 163 295 triangles) ; 8 pâtés présents seulement en LOD (absents des deux) ; faces, profondeur et décodage hors de cause. **En attente de validation**, rendu en jeu à vérifier |
| 2026-11-02 | Projet J, P1 phase A : vitres à reflet sans alphaTest dans NFS Studio (affichage seul, export inchangé), vérifié sur Dubaï et Rio dans le studio |
| 2026-11-03 | Projet J, P1 phase B (diagnostic) : see_through décide par texture sans voir le reflet ; vitres gardées = +6 modèles à Dubaï, limites tenues ; une vitre gardée doit avoir une case d'atlas opaque. Visibilité Blur : PVS + portails pour le décor statique, nos modèles sont des acteurs (distance). **Proposition en attente de validation** |
| 2026-11-03 | Raccourcis IA inversés validés en jeu (Tokyo) puis appliqués à toutes les routes ; Urban Belt Reverse mis de côté |
| 2026-11-03 | Projet J, P1 phase B (correction) : vitres à reflet (envmap.tex) gardées avec case d'atlas opaque, par matériau ; collision et Location45 inchangés ; Dubaï +6 modèles (91, 65 000 sommets), Rio 61. Point ouvert : LSData/LSTree dépendent de l'ordre des constructions. **À essayer dans Blur_test** |
| 2026-11-03 | Chat vocal : gadget HUD `UIMultiplayerSpeaking` (calque `MP_SPEAKING`) présent dans Blur.exe PC, sans VoIP trouvée |
| 2026-11-03 | Projet J : essai en jeu de Dubaï phase B (vitres OK) ; diagnostic lignes blanches (sommets en T de tile_split + atlas sans marge), collision (murs à normale dos au tracé, maillage visuel, vitres non solides), performances, visibilité (décor > 300 m non exporté). Rien de corrigé |
| 2026-11-05 | Reverse : raccourcis IA ramenés à Tokyo (chutes ailleurs), 5 routes retirées, minimap de course des reverse (copie des formes `_game.ipf`, validée en jeu), flèches Tokyo : chevrons non identifiés (décor), respawn non réglable sans patch d'exe |
| 2026-11-07 | Respawn bloqué / sens inverse : réglages `HandOfGodParameters` dans `rldatabase.bin` (pas d'exe) ; `edits/norespawn.py` installé dans Blur_test, à tester en jeu |
| 2026-11-05 | Pack LAN réversible (`lan_pack/`) : installateur / désinstallateur testés hors jeu (retour à l'identique). Ensuite : Hardcore, onglet Reverse |
| 2026-11-05 | Hardcore construit (studio12, installé dans Blur_test, pack LAN rafraîchi). Ensuite : test en jeu, embranchements reverse map par map |
| 2026-11-05 | Route 66 reverse : murs invisibles (dont un tracé enregistré qui ferme un chemin), puis premiers objets ajoutés à une carte existante (néons bleus, `neon.py`) |
| 2026-11-09 | Projet K : feuille de route (murs/rampes de toutes les reverse → tracés IA roulés → IA entraînée → buff des IA par paramètres) |
| 2026-11-09 | Projet K : idée d'IA buff par observation des joueurs (trajectoires, esquives, bonus) traduite en `.aid` + paramètres de profils |
| 2026-11-09 | Projet K : IA buff = fusion profil d'origine × style joueur, poids différent par IA (pas de clones) |
| 2026-11-09 | Boost d'adhérence IA : effet réel dans les grands virages serrés (observation joueur), invisible dans la moyenne du tour |
| 2026-11-09 | Projet K : joueur enregistré en physique d'origine seulement ; IA = style joueur simplifié, virages serrés gardés à l'IA |
| 2026-11-09 | Prototype Blur 2 (X360) inspecté : sain, même moteur en gros-boutiste, 32 cartes inédites (conversion à écrire) |
| 2026-11-09 | Blur 2 : level.level et physics = PC inversé, voitures = 2 véhicules de trafic seulement ; Map Builder récent intègre des véhicules (à récupérer) |
| 2026-11-09 | Blur 2 du 10/11/2010 : sain, maps plus avancées (Dubaï, Hong Kong, Miami, Ski Resort, LA Freeway), IA de Liverpool, table voitures refaite ; pak X360 en LZX |
| 2026-11-09 | Décodeur LZX X360 (`lzx.py`) ; Blur 2 novembre : 45 voitures refaites (Veyron, FXX, GT-R…), 10 modèles dont la BMW M3 Concept Race complète |
| 2026-11-09 | Blur 2 : root.pak X360 lu (morceaux LZX/stockés), BMW M3 Concept Race extraite = M3 Drift de Blur 1 retravaillée, textures manquantes |
| 2026-11-09 | Découverte de BlurRebuilt (uKER) : Blur recompilé depuis la source fuitée, branche blurx orientée Blur 2 (Kanzen, Dubaï) |
| 2026-11-09 | Décor de Dubaï (Blur2DubaiTest) dans la map Marina : 119 modèles à atlas (`b2decor.py`, `make_b2_map.py --decor`), installé dans Blur_test, à essayer en jeu |
| 2026-11-09 | Marina avec décor essayée en jeu : charge et roule ; vitres noires corrigées (alpha opaque des matériaux à reflet), reste éclairage, ciel, chemins secondaires |
| 2026-11-09 | Marina : objets inutiles retirés (autres routes, effets, icônes de bonus), 4 chemins secondaires officiels, ciel Amboy ; restent vrai ciel, éclairage, transparence |
| 2026-11-10 | Marina : bords calés sur les murs de collision, éclairage approché (lightmap A + soleil, atlas 1 024), LA River ; à essayer en jeu |
| 2026-11-10 | Marina : départ sous la map = trou de la collision Unity ; ligne déplacée au vrai portique Start/Finish de Blur 2 (start_m 131) |
| 2026-11-10 | Marina : bords issus de la conduite le long des murs (--drive), éclairage approché retiré, collision à 150 m ; à essayer en jeu |
| 2026-11-10 | Éditeur des tracés Blur 2 (`b2track.py`, « Tracés Blur 2.bat ») + `make_b2_map --track` : l'utilisateur corrige route et embranchements à la main |
| 2026-11-10 | Éditeur des tracés : toutes les villes Blur 2, journaux de conduite par route (et en direct), construction + installation depuis la page, vue 3D |
| 2026-11-10 | Éditeur des tracés, surfaces praticables étape 1 : polygones libres (dessin, sommets, propriétés, simplification), enregistrés sous `areas`, rien d'exporté |
| 2026-11-10 | Studios web : priorité 1 sécurité et protection des travaux (studio_safe.py, 37 tests), voir docs/SECURITE_STUDIOS.md |
| 2026-11-10 | Marina en mode mixte : façades cuites avec la formule du shader Blur 2, sols en atlas nets ; à essayer en jeu |
| 2026-11-10 | Comparaison des builds Blur 2 du 4 et du 10 novembre : Dubaï plus avancé le 10 (lightmaps, IA) ; le 4 apporte bonus et métadonnées IA (wallride, tunnel) + audio X360 |
| 2026-11-10 | Compléments du 4 novembre (b2nov04.py) : 83 bonus hors Marina, wallride et tunnel situés sur Marina (virage sud-ouest) |
| 2026-11-10 | Fusion 10/4 nov : 100 bonus du 10 gardés, 83 du 4 écartés (ancienne version d un groupe), wallride/tunnel compatibles avec l IA du 10 ; effet en jeu à tester |
| 2026-11-10 | Audit rendu Blur 2 + prototype hors jeu (b2proto) : lightmap aux sommets + textures d origine ≈ rendu Blur 2 ; looping = surfaces GravityBend |
| 2026-11-10 | Couleurs de sommet Blur 1 : ordre R,G,B,A confirmé (normales 60/60, Shunt rouge, alpha), lecteur multi-flux blurmesh.py (1 759/1 763 modèles) ; espace sRGB/linéaire à tester en jeu |
| 2026-11-11 | Couleur de sommet ajoutée au gabarit (add_colour, stride 24, default_NB_NL) ; panneau de gris installé dans la copie Blur_vcolor (pas Blur_test) ; capture en jeu à faire |
| 2026-11-11 | Crash Blur_vcolor analysé (crashdump.py sur le minidump WER) : remplissage de 0 octet avant les sommets de nos modèles (moteur : 5 à 20) ; correctif proposé, non appliqué |
| 2026-11-11 | Remplissage des flux corrigé (5 à 20, aligné sur Scene, règle empirique) ; 148 modèles réinstallés et vérifiés dans Blur_vcolor ; capture en jeu attendue |
| 2026-11-11 | Panneau couleur de sommet en jeu : charge, couleur lue (ordre R,G,B confirmé), mais effet partiel (pas un produit) et image saturée ; sRGB/linéaire non tranché |
| 2026-11-11 | 2e essai couleur de sommet installé dans Blur_vcolor : 3 panneaux à 15 m (lumière du matériau 0 / 30 / 110) + référence à 40 m ; captures attendues |
| 2026-11-11 | 2e essai en jeu : couleur de sommet × texture quand la lumière du matériau est 0 ; cette lumière s'ajoute sans passer par la couleur ; même espace que la texture, gain ≈ 2 |
| 2026-11-11 | Preuve de concept lightmap → couleurs de sommet : nervures de la tour (draws_d0154) dans Blur_vcolor, lumière du matériau 0 ; captures attendues, pas de généralisation |
| 2026-11-11 | 2e preuve de concept : mur de béton de la tour (draws_d0088) subdivisé niveau 2, écart hors jeu 2,9 contre 16 sans subdivision ; installé dans Blur_vcolor, captures attendues |
| 2026-11-11 | Limites du conteneur (essais G1 à G3b, Blur_vcolor) : 65 504 sommets et index 16 bits non signés confirmés en jeu ; tailles de modèles différentes acceptées dans cet ensemble de 148 acteurs (G3b préliminaire, 263,8 → 10,87 Mo sur disque, aucun benchmark) ; limite de 144 acteurs = Map Builder ; matériaux multiples et nombre d'acteurs pas encore essayés |
| 2026-11-12 | G4, matériaux multiples et plages de distance (Blur_vcolor, captures) : 2 puis 4 matériaux dans un modèle natif réécrit (S1, S2) ; plages de distance par maillage indépendantes (T1, T2) ; texture 256 × 512 confirmée (ordre de l'en-tête) ; le champ de matériau d'un maillage est lu, et appliqué selon l'ordre des sommets (T3, probable, 2 gabarits) |
| 2026-11-12 | G5 : première façade réelle de Dubai Marina (Blur 2, `i0046`, 4 matériaux) convertie et validée en jeu (G5b à G5d) ; géométrie et matériaux affichés correctement (textures matériau mates (41, 0, 49), `u5` de chaque enregistrement) ; la règle « ordre des sommets » de G4 est contredite : la règle générale d'affectation des matériaux reste non résolue |
| 2026-11-12 | Fouille des prototypes Blur 2 (lecture seule) : `.xex` devkit déchiffrés (clé AES nulle), assertions signées par les développeurs, `.loc` X360 lus ; route 4 de Dubaï nommée officiellement « Route 04 - Marina » ; aucun message d'adieu ; rapport `blur2_aid\easter_eggs\rapport.md` |
| 2026-11-12 | G7, témoin `fence01` sur `road_21_34` (Blur_vcolor, captures) : crash au chargement causé par mon script (table d'instances de matériaux prise pour une boîte, `Blur.exe+0x2F0140`, 4 dumps), corrigé dans R3c qui charge (cadre visible) ; R3 + R5 : bâche affichée mais avec de grandes zones manquantes ; R3 + R5 + R6 : surface complète, des deux côtés, couleur correcte ; `default_NB_NL_NM_NV` = test d'alpha confirmé ; instance 1 = tubes, instance 2 = bâche ; éclairage ambiant absent (hypothèse ouverte : variante `LN` seule déclarée par le niveau) ; P1 retiré, fichiers et empreintes dans `blur2_aid/G7/` |
| 2026-11-12 | Musique, mode « non » : les deux restes trouvés et neutralisés hors jeu : baisse de volume du décor, des IA et de la réverb sur chaque bonus (`finalsubmix`) et second étage d'effets `finalperksubmix.dat` (bit crusher, ring mod, flanger, passe-bas, passe-haut des bonus et de la santé faible) ; à tester en course |
| 2026-11-13 | Musique, mode « non » : plus de baisse sur les bonus (confirmé en jeu) ; son aigu en état critique = passe-haut santé de `finalperksubmix`, coupé sur l'entrée du filtre (la constante dans `HighPassFinal` ne prenait pas) ; à tester |
| 2026-11-13 | Musique, mode « non » validé en jeu : plus de baisse sur les bonus ni de son aigu en état critique (le battement de cœur a aussi disparu, accepté) ; chantier musique terminé |
| 2026-11-13 | Pack musique pour la communauté (`music_pack/`, `Blur_Music.zip`, en anglais) : playlists perso, touche suivant, effets on/partial/off, désinstallation à l'identique ; testé hors jeu sur un faux dossier ; à essayer sur une vraie installation et en ligne avant publication |
| 2026-11-13 | Pack musique : `Launch Blur.bat` retiré (les joueurs lancent par TextMod…) ; départ aléatoire du mélange à chaque session, dans le contrôleur (`random_start`), installé dans Blur_test, à confirmer en jeu |
| 2026-11-13 | Pack musique, retours d'un testeur : numba manquant (installé et vérifié avant de toucher au jeu) ; sauvegarde déplacée dans `Blur_Music_backup` (survit à une mise à jour du pack), README : mise à jour et récupération ; cycle installation / remplacement du pack / désinstallation retesté hors jeu |
| 2026-11-13 | Pack musique : reprise automatique d'une ancienne installation interrompue (question Y/N, paks remis, fichiers en clair identiques au pak repris comme ajoutés) ; état du testeur reproduit hors jeu : reprise, installation, désinstallation = identique à l'origine |
| 2026-11-13 | Pack musique, alerte antivirus chez un testeur : version douce (plus d'auto-élévation ni de winget dans les .bat) ; vrais .bat testés hors jeu, retour identique ; Defender : aucune menace ; à revérifier chez le testeur |
| 2026-11-13 | Pack musique : un fichier en clair déjà présent n'est repris (et supprimé à la désinstallation) qu'en reprise d'installation interrompue (réponse Y), plus jamais en installation normale (anciennes extractions du joueur) ; testé hors jeu : fichiers extraits autrefois et .bat perso conservés |
| 2026-11-13 | Pack musique : empreinte sha1 de chaque fichier extrait (`added.txt` = chemin, tabulation, sha1) ; la désinstallation laisse en place et signale un fichier modifié depuis (autre mod) ; testé hors jeu |
| 2026-11-13 | Audit A, environnements et éclairage de Blur 2 (lecture seule, pas d'essai en jeu) : réglages déplacés dans `environmentalsettings.bin` (lien `tracks.bin`), `LightingSettings` de même structure que Blur 1 (188 o) ; ciel, cubemap et échantillons séparés ; 31 août = format Blur 1 (`CubePt2`, `LSData` 24 o), novembre = `CubePt3` + 16 o ; seule ambiance propre à Dubaï en août (`HFD_HemiClouds16`, `Dubai_Sunny_LUT_01`, 73 357 échantillons) ; 3 pistes de portage ; rapport `docs/blur2/audit_environnements/` |
| 2026-11-13 | Pack musique, alerte antivirus identifiée : `Trojan:Script/Wacatac.B!ml` (verdict cloud de Defender) au téléchargement depuis Discord, même sur la version douce ; non reproductible en scan local : faux positif de réputation. À faire : déclarer à Microsoft, choisir un autre hébergement |
| 2026-11-13 | Pack musique publié : dépôt public GitHub `Ov3r-MAG1STR4L/blur-music-pack`, release `v1.0` (zip identique au local, aucune menace au scan Defender après téléchargement) ; reste à vérifier un téléchargement par navigateur chez un testeur |
| 2026-11-13 | Projet L (popup du morceau en cours) : étude sur les 144 scripts BZUI ; affichage probable via clé `.loc`, morceau en cours illisible par le Lua ; tout dépend d'un essai `music_type` en jeu |
| 2026-11-13 | Projet L : sonde installée dans Blur_test (`music_probe.py` : graphe MusicType 2/3, clé `hud.loc` 0x0B1E0001, plugin `musicprobe` sur R3 / touche 8 ; `Tester le mod.bat` ne remélange plus tant qu'elle est là) ; essai en jeu à faire |
| 2026-11-13 | Projet L, sonde 1 en jeu (LAN) : **le plugin peut choisir le morceau** (`music_type` 2 / 3 → morceaux A / B entendus) ; `UIText.X` = hash `.loc` confirmé ; popup de rang absente hors ligne : sonde 2 d'affichage à faire |
| 2026-11-13 | Projet L : texte `.loc` par hash **affiché en jeu** ; popup de montée de rang (centrée, animée) retenue pour « morceau en cours » ; reste : titre et icône de la popup, détection de fin de morceau, conception |
| 2026-11-13 | Projet L intégré (musicctl 0.3) : bandeau bas gauche placé par le joueur, titres depuis les tags, le plugin choisit et suit les morceaux (début de course, fin de morceau, double L3 / ç / à) ; installé dans Blur_test, à tester en jeu ; pack adapté (gamedata.pak) |
| 2026-11-13 | Bandeau finalisé (fond en 3 morceaux, traînée bleue shp_FanSwirlWin placée par le joueur, suivi entre courses, correctif pause) ; pack testé hors jeu avec gamedata.pak (blurloc et modèle du plugin manquaient, corrigés) ; **release GitHub v1.1** publiée |
| 2026-11-13 | Correctif pause du bandeau confirmé en jeu ; crédit à Gongas (idée du bandeau) sur GitHub (README, notes v1.1) et dans le README du pack |
| 2026-11-14 | **Release v1.1.1** : traînées en alternance, titres des morceaux d'origine, pack tolérant (Blur_Music à côté du jeu, ffmpeg dans tools\ffmpeg ou winget, Python hors PATH) après les retours de joueurs |
| 2026-11-14 | **Avis de mise à jour** : `pack.py` interroge GitHub (releases/latest, 3 s max) au lancement de « Choose music.bat » et affiche le lien si une version plus récente existe ; rien n'est téléchargé, silencieux hors ligne. Penser à monter `VERSION` à chaque release |
| 2026-11-14 | **Release v1.2.0** (avis de mise à jour) publiée sur blur-music-pack ; README public complété |
| 2026-11-14 | **Release v1.2.1** (publiée) : un joueur ayant installé avec une ancienne version (sans `gamedata.pak`) plantait sur `Blur_Music_backup\data\gamedata\...\hud.loc` introuvable : `prepare()` s'arrêtait dès `installed.txt`. Ajout de `upgrade()` : déballe seulement les archives de `PAKS` dont les originaux manquent dans `data` (sauvegarde du seul `hud.loc` du joueur, noté dans added/renamed pour la désinstallation). Testé sur un faux dossier de jeu : mise à niveau, deuxième lancement sans effet, désinstallation complète |
| 2026-11-16 | Lecture des dépôts publics d'Aib0t / Amax-Emu (pubs, avatars, FPS, journaux de course) : notre `Blur.exe` = celui d'AMAX (même SHA-1), 10 adresses vérifiées ; code source de Blur public depuis mai 2026 selon Aib0t, et build PS3 avec symboles : à chercher ; section « Sources AMAX » de CONNAISSANCES |
| 2026-11-16 | Recherche : le code source cité par Aib0t = la fuite publiée dans `uKER/BlurRebuilt` (`code/amax/game/Game/GameWorld/GameWorld.cpp`, `AdvertManager.cpp`, `GamerPictureManager_Pc.cpp` présents, moteur « Mercury ») ; build PS3 avec symboles non trouvée en ligne (TCRF ne décrit qu'une « PS3 Final Debug » de 2019) ; rien téléchargé |
| 2026-11-16 | Code source de Blur cloné pour lecture dans `Jeux_WII/blur_source/BlurRebuilt` (commit 87aa6861, 20 206 fichiers, hors dépôt) ; `C_GameWorld::CalcNumberOfSteps` trouvée (GameWorld.cpp l. 2488) |
| 2026-11-16 | Scan de Blur Map Builder 2.5.0 (C#) : `.aid` = 11 drapeaux de route et 9 règles d'embranchement dynamique dans le code source (Md n'en écrit que 5) ; REBORN = 7 changements, empreinte = notre Blur.exe ; pistes pour aider Md dans CONNAISSANCES |
| 2026-11-16 | Lecture des outils de Bizarre Creations (fuite) : `.levelphysics` = format Gravity (type 2 = boîte, 6 = cylindre, 7 = composite, fin 0x0FFFFFFF) ; seul `gamedata.pak` est signé (RSA), root/models/shaders/root_streaming non ; `.level` exporté = Header + MdlDat ; acteurs max 512 |
| 2026-11-16 | Correction globale du dépôt : 14 sondes dans `archive/`, imports morts retirés, arrêt propre des serveurs de test (21 + 59 tests au vert), trois studios ouverts sans erreur ; docs : sections pochette / message de fans remises sous le projet L, README (studios, musique, tests), état des capacités, passation marquée datée |
| 2026-11-16 | Shaders d'objets lus dans la fuite : suffixe `_NL` = sans lightmap ; couleur de sommet = couleur² × albédo (gamma 2, codage Marina à corriger : `255 × sqrt(lumière / exposition)`) ; `_ipr0` R = spéculaire, G = émissif, B = Fresnel ; objets `_NL_NV` éclairés par le nœud SH du niveau (explique fence01) ; découpe alpha 0,5 ; aucune gravité collée dans le code de Bizarre (outil d'uKER) |
| 2026-11-16 | Marina lot 1 installé dans Blur_test, à essayer en jeu : `b2lit` (textures tuilées nettes, lumière Blur 2 en couleurs de sommet, codage gamma 2), 193 modèles dont 51 acteurs ajoutés au-delà des 144 de Map Builder (`extra_actors`, `insert_uid`) ; limite du jeu = 10 000 acteurs (`MAX_NUM_ACTORS`), pas 512 |
| 2026-11-16 | Marina lot 1 essayé en jeu : fluide, décor complet (acteurs au-delà de 144 confirmés), éclairage visible ; à corriger : reflets, transparences, décor manquant par endroits, bonus (centre de route, types en rotation), téléportation en boucle = passages sur murs du virage sud-ouest (gravité collée d'Unity absente de Blur 1) |
| 2026-11-16 | Gravité collée aux murs : DLL `natif/b2gravity` (crochet à 0x453BEF dans `C_VehicleActor::Update`, gravité propre à chaque voiture d'après le code source), 23 zones tirées des conduites Unity, seuil « retournée » 0,45 → 0 dans Blur_test ; installée, à essayer en jeu |
| 2026-11-16 | Railgun (Projet M) : un 12e bonus est infaisable (énumération `E_PICKUP_TYPE` partout, `GetPickupType` = premier du type) ; prototype = le Bolt modifié : DLL `natif/railgun` (1 tir : `GetNumShotsAwarded` 0x4699F0 + 3 copies ; traverse les voitures : `KillPickup` sauté en 0xBECB2A ; traverse les murs : test de mur en 0xBE654B) + `pickups.bin` #796 (600 m/s, rayon 0,4, 150 dégâts) ; installé dans Blur_test, à essayer en jeu |
| 2026-11-16 | Marina lot 2 installé (faces doubles, transparences DXT5, cartes matériau, 263 modèles) + DLL de gravité v2 (compensation au sol) ; Blur 2 : Blindfire = Bolt, Bomb = Mine, Javelin et Icewall = vrais nouveaux bonus ; conduite au plafond de Blur 2 identifiée (`CeilingRidingControl`, 40-70 mph) ; à essayer en jeu |
| 2026-11-16 | Railgun v2 : à la place du SuperShield (bonus coupé mais câblé : énumération, HUD, nom), Bolt rendu normal ; DLL 11 sites (tirage 0xB5B497, ramassage IA 0x47CC60, `CreatePickup` 0xBAB600, constructeur du Bolt, `Trigger` par vtable, `GetDamageToApply` 0xBA8CC0) ; dégâts dégressifs, bouclier cassé, pièces détruites ; délai 1,5 s, HUD blanc titane, nom RAILGUN, son maison ; construit, à installer (jeu ouvert) puis essayer |
| 2026-11-16 | Railgun : délai 1,0 s, son = charge de l'utilisateur + tir plasma + boom et descente du vrai `ShuntFire` (pickups.baf) ; installé dans Blur_test |
| 2026-11-16 | Railgun : son A (titane) pour le tir avant, B (lourd) pour le tir arrière ; tir arrière plus rapide (0,5 s contre 1,0 s), délais posés par la DLL dans la structure de création (+0x10) ; pickups.bin d'origine ; installé |
| 2026-11-17 | Railgun : effets propres (niveau à lui accroché au SuperShield.Modified, `railgun_fx.py`) : charge Shunt + anneaux du Nitro arrière, traînée lumineuse 2,5 s + fumée blanche, impact orbe + coque de la Shock, lumières blanc titane ; DLL 13 sites ; installé, à essayer en jeu (modèles pas encore recolorés) |
| 2026-11-17 | Railgun v3 après le 1er essai : tir arrière réparé (réglages reposés après le constructeur du Bolt arrière), IA armées (Bolt 1 tir tiré en Railgun), mixeur de sons waveOut (plus de coupures ni de retard), sons plus forts, dégâts 1,5 partout, néon à la place de la fumée, charges à demi-vitesse ; reste : couleurs des modèles, étoile sur la piste, options LAN |
| 2026-11-17 | Railgun v4 : ligne « RAILGUN » On/Off dans les options de bonus de la course perso (plugin AMAX + package.loadlib vers la DLL), tir arrière = tir avant tourné (visuel), mixeur logiciel (fin du volume global), orbes et Railgun séparés (mode test coupé) ; installé, à essayer |
| 2026-11-17 | Railgun v5 : Railgun seul possible (le jeu coupait tous les bonus sans bonus d'origine coché), sons d'orbe du jeu retirés pour le Railgun (0x535770), volume 0,7, secousse de charge pour le tireur seulement (Local / External comme le Shunt), charge arrière du Shunt à 0,5 s, tir arrière à 300 m/s ; installé, à essayer ; reste les couleurs |
| 2026-11-17 | Étude complète des bonus (lecture seule) : `docs/POWERUPS.md` (inventaire, fichiers, réglages, audio, effets, HUD, rétroviseur, IA, emplacements, LAN, DoubleTap, réseau, création, gabarits, Blur 2, système modulaire) et `POWERUPS_DONNEES.md` (`powerups_dump.py`) ; prototypes non compilés, Shock = aiguillage DoubleTap vers dômes Normal placés par l'hôte, IA pickups.bin morte, rétroviseur sans particules |
| 2026-11-17 | Icônes des bonus du HUD : planches `perk_sheet` / `perk_sheet_support` (+ inversées) de `ui_common.bpr`, découpe par les gadgets `hud_objects` de `ui.bin`, table bonus → case (SuperShield = étoile 104), formes `_x2` inutilisées, carrousel derrière la voiture / HUD selon la caméra ; `docs/POWERUPS_HUD.md`, `perk_icons.py` (planche contact hors dépôt) |
| 2026-11-17 | Icônes du HUD vérifiées dans `Blur.exe` (`hud_exe_probe.py`) : `GetPerkInfo` 0xC55320, seuil 100 dans les deux `Render`, calcul des V, disposition mémoire 0x48 / 0x480 ; identique à la source ; essai conseillé : `shield.texture_index` → 104 dans une copie |
| 2026-11-17 | Essai HUD préparé : copie isolée `Blur_test_hud` (sans Railgun), `ui.bin` avec `shield.texture_index` 7 → 104 (un seul octet, fichier 0x61D00) ; procédure et résultats attendus dans `docs/ESSAI_HUD_SHIELD104.md` ; pas encore joué |
| 2026-11-17 | Essai HUD Shield 104 : étoile en pare-chocs et sur les IA, hexagone en extérieur ; désassemblage : même `UIPerks2::Render` (0xC58130), même `GetPerkInfo`, une seule configuration (chargée une fois, 0xC3BD15) ; cause probable : Boucliers posés sur la piste (`shieldpickup.model`, textures `icon_shield_01` propres) ; `docs/ESSAI_HUD_SHIELD104_DIAGNOSTIC.md`, captures à faire |
| 2026-11-17 | Essai HUD Shield 104 **réussi** (captures) : étoile dans le carrousel extérieur, le carrousel pare-chocs et au-dessus des IA ; l'hexagone vu au 1er essai = Bouclier posé sur la piste (textures propres au modèle) ; seuil 100 et planche support confirmés en jeu |
| 2026-11-17 | Planche support agrandie : faisable par les données seules ; `hud_support_atlas.py` (planches 128 × 1024, cases 100-104 recopiées bloc par bloc, 105-109 d'essai ; `ui.bin` : 5 `size.v` + Bouclier → 105) ; `blurbpr.rebuild(resize=…)` ; copie `Blur_test_hud_atlas` prête ; `docs/ESSAI_HUD_SUPPORT_ATLAS.md` ; pas encore joué |
| 2026-11-17 | Planche support agrandie **validée en jeu** pour la case 105 (captures : carrousels extérieur et pare-chocs, IA, versions normale et inversée) ; 106-109 à essayer avec `variants/ui_106_109.bin` |
| 2026-11-17 | Planche support, étape 2 préparée : 108 = losange, 109 = croix (seules ces cases changent, 100-107 identiques à l'octet), 4 `ui.bin` à un seul changement (Bouclier 106-109), état de l'étape 1 sauvegardé, test 106 installé ; pas encore joué |
| 2026-11-17 | Planche support, étape 2 **réussie** : cases 106-109 affichées chacune (captures + retour « tout fonctionne ») ; ajouter des icônes au HUD par les données seules est démontré |
| 2026-11-17 | Bouclier posé sur la piste : 2 textures intégrées à `shieldpickup.model` (non partagées) ; `shield_pickup_icon.py` les remplace par un triangle « 6 » (seuls leurs octets changent) ; copie `Blur_test_hud_pickup` (avec `boot.pak` mis de côté) ; `docs/ESSAI_HUD_SHIELD_PICKUP.md` ; pas encore joué |
| 2026-11-17 | Bouclier posé sur la piste **réussi en jeu** (capture : triangle « 6 » sur la piste, HUD inchangé, jeu démarré sans `boot.pak`) ; ramassage, Bouclier de 6 s et réapparition à capturer |
| 2026-11-17 | Bouclier posé sur la piste : vues de côté, de dos et au rétroviseur, Bouclier de 6 s et réapparition OK (rapportés) ; seul défaut : léger fantôme de l'hexagone dans la lueur |
| 2026-11-17 | Étude du comportement des bonus (lecture seule) : `docs/POWERUP_BEHAVIOUR_STUDY.md` ; Fan et Stopwatch = pastilles de mode (jamais en réserve) ; bouclier : bloque tout sauf le Nitro arrière, seule la Shock le casse ; dégâts mutuels par la santé (2 Bolts par Mine ou Shunt) ; la Barge détruit Shunt, Bolt et Mine ; Shunt et Mine coupent un Nitro en cours ; plan de tests T1-T7 non lancé |
| 2026-11-17 | Étude des bonus v2 (lecture seule) : T1 à T8 intégrés (tous cohérents avec la source) ; 8 mods de carrière tracés (`Boss_*`, `amax.bin` `BossAbilitySlot`, valeurs de `multiplayer.bin`) ; Armor Plating = `BossRepairBonus` ; `Shielding Efficiency` explique probablement le bouclier qui survit à un Shock en ligne (AMAX l'a réduit) ; contradiction Shock contre Mine (retirée en v3 : aucune interaction) ; plan de tests N1 à N11 non lancé |
| 2026-11-18 | Gravité v4 essayée : toujours deux roues + accroche au mur. Cause (source) : anti-roulage sur les murs de Blur 1 (roues : sol pris selon la verticale du monde, pente > 75° exclue, mode `m_bEnableWallRiding` jamais branché ; caisse : « WallRiding Fix2 » = mur + freinage 450). Piste v5 notée, rien codé |
| 2026-11-18 | Gravité v5 installée dans Blur_test : `m_bEnableWallRiding` (Car + 0x12D5) mis à vrai pendant le wall-ride (roues cherchent le sol sous la voiture) + Fix2 (`0x1212A84`) coupé ; à essayer en jeu |
| 2026-11-18 | Gravité v5 essayée : contrôle nettement meilleur sur le mur, toujours deux roues (voiture penchée ~30°, rien ne la tourne vers le mur). v6 installée : couple d'alignement vers la normale (externalTorque, `align` / `damp` dans `b2gravity.txt`) ; à essayer |
| 2026-11-18 | Gravité v6 essayée : quatre roues sur le mur à basse vitesse, remise à plat au-dessus (appui aérodynamique de Blur 1 selon −haut, croît avec la vitesse). v7 installée : appui redirigé vers le mur (`0x7C2F00`, réglage `press`) ; à essayer |
| 2026-11-18 | Gravité v7 essayée : pas d'évolution, rupture à ~20 mph (la DLL n'agissait qu'au-dessus de 40). v8 installée : anti-mur levé à toute vitesse dans les zones, gravité collée entre 15 et 35 mph (`mph_min` / `mph_max`) ; à essayer |
| 2026-11-18 | Gravité v8 essayée : collé au mur à 150-170 km/h après un Nitro pris sur le mur → la tenue marche ; l'entrée échoue car le raccord banquette (35°) → paroi (80°) de la collision se fait sur 2-5 m (64 g à 180 km/h). Pistes : congé dans la collision ou réorientation par la DLL |
| 2026-11-18 | Gravité v9 « rail » installée : normale lue devant la voiture, corps tourné vers elle et vitesse couchée le long de la surface (Car + 0xC8 axes, + 0x138 vitesse, + 0x118 quantité de mouvement, vérifiés en jeu avant écriture) ; réglages `turn` / `ahead` ; à essayer |
| 2026-11-18 | Gravité v9 essayée : rail coupé (axes du corps mal placés, vitesse OK en Car + 0x138). **Cause du redressement à 20 mph trouvée** : contrainte de rotation ±30° de Blur 1 (`VehicleActor` `m_pConstraint`, active au-dessus de 10 m/s après 2 s au sol ; salto quand elle revient sur une voiture trop penchée). v10 installée : contrainte coupée sur le mur via `m_HeavyCollision` (acteur + 0x377) ; à essayer |
| 2026-11-18 | **Gravité v10 essayée : le roulage sur les murs marche dans Blur 1** (prototype, transition pas lisse). Suite : transition, DLL liée à la carte, IA (tracés, réapparition, zones roulables) |
| 2026-11-18 | Gravité v11 compilée : zones armées seulement si le joueur part près de la grille de Marina (`start -435 473 60`) ; à installer (Blur ouvert pendant la compilation) |
| 2026-11-18 | v11 installée. Atlas 3D de Dubaï (`b2viewer.py`, page publiée) : collision classée (route, surfaces raides, faces vers le bas, murs, barrières par route) + 4 tours roulés + zones de gravité, pour choisir la prochaine route à porter (looping de Business Bay) |
| 2026-11-18 | Business Bay (route 1, looping) construite : tracé avec la route au sol sous le looping, décor, collision Unity ; zones de gravité depuis les surfaces (plafond du looping compris), `start 90 -174 60` ; correction `BMB_INSTALLED` dans `make_b2_map`. Installation en attente (Blur ouvert) |
| 2026-11-18 | v11 en échec (zones jamais armées : contrôle à (0,0,0) et grille Map Builder ~270 m après `start_m`). v12 : map reconnue par les points de son tracé. Business Bay + zones + v12 installées dans Blur_test ; à essayer (looping, réapparition en haut ?) |
| 2026-11-18 | v12 en échec sur Business Bay (contrôle fait sur la voiture du menu, pas refait à la grille). v13 installée : contrôle refait à chaque arrêt après 30 m ; à essayer |
| 2026-11-18 | v13 essayée : zones OK, mais traversée d'une paroi (collision sans épaisseur, solide d'un seul côté, voiture plaquée à ~2,3 g). `b2collision` : 2e couche 1 m derrière les surfaces raides et plafonds ; Business Bay reconstruite et installée |
| 2026-11-18 | **Priorités (décision de l'utilisateur)** : gravité, maps et IA d'abord ; reflets et transparences de Dubaï mis de côté (uKER a déjà un bon rendu) |
| 2026-11-18 | Traversée du mur et réapparition sous la map : le tracé de Business Bay montait sur le mur (route Map Builder en l'air, percutée). Tracé remis au sol (points 85-94), Business Bay reconstruite |
| 2026-11-18 | Les 4 routes de Dubaï : vérification de réapparition (0 point sans sol après recollage, embranchements de Marina compris), tracés des routes 2-3 générés au sol, zones de gravité par route, `b2install.py N` (map + zones). Construction des 4 en cours |
| 2026-11-18 | Les 4 routes construites (Construction : collision 16,7 Mo, au-delà des 12,8 Mo déjà chargés, à surveiller). Lanceur `Jeux_WII\Installer route Dubai.bat` (route installée affichée, choix 1-4, map + zones). **Projet suivant proposé** : une ville « Dubaï » avec ses 4 routes (comme les villes de Blur 1 : 22 villes / 70 routes déclarées, 30 au menu ; listes `MultiplayerConfig.routes`, déjà fait pour les inversés) au lieu de 4 cartes qui se remplacent ; obstacles : chaîne Map Builder à une route, taille de la collision, vignettes, jeu en ligne (copie de test seulement) |
| 2026-11-18 | Réapparitions sur le circuit : HandOfGod coupé sur les maps de Dubaï (v14, octet `0x1129DBC`) avec filet de sécurité (sous la map ou bloqué 4 s → réapparition remise) ; `b2install` installe aussi la DLL |
| 2026-11-18 | Murs et routes sans hitbox : 14-26 % des triangles près du tour tournés à l'envers (Unity bloque des deux côtés, Blur d'un seul). `b2collision` les retourne vers le tour (deux faces si le tour passe des deux côtés) ; 4 routes reconstruites |
| 2026-11-18 | Retour en arrière demandé (« chaotique ») : retournement désactivé (`ORIENT` = 0), 4 routes reconstruites comme avant ; DLL v14 gardée |
| 2026-11-18 | Railgun v8 : orbes en mode « Railgun seul » = l'échange avec le « type suivant » (`GenerateNextPickupType` 0xB52D40) gardait le type de la carte ; forcé au Railgun en mode seul. Réglages : 150 de dégâts fixes. Installé, à essayer |
| 2026-11-17 | Étude des bonus v3 (lecture seule, recherche web) : Shock contre Mine corrigé (aucune interaction) ; le patch d'équilibrage d'AMAX était un poisson d'avril (1er au 4 avril 2025), AMAX = valeurs de 2010 ; Shielding Efficiency = 2 dômes bloqués (confirmé) ; noms internes Adaptive Shielding = `SafetyNet`, Safety Net = `ShieldedBoosters`, Magnetic Field = `RoadSweeper` ; défis officiels (Master Exploder, Rear Guard) ; réserve pleine, dépôt de bonus, dôme de Shock à un seul coup ; tests réduits à R1 à R4 |
| 2026-11-20 | Pack musique, retours de joueurs (musicctl 0.5) : fichier audio illisible sauté avec le message de ffmpeg (plus d'`IndexError`) ; plus de playlist par-dessus la musique des épreuves destruction / chrono de carrière ; bandeau et son synchronisés en lecture continue (le plugin fait chaque changement de morceau, fin de morceau du graphe redirigée, départ forcé 1000 + p) ; pas de bandeau avec le volume musique à 0 ; pause → Options ne termine plus la course ; touches de réglage coupées. Testé hors jeu (simulations, Lua d'AMAX), à essayer en jeu puis release |
| 2026-11-20 | Bandeau perdu après une épave (écran `SpWrecked` dans un contexte à lui, pris pour une sortie du HUD) : corrigé. **Pack 1.2.2** préparé sur la branche `pack-1.2.2` (1.2.1 + ces correctifs seulement, sans pochettes) : zip construit et vérifié hors jeu (construction, Lua d'AMAX, simulation) ; publication en attente d'accord |
| 2026-11-23 | Map Builder 2.6.0 à 2.7.1 (notes + source, rien exécuté) : partage `.blurmap/.blurcar/.blurskin`, sons et export `.glb` des voitures, Game tweaks de REBORN (`max_ai_per_console` 19, `multiplayer_hard.csv` compétence 70, patch « IA avec mods » de l'exe, filtre anisotrope `aniso_fix.dll`, vidéos de démarrage sautées), objets animés avec les composants des villes du jeu |
| 2026-11-23 | Patch « IA avec mods » de Md posé dans `Blur_test_hud` (`ai_mods_patch.py`, octets vérifiés), à essayer en jeu. Limite des 20 voitures : constante compilée dans ~30 tableaux (course, réseau, replays, son), seule voie = recompiler (BlurRebuilt) |
| 2026-11-23 | Audit de l'atelier de maps (`AUDIT_ATELIER_MAPS.md`) : l'écrivain de collision (`addramp.mesh_object`) réenroule tout vers le haut, d'où des murs verticaux orientés au hasard (`15d` Business 51 % face au tour) et un `ORIENT` neutralisé ; capture de position faisable par la mémoire (`blur_live`). Proposé : capture F9, puis diagnostic des faces dans l'Atlas |
| 2026-11-23 | Outil de capture de position F9 (`poscapture.py`, `Capturer position.bat`) : lecture seule, captures JSON par circuit et par session, jamais écrasées, annotation F5/F6/F7, export CSV. Auto-test OK, **à valider en jeu** sur Marina et Business Bay |
| 2026-11-23 | Collision Dubaï : l'écrivain garde le sens des faces (`keep=True`), murs / parois / surplombs tournés vers le tour (97 % hors jeu contre 43-82 %), couche arrière du bon côté. Business Bay reconstruite et installée, **à essayer en jeu** ; ensuite Construction, Dubai Island, Marina. Scène Blender `blur_blender/dubai.blend` (`b2blender.py`) |
| 2026-11-23 | Tracés recalés sur les routes 17f d'après les tours roulés Unity (`b2recale.py`, fichiers `*_recale.json` à côté des actuels, `traces_recalees.blend` pour vérifier). Rien construit : à valider par l'utilisateur après son essai de Business Bay |
| 2026-11-23 | Parties roulées (4 routes) : `b2paths.py` extrait tour principal + chemins secondaires (6 / 5 / 10 / 7), recalés sur 17f (`*_trace_v2.json`, `traces_v2.blend`), à vérifier. Chute de Dubai Island : route haute visible sans collider dans les données Unity (x −50..−160, z 950..1030) |
| 2026-11-23 | Collision tirée des meshes visibles (`b2visfill.py`, zone de Dubai Island : route au sol `draws_d0036` couverte). Grilles : tracés v2 tirés vers la case 0 officielle (Construction : chemin secondaire devenu principal), `start_m` et chemins secondaires mesurés sur la route de Map Builder ; 1re rangée à < 1 m de la case 0 (hors jeu). Rien reconstruit |
- 2026-11-23 (soir) : les 4 cartes reconstruites avec les tracés v2. Limite de 64 morceaux de route de Map Builder :
  chemins retirés automatiquement, mais la collision tient compte de tous. Grille de Dubai Island avancée de 80 m.
  Tests utilisateur : les murs corrigés tiennent. Reste à faire : murs autour des routes encore traversables, sol
  manquant dans la zone orange de Dubai Island, gravité du semi-looping de départ et des tubes de Dubai Island (en
  attente des captures de position).
- 2026-11-24 : Atlas dans Blender (grille de 20 places + bonus, vrais modèles, export lu par make_b2_map) ; sol de
  secours à −100 ; transparents noirs (b2bake). À faire : essayer l'Atlas dans Blender (panneau, export), puis
  une route reconstruite avec l'atlas en jeu.
- 2026-11-24 (soir) : caméra de poursuite v16 dans b2gravity (haut de la caméra qui suit la voiture sur les murs et
  dans les loopings, `GetLookQuat` 0x58B4D0 / appel 0x590F2B), vérifiée hors jeu contre la fonction du jeu
  (`test_cam.c`), installée dans Blur_test. À faire : l'essayer en jeu (Marina virage sud-ouest, looping de Business
  Bay), régler `cam_tau`.
- 2026-11-24 (nuit) : essai v16 = caméra jamais activée (objet suivi = position anticipée de la voiture, cherchée à
  8 m). v17 : voiture trouvée à 60 m, haut = opposé de la gravité appliquée, maintien 0,5 s, réglage `cam_h`.
  Installée, à essayer (murs, looping, puis tubes de Dubai Island).
- 2026-11-24 (nuit, suite) : v17 = la caméra suit mais le looping casse. Le sommet du looping de Business Bay n'a
  aucune géométrie dans les données Unity (trou de ~43 m franchi sur le toit). v17b : maintien de gravité en l'air
  (`air_hold` 800 ms), compensation du retard de la caméra (0,8° au lieu de ~43° en test), reconnaissance de la
  voiture par sa trajectoire. Installée, à essayer.
- 2026-11-24 (nuit, suite) : v17b fait passer au-dessus du looping (gravité maintenue vers le haut). v17c :
  apesanteur pendant le maintien (`air_g` 0). Installée, à essayer.
- 2026-11-24 : Map Builder 2.7.1 installé dans `Blur_test_hud` (ancienne 1.x sauvegardée). Voitures perso : nouvelle voiture ou remplacement ; limite = place dans le `.model` de la voiture conteneur (hypercars à réduire) ; piste : agrandir le conteneur avec `blurmodel_write`. Rayback Firestorm introuvable (ni Blur, ni Blur 2, ni web)
- 2026-11-24 : Ryback Vulcan (Split/Second, conversion NFS MW) lue par `mwgeom.py` (JDLZ, géométrie, textures) et exportée en `.glb` 6k/9k/13k (`mw2glb_blender.py`) dans `Jeux_WII/firestorm_src/glb` ; à importer dans Map Builder 2.7.1 (Custom car) et essayer en jeu. La Firestorm n'était qu'un lien
- 2026-11-24 : Vulcan découpée en pièces de Blur (`mw2glb_blender.py --split`) ; Map Builder 2.7.1 de `Blur_test_hud` débloqué (paks remis par l'utilisateur, `plugins.lua` en écriture)
- 2026-11-24 : découpe de la Vulcan avec feux et vitres ; bug des textures noires corrigé (`.glb` refaits) ; `.blurcar` lu (zip + `car.json`), `Ryback Vulkan v2` et `v2 peinture` (`paint_body`) produits, à essayer
- 2026-11-24 : Vulcan « classe S » (`Ryback Vulkan S.blurcar`, stats extrapolées au-delà de la classe A), à essayer en jeu ; réglages de l'utilisateur vérifiés dans l'aperçu (roues, échappements)
- 2026-11-24 : Vulkan S recule = rapport final négatif (−0,77) par extrapolation de la stat vitesse ; S v2 (vitesse 10, accélération 12) produite
- 2026-11-24 : `boost_car.py` : vraie vitesse de pointe pour la Vulkan S (260 mph, rapport 2,33, air 0,40) réécrite dans le pak de REBORN après Map Builder ; posé dans `Blur_test_hud`, à essayer en jeu
- 2026-11-25 : `glb_reduce_blender.py` : allège un modèle Sketchfab (ici Fiat Multipla « 1000tipla ») pour Map Builder (Decimate ~6 000 triangles, textures 1024 px) ; essai hors jeu OK, modèle pas encore téléchargé
- 2026-11-25 : 1000tipla (mod Assetto Corsa) : `kn5.py` écrit, `glb_reduce_blender.py` corrigé (soudure par pièce, doublons, textures) ; `.glb` de 6 170 et 9 133 triangles dans `tipla_src/glb`, défauts visibles à 6k ; sons = Corvette C6 Z06 + Ferrari 458 (FMOD Vorbis), extraction en attente (vgmstream à télécharger)
- 2026-11-25 : 1000tipla reconstruite (`retopo_bake_blender.py` : remaillage voxel + cuisson de la livrée) : 5 098 + 400 triangles, bien plus propre que la réduction ; sons extraits avec vgmstream (régime moteur à régler à l oreille) ; à essayer dans Map Builder
- 2026-11-25 : 1000tipla v4 (`1000tipla_rebuild4.glb`, occlusion cuite, arêtes 25°) = meilleur résultat automatique ; poids de détail, voxels 8 mm et Instant Meshes essayés et écartés (voir CONNAISSANCES) ; à essayer dans Map Builder
- 2026-11-25 : étude de reconstruction sur une pièce (aile arrière, 843 triangles) : méthodes A/B/C/D mesurées et rendues ; D2 (budget par surface + normales recalculées) retenue, ~15x plus fidèle ; voiture entière en attente d accord (`docs/ETUDE_RECONSTRUCTION_1000TIPLA.md`)
- 2026-11-25 : 1000tipla complète en D2 (`reduce_d2_blender.py`) : 6 000 / 7 000 / 8 000 → 5 991 / 6 990 / 7 992 triangles, 127 pièces, 0 supprimée, 2 cartes (calandre, montants d aileron), tolérance 3 cm ; GLB intègres (`glb_check.py`) ; inspecté en rendu, en attente de l examen de l utilisateur, pas importé en jeu
- 2026-11-25 : audit des détails de D2 8000 : pertes géométriques (tolérance absolue 3 cm trop large pour les pièces fines), rien de texture / matériau / normales ; coûts de restauration chiffrés (8 000 : tout sauf la moitié des feux ; ~8 600 tous les feux ; ~9 900 avec les chromes) ; en attente de décision, rien reconstruit
- 2026-11-25 : 1000tipla D2 restaurée à 8 600 (budget accordé) : 8 597 triangles, intègre, détails sous 5 mm, refus des faces retournées ; inspectée en rendu, pas importée dans Blur, en attente de l examen de l utilisateur
- 2026-11-25 : étude chiffrée 10 000 à 16 000 triangles : répartition par tolérance proposée ; 12 000 = toutes les pièces ≤ 5 mm, 16 000 = ≤ 4 mm ; calandre reste une carte ; en attente de validation, rien reconstruit
- 2026-11-25 : V8600 / V12000 / V16000 (répartition par tolérance) : 8 466 / 11 794 / 15 745 triangles, intègres, aucune face retournée, pire pièce 15,5 / 10,4 / 4,0 mm ; défaut d ombrage sur la portière de V16000 ; en attente de choix, rien importé
- 2026-11-25 : audit des encadrements de fenêtres : absents de toutes les reconstructions (pièces Fiat_Multipla_96, 94.002/003, 135 retirées à tort comme habitacle au premier tri), V16000 fidèle à sa base ; restauration chiffrée ~1 780 triangles à 4 mm, rien reconstruit
- 2026-11-26 : V16000 + encadrements de fenêtres (D2_fenetres_16k) : 15 644 triangles, intègre, 1 753 ajoutés / 1 854 redistribués, fenêtres 97 % retrouvées ; non validée, rien importé
- 2026-11-26 : limite de Map Builder = points soudés (≤ ~14 660), pas 16 000 triangles ; 1000tipla avec cadres refusée de 37 points (14 698) ; glb_check.py compte les points
- 2026-11-26 : 1000tipla avec cadres sous la limite de points : 1000tipla_cadres_15386.glb (15 386 tri., ~14 475 points Map Builder), à essayer dans Map Builder
- 2026-11-26 : murs et rampe des reverse dans un bloc `Route` de collision dédié (`addramp.add_route`, RouteNumber 4 pour Route 66 R et East River Run) : plus sur les circuits normaux ; installé dans Blur_test, à essayer en jeu
- 2026-11-26 : grilles reverse cassées = `amax.bin` réécrit par Map Builder le 24/11 (listes d'origine) ; 94 références remises, Promenade Loop remise d'origine (`.aid` lap2aid retiré) ; à essayer en jeu

- 2026-11-26 : plan du Projet N (playlists commu : Reversed Maps en LAN d'abord, pack zip versionné, power-ups en tuiles LAN à part, Blur 2 après un emplacement par map, en ligne après étude AMAX et accord)
- 2026-11-26 : Hardcore étendu à l'écran partagé (`splitscreen_*.csv`, même décalage que le LAN, carrière intacte) ; installé dans Blur_test, à essayer en jeu
- 2026-11-26 : plantage au lancement de Blur_test = index d'`amax.bin` non trié par la correction des grilles ; `kslfwrite.resort_index()`, correction réinstallée (index trié, fiches vérifiées) ; à relancer en jeu
- 2026-11-26 : retour en jeu (sans redémarrer, donc `RouteNumber` 4 encore chargé) : plus de chute sur les autres reverse ; Brooklyn / East River Run sans décor = probablement `RouteNumber` 4 (le numéro choisirait aussi du décor propre à la route, comme le noir de Route 66 R) ; IA sur une seule trajectoire (Projet G). Diagnostic installé (Route 66 R : bloc 4 = copie exacte ; East River Run : rampe dans son bloc 3), à essayer après redémarrage
- 2026-11-26 : diagnostic en jeu : un `RouteNumber` neuf garde la route mais retire le décor de la route ; insertion dans le bloc existant OK (East River Run). `make_reverse` passe à `insert_in_route` ; Route 66 R (murs, bloc 1 à 1,23 Mo) installée pour tester une limite de taille. Suite proposée par l'utilisateur : localiser le décor par route (retirer des obstacles plutôt qu'ajouter des murs, nouveaux circuits)
- 2026-11-26 : **objets fixes propres à une reverse, confirmé en jeu** : 10 camions `RustyTruck01` (PhysType Fixed) dans les seules listes de Route 66 R bloquent la voiture et n'existent pas sur Route 66. Installé dans Blur_test (collision d'Amboy d'origine, sauvegardes `.avant_camion`). Suite : remplacer murs / rampes de la collision par des objets
- 2026-11-26 : recherche « décor par route » : `levelstream` = 423 archives, décor commun + par route (route01/03 sur Amboy, route02/03 sur Dumbo) ; table des cellules (position / taille d'archive) trouvée dans `levelrender`. Champ « route » d'une cellule pas encore trouvé (suite : décoder la fiche entière ou lire le code de chargement). Test des conteneurs prêt (`edits/container_wall.py`), pas installé
- 2026-11-26 : code source lu : décor et collision par route = masques de bits (`1 << RouteNumber` au départ, `EnableLevelRouteMessage(n)` ajoute la route n). Plan : murs dans un bloc `Route` 4 activé par un acteur des seules listes de la reverse (numéro 1 gardé, décor complet)
- 2026-11-27 : pack LAN v1 construit (`make_reverse --lan`, `reverse_studio13`) : 23 reverses sans mur ni rampe, raccourcis IA rendus partout (hors saut de LA River, parking de Russian Hill, rattrapages), tuile LAN « Reversed Maps v1 » (image de l'utilisateur 512 × 512). Installé dans Blur_test ; à tester en jeu carte par carte avant le zip
- 2026-11-27 : mode photo en écran partagé et en LAN (plugin `photoss`), touche H = interface cachée, limites de la caméra photo levées (`photocam.dll`, confirmé en jeu). Demande de l'utilisateur : caméra drone FPV de course (gravité, collisions, figures) : construite dans `photocam.dll` sur la caméra photo (crochets dans `TimeStep`), clavier + souris et manette ; à régler en jeu
- 2026-11-28 : source privée : copie intacte de la fuite du code PC (29/06/2010, 20 770 fichiers) ; en plus de BlurRebuilt : code Xbox 360, DirectX 9 d'origine, outils internes de compilation. Rien de Blur 2
- 2026-11-28 : source privée inventoriée : chargeur de textures X360 (en-tête `D3DTexture` + données tilées, piste pour les textures des prototypes Blur 2), DX9 d'origine, outils de compilation internes ; pas d'easter egg nouveau
- 2026-11-28 : pack LAN v1 zippé (`Jeux_WII\Blur_Reverse_LAN_v1.zip`) : 23 reverses vérifiées en jeu, tuile LAN, 19 IA, difficulté, mods des IA (patch de Md en mémoire, mods sans effet d'activation seulement : les autres font planter la remise en piste d'une IA). À essayer en LAN à plusieurs avant diffusion large
- 2026-11-28 : rendu Blur 2 : feuilles noires (couleur étendue sous les trous), décalques décollés (scintillement), textures partagées séparées, plancher de lumière, exposition 2,2 → 1,8 ; 4 routes de Dubaï en reconstruction, à essayer en jeu
- 2026-11-28 : feuilles / grillages noirs = primitives sans test d'alpha (BlendState du .model, passe Punch) ; `blurmodel_write.alpha_test` comme la bâche de fence01 ; 4 routes relancées, à essayer en jeu
- 2026-11-28 : drone : commandes séparées (`photocam.dll`, `PadDrivesCar`) : en vol, la manette pilote la voiture, clavier + souris le drone et l'écran photo (filtre par type d'appareil dans `C_GameInput::Update` 0x8435A0) ; installé dans Blur_test, à essayer en jeu. Analyses : voitures distantes en ligne (ressort vers l'état reçu toutes les 100 ms, téléportation au-delà de 2,5 m, rattrapage d'horloge) et drone en ligne (faisable côté client, plan proposé)
- 2026-11-28 : commandes séparées confirmées en jeu. Drone v0.6 : noms des joueurs gardés en drone (G lance la caméra depuis le HUD, HUD de sa voiture masqué), caméra bonus J (shunt suivi jusqu'à sa cible, shock : ciel puis le premier), gros plans sans tremblement relatif, `drone_pack` pour jouer en ligne. Pas testé en jeu
- 2026-11-28 : découpe validée en jeu ; reverses cassées par l'installation de Dubaï = base de Map Builder périmée (26/10), remplacée par le studio 16, 4 maps reconstruites (reverses incluses) ; pack LAN : .bat refaits (parenthèses du chemin « Program Files (x86) » / « Blur(TM) » fermaient le bloc cmd, fenêtre fermée aussitôt), zip mis à jour
- 2026-11-30 : travaux d'Antigravity / OpenCode relus (hors dépôt : Blur_Online_Test, blur-hooks-rs_work, CrashCaptures) ; erreur AMAX amax.plugins.plugins = BOM UTF-8 dans plugins.lua écrit par Set-Content (PS 5), drone_pack/install.ps1 corrigé ; photocam des missions 44-56 pas encore dans le dépôt
- 2026-11-30 : pack LAN « Reversed Maps » prêt à distribuer comme Blur music : dépôt public `blur-reversed-maps` préparé en local (README EN / FR débutant à confirmé, CHANGELOG), `lan_pack/make_zip.py` (zip reproductible), installateur v1.0 (sauvegarde à côté de Blur.exe, mise à jour par réinstallation, FR / EN, sans auto-élévation, `Check for updates.bat`), BOM de `plugins.lua` corrigé ; testé hors jeu ; rien publié (fichiers du jeu modifiés dans le zip : à valider)
- 2026-12-01 : bonus maison : Multi-Manager enfin versionné (`6ebcb09` état joué, `7e97502` STAB-02 + Lua STAB-08) ; rapports RECOVERY-01 et STAB-02 à STAB-08 rapatriés dans `docs/powerups/` ; feuille de route maîtresse `POWERUPS_MASTER_ROADMAP.md` (porteur type 10 + registre de réserve + aiguilleurs par famille, 8 nouveaux bonus) ; carrière sans Railgun par conception (emplacements à type fixe) ; Lua STAB-08 installée, à valider en jeu (fiche `docs/powerups/P0_FICHE_TEST.md`)
- 2026-12-01 : session de validation P0 jouée : Railgun stable (225 tirs, 0 plantage, créations = destructions), carrière sans Railgun, L2 réussi ; **échec** de Railgun Off et de « Railgun seul » (la Lua n'atteint plus la DLL après la 1re course : `loadlib` par chemin relatif, hypothèse) ; à faire : STAB-10 (cache des fonctions DLL), son de tir séparé charge / tir comme le Shunt, boucles plus fortes (rapport `docs/powerups/P0_VALIDATION_REPORT.md`)
- 2026-12-01 : STAB-10 : la Lua du Railgun garde les fonctions de la DLL résolues au menu (correctif du défaut P0 des modes Off / seul) ; installé dans `Blur_test`, sauvegarde `sauvegardes_stab10` ; à valider en jeu (session courte, 5 courses)
- 2026-12-01 : STAB-10 validé en jeu (Off, Railgun seul, Shunt + Railgun corrects ; 90 tirs, 0 plantage) ; nouveau défaut : une IA tire un Railgun en carrière = `armed[]` jamais remis à zéro entre deux courses → STAB-11 (DLL) proposé
- 2026-12-01 : STAB-11 : Railgun d'IA vidé à chaque course (`armed[]` remis à zéro dans `Railgun_SetLanOn`) ; DLL recompilée sans avertissement et installée dans `Blur_test` (sauvegarde `sauvegardes_stab11`) ; à valider en jeu (Railgun seul puis carrière)
- 2026-12-01 : STAB-11 validé en jeu (Railgun seul 72 tirs, puis carrière sans aucun Railgun) ; chantier stabilité du Railgun solo clos, reste : son (charge / tir séparés, boucles), rétroviseur, LAN 2 machines
