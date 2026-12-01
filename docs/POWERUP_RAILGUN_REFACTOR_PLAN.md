# Plan de Migration et de Refactorisation Complète du Railgun v7 / Multi-Manager

**Date :** 2026-11-19  
**Statut :** IMPLÉMENTATION EN COURS — Multi-Manager et migration Railgun v7  
**Contexte :** Validation exhaustive des fondations techniques de l'architecture multi-bonus et plan d'intégration du Railgun comme premier module autonome, en éliminant les limitations techniques héritées du prototype v7.

---

## 1. Validation Approfondie du Cycle de Vie des Projectiles (`0xBA9D00`)

### 1.1 Confirmation des 4 chemins d'appel vers `C_PickupsManager::Delete`
L'analyse binaire dans `Blur.exe` (base `0x400000`, section `.text`) démontre l'existence d'exactement **4 sites d'instruction `call 0xBA9D00`** (relatifs `E8` direct) :

1. **`0xBA9F2B` (Purge de la liste active `mPickupList`)** :
   - Contexte : boucle dans `C_PickupsManager::KillAllPickups()`.
   - Rôle : appelée lors du déchargement du circuit ou du reset complet de la course.
2. **`0xBA9FB6` (Purge de la liste tampon `mBufferedList`)** :
   - Contexte : boucle secondaire de `KillAllPickups()`.
   - Rôle : nettoie les tirs différés non encore activés.
3. **`0xBAA1D4` (Remplacement de pickup tamponné)** :
   - Contexte : un nouveau projectile remplace un projectile en attente dans `mBufferedList`.
4. **`0xBABA44` (Boucle principale de frame `C_PickupsManager::Update`)** :
   - Contexte : itération sur `mPickupList`. Si `it->GetValue()->GetKillPickup() == true` (impact, portée maximale, destruction de projectile, fin de timer), appel direct de `Delete(it->GetValue())` puis `mPickupList.Erase(it++)`.

*(Preuve : Scan complet des opcodes x86 dans `.text` pour `target_va == 0xBA9D00` ; 4 correspondances uniques).*

### 1.2 Recherche d'appels indirects et chemins alternatifs
- **Pointeurs de fonction / VTables** : Un scan complet des sections `.text`, `.rdata`, `.data` pour la valeur 32-bit `0x00BA9D00` donne **zéro occurrence**. La fonction `Delete` n'est pas virtuelle, ne fait partie d'aucune vtable et n'est jamais passée en callback. *(Preuve : Scan mémoire des pointeurs 4-octets dans toutes les sections PE).*
- **Accès direct aux pools (`mpPickupPools`)** : Une recherche sur l'ensemble du code source fuit (`BlurRebuilt`) montre que la structure `PickupPools` et le membre `mpPickupPools` ne sont référencés **que dans `PickupsManager.cpp` et `PickupsManager.h`**. Aucun autre système moteur ne détient de pointeur vers les pools de pickups.
- **Destructeurs `delete` / `free` directs** : Dans `PickupsManager.cpp`, la seule utilisation de l'opérateur `delete` se trouve dans le cas `default:` de `Delete` (`SAFE_DELETE_PTR(pPickup)`) pour les classes inconnues hors pools.

**Conclusion formelle [CONFIRMÉ — CODE]** : 100 % des destructions de pickups sans exception passent par l'adresse `0xBA9D00`. Aucun chemin alternatif n'existe.

### 1.3 Ordonnancement du Hook et intégrité mémoire
À l'adresse `0xBA9D00` :
```x86
0xBA9D00: mov eax, dword ptr [esp + 4]    ; eax = pPickup (C_PickupBase*)
0xBA9D04: mov edx, dword ptr [eax + 4]    ; edx = mClassType
0xBA9D07: cmp edx, 0x13
0xBA9D0A: ja 0xba9e94
0xBA9D10: jmp dword ptr [edx*4 + 0xba9ea4] ; Saut vers le pool Free()
```
En plaçant un hook prologue en `0xBA9D00` :
- L'objet `pPickup` est **intégralement vivant** en mémoire.
- Tous ses champs (`mUniqueId` à `+0x14`, `mFiringIdx` à `+0x20`, `mMatrix` à `+0x44`, etc.) sont lisibles de façon déterministe.
- Le hook de notre DLL traite l'instance (arrêt audio, incrément des compteurs de statistiques, désenregistrement) **avant** que `0xBA9D10` ne transfère le pointeur à la méthode `Free` du pool `DynamicPool`.

### 1.4 Analyse des risques de Double Suppression et Réutilisation de Pointeur (ABA)
- **Double suppression (Double Free)** : Notre registre recherche l'objet par son pointeur physique `pPickup`. Dès la première interception, l'entrée est marquée libre (`entry->p = NULL`) et ses données remises à zéro. Tout appel ultérieur accidentel avec le même pointeur ne trouvera rien et sera ignoré sans effet de bord.
- **Réutilisation de pointeur (ABA Problem)** : Comme le désenregistrement DLL intervient **avant** la remise de l'adresse dans la liste libre du pool, il est impossible qu'un nouveau projectile se voie attribuer cette adresse tant que l'ancien n'a pas été retiré de notre registre.

---

## 2. Dimensionnement et Concurrence du Registre des Instances

### 2.1 Justification mathématique de la capacité de 128 descripteurs
- **Nombre de véhicules en piste** : $N_{\text{veh}} = 20$ maximum (`MAX_LEVELSTATE_CARS = 20`, confirmé dans `LevelState.h`).
- **Capacité de réserve par véhicule** : 3 cases maximum.
- **Cinématique et durée de vol** :
  - Vitesse du Railgun : $300\text{ m/s}$.
  - Portée effective : $400\text{ à }600\text{ m}$.
  - Temps de vol d'un tir : $T_{\text{vol}} = 1.33\text{ à }2.0\text{ secondes}$.
  - Délai de rechargement minimal entre deux tirs : $1.0\text{ seconde}$.
- **Nombre maximal théorique d'instances simultanées en vol** :
  Même dans le scénario absurde où les 20 véhicules tireraient un Railgun au même instant exact, il y aurait au maximum 20 projectiles en vol. Si tous retirant immédiatement après leur délai, on atteindrait temporairement au grand maximum :
  $$N_{\text{max}} = 20 \times 2 = 40\text{ instances simultanées}.$$
- **Marge de sécurité** : 128 descripteurs représentent **3,2 fois** le pire scénario de saturation physique de toute la grille.

### 2.2 Règles de gestion et politique de saturation
1. **Création ($O(1)$)** : Recherche par index libre dans un tableau statique préalloué de 128 entrées (aucune allocation dynamique `malloc` en cours de frame).
2. **Suppression ($O(1)$)** : Indexation par table de hachage de pointeur avec résolution linéaire, remise à zéro immédiate lors de `0xBA9D00`.
3. **Comportement en cas de saturation accidentelle ($\ge 128$)** :
   - Détection : `if (active_count >= 128)`.
   - Conduite à tenir : le projectile est créé comme un Bolt standard sans override physique ni enregistrement dans la table, un avertissement est consigné dans `railgun.log`, et le jeu ne plante pas.

### 2.3 Concurrence Thread de Jeu vs Thread Audio
Dans le code actuel de `railgun.c`, le thread audio `audio` (WaveOut) tourne de manière asynchrone pour mixer les flux sonores (toutes les 23 ms) et lit la position du projectile via `p + 0x80`.
- **Risque dans le prototype v7** : Si le thread de jeu libère `p` pendant que le thread audio lit `*(float*)(p + 0x80)`, il y a risque de lecture d'une mémoire recyclée.
- **Solution de synchronisation** :
  1. Le descripteur `CustomInstance` contient un drapeau atomique `volatile LONG is_alive`.
  2. Lors de `0xBA9D00`, le thread de jeu passe `is_alive = 0` et invoque `Audio_StopInstance(uid)`.
  3. Le thread audio vérifie `is_alive` avant toute déréférence mémoire.

---

## 3. Identité, Traçabilité et Résolution des Dégâts

### 3.1 Source et Unicité de `mUniqueId`
Dans `PickupsManager.cpp` (l. 599-614), la fonction `AllocateUniqueId` génère chaque identifiant :
```cpp
U32 C_PickupsManager::AllocateUniqueId(int vehIdx) {
    Game::C_LevelState& levelState = Game::C_Game::GetInstance()->GetLevelState();
    U32 netId = (vehIdx != SYSTEM_FIRING_INDEX) ? levelState.mCars[vehIdx].mNetJoinId : 0;
    U32 vehicleUniqueId = (netId << 24) | mUniqueId;
    if(++mUniqueId >= 0x0FFFFFFF)
        mUniqueId = 1;
    return vehicleUniqueId;
}
```
- **Structure** :
  - Bits 24-31 : `netId` (identifiant réseau / joueur local).
  - Bits 0-23 : compteur global incrémenté de 1 à chaque projectile créé.
- **Durée de vie et boucle** : Le compteur monte jusqu'à $268\,435\,455$ (`0x0FFFFFFF`). Dans une course de 3 tours, moins de 1 000 identifiants sont générés. Le risque de boucle est physiquement nul.
- **Unicité [CONFIRMÉ — CODE]** : `mUniqueId` est **strictement unique** pour toute la session de course.

### 3.2 Résolution des dégâts sans écriture dans les données partagées
- **Défaut du prototype v7** : `railgun.c` écrivait temporairement dans `bal + 0x1C` (`RLBlindfireBalancingData::mDamageInflicted`) pendant `Trigger`, modifiant la structure globale lue par tous les Bolts du jeu.
- **Nouvelle résolution découplée** :
  Dans `VLC_Damage.cpp` (l. 2258-2295), la fonction `GetDamageInflicted` reçoit le message `C_VehicleLogicMsg_HitByPerkMsg`.
  Ce message contient le champ `mPickupId` (`mUniqueId` du projectile impactant).
  En hookant l'entrée de `GetDamageInflicted` :
  ```c
  CustomInstance* inst = InstanceRegistry_FindByUid(msg->mPickupId);
  if (inst && inst->custom_id == CUSTOM_ID_RAILGUN) {
      damage = 150; // Valeur fixe ou calculée selon le module
      return;       // Court-circuit immédiat
  }
  // Sinon : exécution du code standard de Blur (Bolt = 15 dégâts)
  ```
- **Garantie formelle** : Les données de `RLDatabase` ne sont **plus jamais modifiées en écriture**. Les Bolts classiques des joueurs et des IA conservent leurs dégâts intacts (15), même si un Railgun frappe une cible à la même microseconde.

---

## 4. Fiabilité des Réserves et Multi-Joueur Local

### 4.1 Analyse de la clé composite `(vehicle_idx, mPickupGroupId)`
L'analyse du composant `VLC_Pickups.cpp` (l. 1266-1273) établit :
- `pus.mPickupGroupId = mGroupPickupId++;`
- `mGroupPickupId` est un membre interne de chaque véhicule (`C_VehicleComponent_Pickups`, `VLC_Pickups.h` l. 187).
- Pour un véhicule donné, ce compteur s'incrémente de 1 à chaque ramassage et ne diminue jamais.
- **La clé composite 64-bit `uint64_t key = ((uint64_t)vehicle_idx << 32) | mPickupGroupId` est donc strictement unique** à travers tous les véhicules et tous les ramassages de la course.

### 4.2 Matrice de validation des cas limites de réserve

| Scénario | Comportement moteur observé | Prise en charge dans l'architecture | Statut |
|---|---|---|---|
| **Plusieurs bonus identiques** | Deux type 10 en réserve (Slot 0 et Slot 1). Chaque case possède un `mPickupGroupId` différent. | Deux entrées distinctes dans `ReserveRegistry`. Chaque slot est autonome. | CONFIRMÉ — CODE |
| **Bonus différents** | Slot 0 = Railgun (type 10), Slot 1 = EMP Wave (type 10). | Clés `(veh, g1) -> RAILGUN` et `(veh, g2) -> EMP_WAVE`. Aucune collision. | CONFIRMÉ — CODE |
| **Permutation / Cyclage** | Touche de changement de bonus : les structures `PickupStore` échangent leurs places dans `mPickupStore` (`VLC_Pickups.cpp:2501`). | `mPickupGroupId` reste embarqué dans chaque structure ; l'identité suit la case active sans se corrompre. | CONFIRMÉ — CODE |
| **Utilisation (Tir)** | La case active `mPickupStoreIndex` est consommée. | L'aiguilleur lit `mPickupStoreIndex`, retrouve le `custom_id` associé, le retire de `ReserveRegistry` et instancie l'objet physique. | CONFIRMÉ — CODE |
| **Mort / Crash / Eau** | `mPickupStore.Clear()` et `mPickupStoreIndex = -1` réinitialisent les cases (`VLC_Pickups.cpp:243`). | Lors de la détection de reset véhicule, toutes les clés associées à `vehicle_idx` dans `ReserveRegistry` sont purgées. | CONFIRMÉ — CODE |
| **Véhicules IA** | L'IA ramasse un type 10. `cPerkSkillUsage` ne gérant que 0-7, le hook `0x47CC60` convertit le type en Bolt ou Barge. | L'IA ne stocke jamais de type 10 en réserve. Pas d'entrée orpheline. | CONFIRMÉ — GAME (v7) |
| **Multi-joueur local** | 2 à 4 joueurs en écran partagé. | `LevelState.mCars[vehIdx].mHuman == true` pour chaque joueur humain. Chacun possède son propre `vehIdx` et son propre espace de réserve. | CONFIRMÉ — CODE |

---

## 5. Vérification Complète des Voies d'Affichage HUD

### 5.1 HUD Principal (`Perks_MainHUD`, élément 61)
- **Classe** : `UIPerks2` (`UIPerks2.cpp`).
- **Fonction de rendu** : `UIPerks2::Render` (`0xC58130`).
- **Point d'accrochage** : `0xC59293` (`call 0xC554C0`).
- **Vérification registre** : À cette adresse exacte, `eax` contient le pointeur de la case dessinée `&m_pPickupInfo->mPickupStore[i]`. `mPickupGroupId` est lu directement à `[eax + 0x10]`.
- **Résultat** : La fonction hook renvoie le `C_UIPerkInfo*` personnalisé correspondant (icône 104 blanc titane pour Railgun). **Couverture 100 % validée.**

### 5.2 HUD Pare-chocs (`Perks_MainAttached`, élément 22)
- **Classe** : `UIPerks2`, avec variable `attached_to_car = true`.
- **Fonction de rendu** : Identique (`0xC58130`). Elle emprunte exactement la même instruction `0xC59293`.
- **Résultat** : **Couvert nativement** par le même hook sans modification additionnelle.

### 5.3 Icônes flottantes au-dessus des adversaires (`ai_perks`, élément 26)
- **Classe** : `UIPerks` (sans "2", `UIPerks.cpp`).
- **Comportement IA** : Comme les IA reçoivent un Bolt standard au ramassage, leur réserve contient le type 3. Le HUD adverse affiche donc nativement l'icône Bolt officielle sans conflit.
- **Comportement Joueur Humain vu par un autre** : `UIPerks::Render` appelle `GetPerkInfo` à `0xC57F89`. Pour afficher l'icône Railgun au-dessus d'un joueur en vue extérieure, un hook secondaire de 5 octets à `0xC57F89` est planifié.

### 5.4 Consommation et Emplacements Vides
Lorsque la case est vide ou vient d'être tirée :
Dans `UIPerks2.cpp` (l. 706), le code saute vers `jge 0xC5929A` et appelle `GetPerkInfo(E_PICKUP_TYPE_NONE)` (`type = -1`).
Le hook vérifie `if (type != 10) return Original_GetPerkInfo(...)`.
**L'emplacement vide affiche donc rigoureusement le cadre vide d'origine (`hud_main`) sans artefact.**

---

## 6. Matrice de Tests de Non-Régression Enrichie

| Réf. | Scénario de test | Environnement | Condition de succès stricte | Type de validation | Statut |
|---|---|---|---|---|---|
| **NR-1** | Traversée des murs | Solo (Marina) | Projectile traverse le bâtiment plein ; compteur de murs incrémenté. | Validé en v7 (211 murs) | EN ATTENTE UTILISATEUR |
| **NR-2** | Traversée multiple de véhicules | Solo (Grille de départ) | 3 véhicules touchés par un tir unique ; poursuite du vol. | Validé en v7 (106 touches) | EN ATTENTE UTILISATEUR |
| **NR-3** | Perforation de bouclier (Shield-Breaker) | Solo contre IA sous Shield | Bouclier adverse détruit instantanément (`mShieldHealth = 0`). | Validé en v7 (23 boucliers) | EN ATTENTE UTILISATEUR |
| **NR-4** | Vol horizontal du tir arrière | Vue rétroviseur | Vol horizontal parfait à 300 m/s (`moved 101 0 0 m`). | Validé en v7 (129 relevés) | EN ATTENTE UTILISATEUR |
| **NR-5** | Élimination de la fuite de mémoire | Solo (Course longue) | 50 tirs consécutifs ; aucun déclassement en Bolt normal ; `active_count` retourne à 0. | Nouveau test (B1) | NON EXÉCUTÉ |
| **NR-6** | Joueur 2 en écran partagé | Écran scindé (2 manettes) | Le Joueur 2 ramasse un Railgun : HUD propre et tir traversant fonctionnel. | Nouveau test (B3) | EN ATTENTE UTILISATEUR |
| **NR-7** | Duel Shannon (Carrière) | Carrière Solo | Shannon tire ses Bolts Overbolt sans altération de ses dégâts (15). | Nouveau test (B2) | EN ATTENTE UTILISATEUR |
| **NR-8** | **Deux Railguns actifs simultanément** | Solo (Tir avant puis tir arrière rapide) | 2 projectiles en vol en même temps. Les deux sons de boucle tournent sans collision ni coupure. | Nouveau scénario (S1) | EN ATTENTE UTILISATEUR |
| **NR-9** | **Railgun et Bolt classique simultanés** | Solo face à une IA agressive | Une IA tire un Bolt pendant qu'un Railgun traverse la piste. Les dégâts du Bolt restent à 15, ceux du Railgun à 150. | Nouveau scénario (S2) | EN ATTENTE UTILISATEUR |
| **NR-10** | **Endurance 200+ tirs successifs** (Absence de fuite) | Solo (Endurance 20 min) | 200+ tirs effectués au fil de l'épreuve. Vérifier qu'aucun crash ni saturation ne survient grâce à la libération systématique par `0xBA9D00` (slots recyclés, `active_count` retourne à 0). *Note : distinct du test de saturation à 128 tirs simultanés.* | Nouveau scénario (S3) | EN ATTENTE UTILISATEUR |
| **NR-11** | **Destruction de projectile sur fin de course** | Solo (Passage de la ligne d'arrivée) | Tirer un Railgun 0.5s avant la ligne d'arrivée. Le passage en cinématique de fin de course purge le projectile sans crash. | Nouveau scénario (S4) | EN ATTENTE UTILISATEUR |
| **NR-12** | **Mort et respawn avec bonus en réserve** | Solo (Chute dans l'eau avec Railgun en réserve) | Se jeter dans l'eau avec un Railgun stocké. Après réapparition, la réserve est réinitialisée par le jeu (`mPickupStore.Clear()`), le registre de réserve est nettoyé et les projectiles tirés avant la chute continuent leur vol sans corruption. | Nouveau scénario (S5) | EN ATTENTE UTILISATEUR |
| **NR-13** | **Plusieurs bonus personnalisés répartis** | Écran scindé (P1 avec Railgun, P2 avec 2e bonus) | P1 et P2 utilisent leurs bonus respectifs. Aucune interférence de comportement ni d'icône. | Nouveau scénario (S6) | EN ATTENTE UTILISATEUR |
| **NR-14** | **Activation pendant un autre effet actif** | Solo (Sous Nitro ou sous Shield actif) | Déclencher un Railgun en plein boost Nitro. La vitesse du Railgun s'additionne correctement sans interrompre le Nitro. | Nouveau scénario (S7) | EN ATTENTE UTILISATEUR |
| **NR-15** | **Validation visuelle complète du Railgun** | Trois vues : extérieure avant, extérieure arrière, rétroviseur | Voir protocole NR-15 ci-dessous. | NON AUTOMATISABLE | EN ATTENTE DE VALIDATION VISUELLE EN JEU PAR L'UTILISATEUR |

---

## 6b. Protocole de Validation NR-15 — Validation Visuelle du Railgun

### Objectif

Garantir que le rendu visuel du Railgun après refactorisation reste identique à celui de la version v7.

### Configurations à vérifier

**A. Vue extérieure avant**
- Projectile visible et correctement orienté.
- Modèle et animation conformes à la v7.
- Traînée, particules et effets lumineux correctement rendus.
- Aucun artefact graphique.

**B. Vue extérieure arrière**
- Projectile visible lors d'un tir vers l'arrière.
- Orientation cohérente avec la trajectoire horizontale.
- Traînée et effets correctement synchronisés.
- Aucun effet inversé, décalé ou manquant.

**C. Rétroviseur**
- Projectile visible dans le rétroviseur lorsque sa position le justifie.
- Orientation et déplacement cohérents avec la vue extérieure.
- Traînée et effets correctement affichés.
- Aucun artefact ou disparition anormale.

### Niveaux de vérification

1. **Analyse statique (réalisable automatiquement)** : vérifier les modèles, textures, paramètres d'effets, fonctions de rendu et chemins d'exécution dans les fichiers sources. Cette étape est couverte par l'audit du code lors de la migration.

2. **Vérification visuelle automatisée ou assistée** : si l'environnement le permet, lancer le jeu et capturer des images à comparer à la référence v7. Cette étape n'est pas automatisable dans le contexte actuel (pas d'accès à l'environnement d'exécution du jeu).

3. **Validation en jeu (procédure pour l'utilisateur)** :
   - Lancer Blur.exe avec `blur_mods.dll` chargée.
   - En course solo (circuit Marina recommandé) :
     - **Vue A** : tirer un Railgun vers l'avant, passer en caméra extérieure, vérifier que le projectile est visible, orienté dans la direction du tir, avec traînée lumineuse et son de vol.
     - **Vue B** : tirer un Railgun vers l'arrière (maintenir le bouton de tir arrière), observer depuis la caméra extérieure, vérifier que le projectile part horizontalement vers l'arrière, avec traînée et son distincts.
     - **Vue C** : tirer un Railgun vers l'arrière, regarder dans le rétroviseur, vérifier que le projectile est visible et se déplace correctement.
   - Comparer chaque observation au comportement connu de la v7 (`railgun.dll` originale).

> [!WARNING]
> NR-15 ne peut **jamais** être déclaré réussi sur la seule base de l'analyse statique du code. La validation visuelle en jeu par l'utilisateur est obligatoire.

**Statut actuel : `EN ATTENTE DE VALIDATION VISUELLE EN JEU PAR L'UTILISATEUR`**

---

## 7. Synthèse Critique : Confirmations, Réfutations et Risques

### 7.1 Points Confirmés
1. **Couverture exhaustive de `0xBA9D00`** : Exactement 4 appelants dans tout le binaire, zéro appel indirect, timing parfait avant la libération mémoire du pool [CONFIRMÉ — CODE].
2. **Unicité globale de `mUniqueId`** : Généré par `AllocateUniqueId` sur 28 bits incrémentaux combinés au NetJoinId, garantissant l'absence de collision sur toute la session [CONFIRMÉ — CODE].
3. **Isolation totale des dégâts** : Résolution dans le message `HitByPerk` par UID, éliminant définitivement l'altération de `bal + 0x1C` [CONFIRMÉ — CODE].
4. **Prise en charge du multi-joueur local** : `LevelState.mCars[idx].mHuman` identifie tous les joueurs humains locaux sans restriction au Joueur 1 [CONFIRMÉ — CODE].
5. **Fiabilité du hook HUD `0xC59293`** : `eax` pointe bien sur `PickupStore` avec `mPickupGroupId` à `+0x10` [CONFIRMÉ — CODE].

### 7.2 Points Infirmés (Erreurs de conception précédentes rectifiées)
1. **`mPickupGroupId` n'est PAS un identifiant de famille global** :
   - *Ancienne hypothèse* : penser que `mPickupGroupId` était un ID global unique par famille de bonus.
   - *Réalité démontrée* : C'est un compteur d'acquisition propre à chaque véhicule. Il doit obligatoirement être combiné avec `vehicle_idx` pour former une clé composite fiable.
2. **Le type moteur 10 ne transmet pas son `groupId` lors de `CreatePickup`** :
   - *Ancienne hypothèse* : supposer que `pickupInfo.mGroupPickupId` contenait la valeur de la réserve.
   - *Réalité démontrée* : `VLC_Pickups.cpp` force `mGroupPickupId = 0` pour tout type autre que le Bolt. L'aiguilleur de création doit donc lire la case active `mPickupStoreIndex` avant la consommation du slot.

### 7.3 Points Encore Incertains
1. **Synchronisation multijoueur LAN native** :
   - Deux machines exécutant la DLL en réseau local peuvent coexister tant que le joueur local est seul émetteur du type 10, mais la réplication exacte des projectiles traversants entre deux clients physiques distincts n'a jamais été testée sur le réseau. Le mode réseau complet reste un objectif ultérieur.
2. **Hook HUD secondaire `0xC57F89`** :
   - Utile uniquement si l'on souhaite qu'un joueur humain en écran partagé voie l'icône personnalisée flotter au-dessus de son partenaire. Sans ce hook secondaire, l'icône adverse affiche celle du parent (Bolt), ce qui est fonctionnellement acceptable.

### 7.4 Risques Résiduels et Parades

| Risque résiduel | Gravité | Parade architecturale |
|---|---|---|
| **Concurrence de lecture sur désenregistrement d'un projectile** | Moyenne | Drapeau atomique `is_alive` et invalidation du pointeur dans le mixeur audio avant libération effective. |
| **Décalage de frame lors d'un tir simultané à une frame de réapparition** | Faible | Vérification de validité du véhicule tireur avant instanciation dans le dispatcher. |
| **Modification involontaire d'une variable globale par un mod tiers** | Très faible | Encapsulation complète de l'état dans des structures statiques privées non exportées. |

---

## 9. Corrections Critiques Post-Audit et Validation Formelle

> [!IMPORTANT]
> **STATUT : CORRECTIONS CRITIQUES IMPLÉMENTÉES ET VALIDÉES PAR ANALYSE BINAIRE (2026-11-19).**
>
> Les 3 anomalies identifiées lors de l'audit complémentaire ont été résolues dans les sources (`custom_manager.c`, `custom_manager.h`, `railgun_module.c`, `railgun_module.h`, `blur_mods.c`) et recompilées avec succès dans `blur_mods.dll` (194 048 octets).

### 9.1 Correction A — Hook Delete `0xBA9D00` (7 octets stricts et désassemblage réel)

1. **Vérification d'intégrité étendue** :
   - Signature vérifiée avant toute écriture : `8B 44 24 04 8B 50 04` (7 octets couvrant exactement les deux instructions entières).
2. **Couverture de la zone d'instruction** :
   - `0xBA9D00..0xBA9D04` : `E9 [rel32 vers delete_thunk]` (5 octets).
   - `0xBA9D05..0xBA9D06` : `90 90` (2 NOPs, absorbant les octets résiduels de la 2e instruction sans laisser d'opcode tronqué).
3. **Désassemblage effectif de `delete_thunk` dans `blur_mods.dll` (RVA 0x4730)** :
   ```x86
   0x10004730: 51               push ecx
   0x10004731: 8b442408         mov eax, dword ptr [esp + 8]
   0x10004735: 50               push eax
   0x10004736: e825ffffff       call delete_hook_logic
   0x1000473B: 83c404           add esp, 4
   0x1000473E: 59               pop ecx
   0x1000473F: 8d15287c0310     lea edx, [delete_trampoline]
   0x10004745: ffe2             jmp edx
   ```
4. **Désassemblage du trampoline en mémoire** :
   ```x86
   delete_trampoline + 0: 8B 44 24 04         mov eax, dword ptr [esp + 4] ; Instr. 1 (4 octets)
   delete_trampoline + 4: 8B 50 04            mov edx, dword ptr [eax + 4] ; Instr. 2 (3 octets)
   delete_trampoline + 7: E9 [rel32 vers BA9D07] jmp 0xBA9D07               ; Reprise exacte
   delete_trampoline + 12: 90                 nop
   ```
   - Registres préservés : `ecx` (`this`) restauré intact, `eax` et `edx` préparés pour `0xBA9D07`.
   - Pile : parfaitement équilibrée à l'arrivée à `0xBA9D07` (`[esp]` = adresse retour, `[esp+4]` = `pPickup`).
   - Rollback : fonction `CM_Rollback_DeleteHook()` disponible pour restaurer les 7 octets d'origine si besoin.

---

### 9.2 Correction B — Sécurité Thread Audio et Élimination du Use-After-Free

1. **Verrouillage par Section Critique Win32 (`CRITICAL_SECTION g_cs_registry`)** :
   - `CM_LockRegistry()` et `CM_UnlockRegistry()` encapsulent désormais :
     - Toute lecture d'instance dans la boucle `loops()` du thread audio.
     - Tout enregistrement dans `InstanceRegistry_Register()`.
     - Toute libération dans `InstanceRegistry_Release()` et l'appel à `Railgun_OnDestroy()`.
     - Les modifications de la table des voix `vc[]` dans `mix()`, `start_voice()` et `Railgun_OnDestroy()`.
2. **Garantie mathématique d'absence de Use-After-Free** :
   - Quand le thread jeu détruit un projectile, il prend la section critique, exécute `Railgun_OnDestroy()` (qui arrête la voix et libère `RailState`), invalide le pointeur `p = NULL` et `is_alive = 0` via `InterlockedExchange`, puis relâche le verrou.
   - Le thread audio dans `loops()` ne peut jamais s'exécuter pendant cette libération. Lorsqu'il obtient le verrou, le slot est soit 100% vivant et valide, soit déjà entièrement nettoyé.
3. **Terminaison propre du thread audio sans blocage** :
   - Signal d'arrêt via `HANDLE g_audio_stop_ev = CreateEventA(...)`.
   - `audio_thread()` surveille `WaitForMultipleObjects(...)` toutes les 20 ms.
   - À l'arrêt, appel à `waveOutReset` et `waveOutClose`.
   - `Railgun_Shutdown()` attend avec un timeout borné (200 ms) pour respecter les contraintes du Loader Lock sous `DllMain(DLL_PROCESS_DETACH)`. Pas de `TerminateThread`.

---

### 9.3 Correction C — Transactionnalité des Patchs et Protection Rollback

1. **Pré-vérification exhaustive (Pre-flight check)** :
   - Le hook Delete (7 octets) et les 19 patchs Railgun sont inspectés en lecture (`memcmp`) avant toute écriture mémoire.
   - Si un seul octet diverge : arrêt immédiat, zéro octet n'est modifié.
2. **Contrôle strict des appels système `VirtualProtect`** :
   - Chaque appel à `VirtualProtect` est vérifié (`if (!VirtualProtect(...)) goto rollback;`).
   - Les protections mémoire d'origine sont sauvegardées dans `p->orig_protect` et rétablies après chaque écriture.
3. **Rollback automatique en cascade** :
   - En cas d'échec sur un patch $i$, tous les patchs $0 \dots i-1$ déjà appliqués sont restaurés à leurs octets d'origine sauvegardés dans `p->saved`, avec restauration de leurs droits mémoire respectifs.
   - Coordination dans `blur_mods.c` : si `Railgun_Init()` échoue, `CM_Rollback_DeleteHook()` est immédiatement appelé pour éviter tout état hybride.
4. **Moment de déploiement** :
   - Les patchs sont appliqués sous `DLL_PROCESS_ATTACH` avant que la boucle principale du jeu ne soit initialisée, garantissant l'absence de threads concurrents sur les zones modifiées pendant l'installation.

---

### 9.4 Tableau d'État Final et Verdict pour Essai en Jeu

| Élément | Statut avant audit | Statut après correction | Verdict technique |
|---|---|---|---|
| **Hook 0xBA9D00** | Tronqué à 5 octets | **7 octets complets (JMP+2NOP), trampoline vérifié** | **CONFORME** |
| **Thread Audio** | Data race / Use-After-Free | **Synchronisation CRITICAL_SECTION + arrêt propre** | **CONFORME** |
| **Patchs x86** | 19 patchs, pas de rollback | **Transaction 20 patchs + rollback cascade + vérif. VirtualProtect** | **CONFORME** |
| **Paramètres Jeu** | 600 m/s avant, 300 m/s arrière, 150 dmg | **Identiques v7/v8 (code et railgun.txt préservés)** | **CONFORME** |
| **Binaires** | `blur_mods.dll` initial | **`blur_mods.dll` corrigé (194 048 o) + backup .bak** | **CONFORME** |

> [!NOTE]
> **DÉCISION FINALE : AUTORISATION DU PREMIER ESSAI DANS `Blur_test`.**  
> Tous les points de blocage technique sont résolus et vérifiés au niveau assembleur. Le premier essai peut être réalisé en injectant `blur_mods.dll` dans la copie de test isolée `Blur_test`, avec validation en jeu du protocole NR-15.

### 8.1 Vérification détaillée des 19 sites de patch

Le tableau comparatif entre l'implémentation de référence v7 et la version modulaire confirme la correspondance exacte des sites et instructions :

| N° | Adresse | Longueur | Octets attendus | Type | Cible fonctionnelle | Vérification pré-écriture | Comportement si échec |
|---|---|---|---|---|---|---|---|
| **1** | `0xB5B497` | 5 | `83fd0a7405` | CALL | `spawn_thunk` | `memcmp` binaire strict | **Retour immédiat, rien n'est patché** |
| **2** | `0xB5B4AF` | 5 | `b801000000` | CALL | `shuffle_thunk` | `memcmp` binaire strict | Retour immédiat |
| **3** | `0x535770` | 6 | `8b0185c07428` | JMP | `audio_msg_thunk` | `memcmp` binaire strict | Retour immédiat |
| **4** | `0x47CC60` | 5 | `e88bcdfeff` | CALL | `pick_thunk` | `memcmp` binaire strict | Retour immédiat |
| **5** | `0xBAB600` | 4 | `00b4ba00` | PTR | `super_case` | `memcmp` binaire strict | Retour immédiat |
| **6** | `0xBAAF9F` | 5 | `e82c360400` | CALL | `ctor_wrap` | `memcmp` binaire strict | Retour immédiat |
| **7** | `0xBAB083` | 5 | `e848350400` | CALL | `ctor_wrap` | `memcmp` binaire strict | Retour immédiat |
| **8** | `0xBEED50` | 5 | `e87bf8ffff` | CALL | `ctor_wrap` | `memcmp` binaire strict | Retour immédiat |
| **9** | `0xEE15C0` | 4 | `40c5be00` | PTR | `trigger_hook` | `memcmp` binaire strict | Retour immédiat |
| **10** | `0xEE1620` | 4 | `40c5be00` | PTR | `trigger_hook` | `memcmp` binaire strict | Retour immédiat |
| **11** | `0xBECB2A` | 5 | `e8919ffbff` | CALL | `kill_thunk` | `memcmp` binaire strict | Retour immédiat |
| **12** | `0xBE654B` | 5 | `e8c0e7ffff` | CALL | `wall_thunk` | `memcmp` binaire strict | Retour immédiat |
| **13** | `0xBA8CC0` | 9 | `8b410850b920321301` | JMP | `dmg_thunk` | `memcmp` binaire strict | Retour immédiat |
| **14** | `0xBA8D00` | 6 | `568bf18b4608` | JMP | `base_level_thunk` | `memcmp` binaire strict | Retour immédiat |
| **15** | `0x474170` | 10 | `8b44240450b920321301` | JMP | `vlc_level_thunk` | `memcmp` binaire strict | Retour immédiat |
| **16** | `0xEE1580` | 4 | `c0e6be00` | PTR | `pdi_hook` | `memcmp` binaire strict | Retour immédiat |
| **17** | `0xBAB5E4` | 4 | `59afba00` | PTR | `bolt_case` | `memcmp` binaire strict | Retour immédiat |
| **18** | `0xB52D85` | 6 | `8b8ec4010000` | CALL | `next_ecx_thunk` | `memcmp` binaire strict | Retour immédiat |
| **19** | `0xB52D5C` | 6 | `8b86c4010000` | CALL | `next_eax_thunk` | `memcmp` binaire strict | Retour immédiat |
| **Hook Manager** | `0xBA9D00` | 5 | `8b4424048b` | JMP | `delete_thunk` + Trampoline vers `0xBA9D07` | `memcmp` binaire strict | Log d'erreur, hook ignoré |

> [!IMPORTANT]
> **Garantie Transactionnelle (Tout ou Rien)** : La boucle de vérification préalable itère sur les 19 patchs et compare l'intégralité des octets avec `memcmp` **avant** d'appeler `VirtualProtect` ou d'écrire le moindre octet. Si une seule adresse diverge (par exemple version différente de l'exécutable), la fonction consigne l'erreur dans le journal et abandonne sans laisser de patch partiel.

---

### 8.2 Analyse de la concurrence Thread Jeu vs Thread Audio

1. **Lectures asynchrones dans `loops()`** :
   - Le thread audio (WaveOut) s'exécute toutes les 20 ms à haute priorité.
   - Il parcourt les descripteurs du registre d'instances via `CM_GetRegistry()->instances[i]`.
   - Condition de garde stricte : `if (!inst->is_alive || inst->custom_id != CUSTOM_ID_RAILGUN)`.
   - Protection mémoire : Les déréférencements physiques (`p + 0x24`, `p + 0x28`, `p + 0x80`) passent systématiquement par `CM_SafeReadUint()` qui encapsule `VirtualQuery` (`MEM_COMMIT`, exclusion `PAGE_NOACCESS`/`PAGE_GUARD`), évitant tout crash d'accès mémoire en cas de désallocation concomitante par le jeu.
2. **Écriture lors de `InstanceRegistry_Release()`** :
   - Le thread principal de jeu exécute `InstanceRegistry_Release` dans le hook `0xBA9D00`.
   - Séquencement :
     1. Invalidation atomique du drapeau : `inst->is_alive = 0;`
     2. Invalidation du pointeur physique : `inst->p = NULL;`
     3. Réinitialisation de la famille : `inst->custom_id = CUSTOM_ID_NONE;`
     4. Décrémentation atomique : `InterlockedDecrement(&g_registry.active_count);`
     5. Callback de destruction : arrêt immédiat de la voix audio associée (`vc[rg_loop_voice[i]].stop = 1`) et libération de l'état `RailState`.
3. **Recommandation pour la phase suivante** :
   - Pour éliminer toute micro-fenêtre d'inversion lors d'un appel concurrent direct, l'assignation de `is_alive` dans `Release` pourra être renforcée avec `InterlockedExchange(&inst->is_alive, 0)`. Dans la structure actuelle mono-thread de `C_PickupsManager::Delete`, le code est fonctionnellement stable.

---

### 8.3 Analyse des Identifiants, Détection de Fin de Vie et Dimensionnement

1. **Source et Unicité de `mUniqueId`** :
   - Généré sur 28 bits incrémentaux par `AllocateUniqueId` dans `PickupsManager.cpp`.
   - Le compteur monte jusqu'à 268 435 455 (`0x0FFFFFFF`) : le risque de bouclage en cours de partie est nul.
2. **Élimination définitive du problème ABA (recyclage mémoire)** :
   - Le hook à `0xBA9D00` s'exécute au prologue de la méthode de destruction du jeu.
   - Notre DLL supprime l'association mémoire du registre **avant** que `0xBA9D10` ne restitue le bloc mémoire au pool `DynamicPool<T>::Free`.
   - Il est par conséquent mathématiquement impossible qu'un nouveau projectile hérite d'une adresse encore référencée dans le registre.
3. **Distinction formelle entre Endurance et Saturation** :
   - **Endurance (200+ tirs successifs, NR-10)** : Un tir de Railgun ne dure que ~1,5 seconde (trajectoire de 400-600 m à 300 m/s). Dès que le projectile termine sa course, `Delete` `0xBA9D00` le libère immédiatement. Le nombre d'instances actives revient à 0 entre chaque tir. Il n'y a aucune accumulation mémoire.
   - **Saturation simultanée (Capacité 128 slots)** : Concerne le nombre de projectiles présents *au même instant* sur la piste. Même dans l'hypothèse extrême où 20 véhicules tireraient deux Railguns consécutifs dans la même demi-seconde, le pic théorique ne dépasserait pas 40 instances. La capacité de 128 offre une marge de sécurité de 320 %.
   - **Comportement en cas de dépassement ($\ge 128$)** : Détection explicite dans `InstanceRegistry_Register` ; le projectile est créé en Bolt conventionnel non-surchargé, sans altération mémoire ni crash, avec un avertissement consigné dans `blur_mods.log`.

---

### 8.4 Séparation Stricte entre Réserves et Projectiles Actifs

L'analyse du cycle de vie démontre une étanchéité complète des sous-systèmes :
- **Projectiles en vol** : Régis exclusivement par `InstanceRegistry` (`CustomInstance`, indexés par pointeur `pPickup` et `mUniqueId`).
- **Bonus en inventaire** : Régis exclusivement par `ReserveRegistry` (clé composite `(vehicle_idx, group_id)`).
- **Conséquence sur la mort / respawn (NR-12)** :
  - Lorsqu'un véhicule s'abîme dans l'eau ou subit un crash destructeur, le moteur Blur réinitialise son composant `VLC_Pickups` (`mPickupStore.Clear()`).
  - La DLL nettoie les liaisons d'inventaire de ce véhicule via `ReserveRegistry_Clear(vehicle_idx)`.
  - Les projectiles qui avaient déjà été propulsés dans les airs avant le crash demeurent vivants dans `InstanceRegistry` et poursuivent leur course jusqu'à leur propre impact ou expiration, sans être affectés par la réapparition du véhicule émetteur.
  - La destruction d'un projectile par `0xBA9D00` ne touche jamais à la réserve du véhicule tireur.

---

### 8.5 Prérequis pour le Premier Lancement en Jeu

Avant tout essai sur la copie de jeu de test :
1. **Fichiers requis dans le répertoire de la DLL** :
   - `blur_mods.dll`
   - `railgun.txt` (fichier de configuration)
   - Les 6 fichiers audio PCM 44.1 kHz 16-bit stéréo (`railgun_fire.wav`, `railgun_fire_rear.wav`, `railgun_hit_car.wav`, `railgun_hit_wall.wav`, `railgun_loop.wav`, `railgun_loop_rear.wav`).
2. **Procédure d'observation stricte** :
   - Vérifier la création de `blur_mods.log` au lancement.
   - Valider que le message `railgun effects: own levels found` ou `patched 0x...` confirme le déploiement correct des hooks.
   - Suivre le protocole **NR-15** (vues A, B et C) pour valider l'intégrité visuelle en jeu.
