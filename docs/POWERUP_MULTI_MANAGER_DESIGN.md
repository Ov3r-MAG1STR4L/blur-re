# Architecture de l'Infrastructure Multi-Bonus : Audit et Conception Technique

**Date :** 2026-11-19  
**Statut :** AUDIT DE CONCEPTION (LECTURE SEULE — AUCUN FICHIER DU JEU NI DLL MODIFIÉ)  
**Objectif :** Définir les fondations techniques permettant la cohabitation du Railgun existant et de nouveaux Power-Ups personnalisés (à commencer par une onde de choc basée sur la classe Barge) au sein du moteur de *BLUR* (2010).

---

## 1. Analyse critique du gestionnaire d'instances actuel (Railgun v7)

### 1.1 Fonctionnement actuel
Dans le code actuel de `natif/railgun/railgun.c` (v7) :
- Une structure globale unique `Rail` gère l'état :
  ```c
  typedef struct { char *p; int pierced; DWORD last_wall; int rear; char *bal; unsigned uid; } Rail;
  #define MAX_RAILS 32
  static Rail rails[MAX_RAILS];
  ```
- **Attribution d'une instance** : au moment de `CreatePickup`, la variable globale `next_is_rail` est armée (1 pour tir avant, 2 pour tir arrière). Dans `after_ctor`, la première entrée de `rails[]` dont `p == NULL` est réquisitionnée (`r->p = self`).
- **Libération actuelle** : il n'existe **aucune libération active à la destruction**. La fonction `before_ctor` met seulement `r->p = NULL` lorsqu'un *nouveau* Bolt alloué par le pool réutilise par hasard la même adresse mémoire `self`.

### 1.2 Limites et risques identifiés du modèle v7
1. **Fuite d'emplacements mémoire (Capacity Exhaustion)** : si 32 tirs de Railgun se succèdent sans que le pool du jeu ne recycle les mêmes adresses, `rails[]` est saturé. Au 33e tir, `after_ctor` échoue et le tir devient un simple Bolt standard (`say("more than %d railguns alive: this one is a plain Bolt")`).
2. **Mono-bonus exclusif** : toutes les variables d'état et tous les crochets (`is_rail`, `in_trigger`, `next_is_rail`) sont entièrement dédiés à la logique unique du Railgun.
3. **Mono-classe Bolt** : les hooks d'interception supposent que tout bonus personnalisé est un `C_PickupBlindfireProjectile` (classe 6).
4. **Monothread / Variables globales volatiles** : `next_is_rail`, `next_shooter` et `pending_uid` sont des variables scalaires globales exposées si deux créations de pickups s'enchaînaient de façon asynchrone.

---

## 2. Gestionnaire d'instances universel (Multi-Instance Manager)

### 2.1 Cycle de vie complet et hook de destruction `0xBA9D00`

L'audit de `Blur.exe` a identifié la fonction maîtresse de libération des objets bonus :
- **Adresse** : `0xBA9D00` (`C_PickupsManager::Delete(C_PickupBase* pPickup)`)
- **Convention** : `__thiscall` (`ecx = C_PickupsManager*`, `[esp + 4] = pPickup`)

L'analyse exhaustive des références croisées dans le binaire révèle exactement **4 sites d'appel** dans `Blur.exe`, couvrant 100 % des destructions d'objets :
1. `0xBA9F2B` : purge de la liste active `mPickupList` dans `KillAllPickups()`.
2. `0xBA9FB6` : purge de la liste tampon `mBufferedList` dans `KillAllPickups()`.
3. `0xBAA1D4` : remplacement d'un pickup tamponné dans `mBufferedList`.
4. `0xBABA44` : boucle principale de mise à jour (`C_PickupsManager::Update`) lorsqu'un pickup a son drapeau `mKillPickup == true` (fin de vie naturelle, impact, mur, expiration de timer).

```mermaid
sequenceDiagram
    participant M as C_PickupsManager
    participant P as Instance Custom (Bolt/Barge)
    participant H as Hook Delete (0xBA9D00)
    participant R as Multi-Instance Registry
    participant Pool as DynamicPool<T>

    Note over P: Fin de vie (mKillPickup = true ou expiration)
    M->>H: Delete(pPickup)
    H->>R: Lookup(pPickup)
    alt Instance Custom trouvée
        R->>P: OnDestroy(instance) [Arrêt audio, stats, FX]
        R->>R: ReleaseSlot(instance)
    else Objet standard Blur
        Note over R: Pas dans le registre custom
    end
    H->>Pool: DynamicPool::Free(pPickup) [Code d'origine 0xBA9D10]
```

### 2.2 Prévention des risques critiques

| Risque | Mécanisme de prévention dans le nouveau gestionnaire |
|---|---|
| **Réutilisation d'adresse mémoire (ABA Problem)** | Lorsqu'un objet est détruit, `Delete` (`0xBA9D00`) est exécuté **avant** que la mémoire ne soit remise dans la liste libre du pool (`DynamicPool::Free`). En supprimant immédiatement le pointeur de notre registre dans l'entrée du hook, l'adresse devient libre. Si une allocation ultérieure réutilise la même adresse, elle sera enregistrée comme une nouvelle entité sans conflit. |
| **Double libération (Double Free)** | La recherche dans la table se fait par pointeur `pPickup`. Dès la première interception, `entry->p = NULL` et l'état passe à `SLOT_FREE`. Tout appel subséquent accidentel avec le même pointeur ne trouvera aucune entrée active. |
| **Collision d'UID** | Chaque instance reçoit à la fois son pointeur mémoire physique `void* p` et son identifiant unique de jeu `U32 mUniqueId` (`[p + 0x14]`). La validation croisée `(entry->p == p && entry->uid == *(U32*)(p + 0x14))` garantit l'absence totale de faux positifs. |
| **Saturation de capacité** | Passer d'un tableau fixe de 32 entrées à une table de **128 descripteurs** préalloués statiquement (évite tout `malloc` en pleine frame de course), indexée par hachage de pointeur avec résolution linéaire. 128 instances simultanées couvrent largement 20 véhicules tirant en boucle. |

### 2.3 Structure de données proposée

```c
typedef enum {
    CUSTOM_ID_NONE     = 0,
    CUSTOM_ID_RAILGUN  = 1,   /* Parent: Blindfire (Bolt) */
    CUSTOM_ID_EMPWAVE  = 2,   /* Parent: Barge */
    CUSTOM_ID_MAX
} CustomPowerupId;

typedef struct CustomInstance {
    void*            p;            /* Pointeur vers l'objet C_PickupBase */
    unsigned int     uid;          /* mUniqueId du jeu (+0x14) */
    CustomPowerupId  custom_id;    /* Famille du bonus */
    int              firing_idx;   /* Index du véhicule tireur (+0x20) */
    unsigned char    sub_type;     /* Normal, Reversed, etc. */
    DWORD            spawn_tick;   /* Timestamp de création */
    void*            custom_data;  /* Données d'état propres (ex: RailState, BargeState) */
    
    /* VTable de callbacks propres au bonus personnalisé */
    void (*OnUpdate)(struct CustomInstance* inst);
    void (*OnHitVehicle)(struct CustomInstance* inst, int target_idx);
    void (*OnHitWall)(struct CustomInstance* inst, const float* pos);
    void (*OnDestroy)(struct CustomInstance* inst);
} CustomInstance;

#define INSTANCE_REGISTRY_CAPACITY 128
typedef struct {
    CustomInstance instances[INSTANCE_REGISTRY_CAPACITY];
    volatile LONG  active_count;
} InstanceRegistry;
```

---

## 3. Identification des bonus dans la réserve

### 3.1 Anatomie de `PickupStore` et `mPickupGroupId`
Dans le moteur de Blur (`VehiclePickupInfo.h` et `VLC_Pickups.cpp`) :
```cpp
typedef struct PickupStore {
    E_PICKUP_TYPE     mType;              // +0x00 (4 octets) : type de base (ex: 10 pour SuperShield)
    char              mDroppedByIndex;    // +0x04 (1 octet)
    int               mNumShots;          // +0x08 (4 octets) : munitions restantes
    bool              mInfiniteAmmo;      // +0x0C (1 octet)
    int               mPickupGroupId;     // +0x10 (4 octets) : séquence d'acquisition
    float             mDistancePickedUp;  // +0x14 (4 octets) : distance sur le circuit
} PickupStore; // Taille totale = 24 octets (0x18)
```

### 3.2 Vérifications approfondies du comportement moteur

1. **`mPickupGroupId` est-il unique pour chaque famille ?**
   - **NON (CONFIRMÉ — CODE)**. Dans `VLC_Pickups.cpp` (l. 1271) :
     `pus.mPickupGroupId = mGroupPickupId++;`
     `mGroupPickupId` est un compteur scalaire incrémenté de 1 à chaque ramassage, et il est membre de `C_VehicleComponent_Pickups` (`VLC_Pickups.h` l. 187).
     **Deux véhicules différents peuvent donc avoir le même `mPickupGroupId`.**
   - En revanche, pour un véhicule donné, la combinaison `(vehicle_index, mPickupGroupId)` est **strictement unique** pour chaque prise de bonus au cours de la course.

2. **Est-il conservé pendant toute la présence dans la réserve ?**
   - **OUI (CONFIRMÉ — CODE)**. Tant que la case n'est pas vidée par un tir ou un crash, la structure `PickupStore` reste intacte dans le vecteur `mPickupStore`. Même lors de l'échange de places de cases (bouton d'inversion des bonus), les structures complètes sont permutées (`VLC_Pickups.cpp` l. 2501-2503).

3. **Est-il transmis lors de l'utilisation ?**
   - **ATTENTION (CONFIRMÉ — CODE)**. Dans `VLC_Pickups.cpp` (l. 1389-1393) :
     ```cpp
     if(info.mPickupStoreIndex >= 0 && info.mPickupStoreIndex < info.mPickupStore.Size() && p_PickupType == E_PICKUP_TYPE_BLINDFIRE)
         pickupInfo.mGroupPickupId = info.mPickupStore[info.mPickupStoreIndex].mPickupGroupId;
     else
         pickupInfo.mGroupPickupId = 0;
     ```
     Le jeu remet `mGroupPickupId` à 0 pour tout type qui n'est pas un Bolt ! Pour le type 10, `pickupInfo.mGroupPickupId` est donc 0 à l'entrée de `CreatePickup`.
   - **Conséquence directe** : l'infrastructure multi-bonus **doit** intercepter `mPickupStoreIndex` au moment du tir (dans `super_setup` ou en amont de `CreatePickup`) pour récupérer la vraie identité du bonus dans la réserve avant que la case ne soit consommée.

4. **Comportement en cas de mort / respawn** :
   - `info.mPickupStore.Clear()` et `info.mPickupStoreIndex = -1` sont appelés lors d'un reset de véhicule (`VLC_Pickups.cpp`). Toutes les cases de réserve sont effacées.

5. **Cohabitation de plusieurs type 10 dans la réserve** :
   - Le vecteur `mPickupStore` gère sans aucun problème plusieurs entrées ayant `mType == 10`.
   - Exemple : Slot 0 = Type 10 (Railgun), Slot 1 = Type 10 (EMP Barge). Le joueur peut basculer entre les deux avec la touche d'alternance des bonus ; `info.mPickupStoreIndex` commute entre 0 et 1.

### 3.3 Registre d'inventaire complémentaire
Puisque le jeu ne stocke qu'un type de base (10) dans `mPickupStore[i].mType`, le système multi-bonus maintient une table d'inventaire DLL :
```c
typedef struct {
    int              vehicle_idx;
    int              group_id;
    CustomPowerupId  custom_id;
} ReserveSlotBinding;

#define MAX_RESERVE_BINDINGS 64
static ReserveSlotBinding g_reserve_bindings[MAX_RESERVE_BINDINGS];
```
- Lors du ramassage (`PickupPickedUp` à `0x47CC60`) : on enregistre `(vehicle_idx, group_id) -> custom_id`.
- Lors du rendu HUD : recherche par `(vehicle_idx, group_id)`.
- Lors du tir : recherche par `(vehicle_idx, group_id)`, instanciation de la classe parente correspondante (Bolt ou Barge), puis purge de l'entrée du registre de réserve.

---

## 4. Architecture d'affichage HUD

### 4.1 Analyse du hook `0xC59293` dans `UIPerks2::Render`

Le rendu des cases du joueur local est effectué dans `UIPerks2::Render` (`0xC58130`).
Aux adresses `0xC59273`-`0xC59293` :
```x86
0xC59273: mov edx, dword ptr [esi + 0x1d8]   ; edx = m_pPickupInfo (VehiclePickupInfo*)
0xC59279: mov eax, dword ptr [edx + 0x10]   ; eax = début du buffer mPickupStore
0xC5927C: mov ecx, dword ptr [esp + 0x18]   ; ecx = offset en octets de la case i (i * 0x18)
0xC59280: movzx edx, byte ptr [esi + 0x272] ; edx = m_bHasExtraBoltMod
0xC59287: add eax, ecx                      ; eax = &mPickupStore[i] !
0xC59289: mov ecx, dword ptr [eax + 8]      ; ecx = mNumShots
0xC5928C: push edx                          ; arg3: bHasExtraBoltMod
0xC5928D: mov edx, dword ptr [eax]          ; edx = mType
0xC5928F: push ecx                          ; arg2: sAmount (mNumShots)
0xC59290: push edx                          ; arg1: ePickupType (mType)
0xC59291: mov ecx, esi                      ; ecx = UIPerks2* (this)
0xC59293: call 0xc554c0                     ; CALL UIPerks2::GetPerkInfo (5 octets: E8 28 C2 FF FF)
```

### 4.2 Préservation stricte de la convention d'appel
- L'instruction à `0xC59293` est un call relatif x86 standard de 5 octets (`E8 xx xx xx xx`).
- **Conception du hook** :
  Remplacer `call 0xC554C0` par `call Hook_UIPerks2_GetPerkInfo`.
  Dans ce hook :
  - `ecx` est le pointeur `UIPerks2*`.
  - `eax` contient encore l'adresse de la case `&m_pPickupInfo->mPickupStore[i]` !
  - `[eax + 0x10]` contient `mPickupGroupId`.
  - Arguments sur la pile : `[esp + 4]` = type, `[esp + 8]` = numShots, `[esp + 0xC]` = hasExtraBolt.
  - Si `type != 10`, le hook saute directement à `0xC554C0` (comportement d'origine préservé à 100 %).
  - Si `type == 10`, le hook lit `group_id = *(int*)(eax + 0x10)` et l'index du véhicule, interroge le registre d'inventaire, et renvoie le bloc `C_UIPerkInfo*` spécifique (texture 104 blanc titane pour Railgun, texture personnalisée ou teinte distincte pour l'onde EMP).

### 4.3 Analyse des 4 chemins de rendu HUD

| Chemin | Élément UI | Classe moteur | Adresse Render | Traitement multi-bonus |
|---|---|---|---|---|
| **HUD Principal** | `Perks_MainHUD` (61) | `UIPerks2` | `0xC58130` | **Couvert directement** par le hook `0xC59293`. |
| **HUD Pare-chocs (Attached)** | `Perks_MainAttached` (22) | `UIPerks2` (`attached_to_car=true`) | `0xC58130` | **Couvert directement** : même classe, même méthode `Render`, passe par `0xC59293`. |
| **Icônes flottantes adverses** | `ai_perks` (26) | `UIPerks` | `0xC57E90` | Les IA n'ayant pas de type 10 (converti en Bolt/Barge au ramassage), elles affichent l'icône de leur parent. Si un 2e joueur humain est vu, `UIPerks::Render` appelle `GetPerkInfo` à `0xC57F89` : un hook secondaire y renvoie l'icône associée au `group_id`. |
| **Barre de progression** | Minimap / RaceLine | `UIRaceLine` | `0xC56350` | La copie inlinée ne gère que les couleurs des types 0 à 7. Les types $\ge 8$ sont transparents/neutres. **Aucun impact bloquant** sur le gameplay (simple repère visuel mineur). |

---

## 5. Réutilisation de la classe Barge (`C_PickupBarge`)

### 5.1 Anatomie de `C_PickupBarge`
La classe `C_PickupBarge` (`PickupBarge.cpp`, VTable `0xEE0D58`) implémente une onde de choc omnidirectionnelle :
- **Rayons de l'onde** : calculés selon une ellipse (demi-grand axe le long du vecteur avant `mMatrix.AZ`, demi-petit axe le long du vecteur latéral `mMatrix.AX`).
  - `mMajorRadius` (`[this + 0x14C]`)
  - `mMinorRadius` (`[this + 0x150]`)
- **Durée de vie** : `mTimer` (`[this + 0x154]`). À chaque frame dans `Update` (`0xBE8360`), `mTimer -= dt`. Quand `mTimer <= 0`, `Update` renvoie `false` et l'objet est détruit par `C_PickupsManager::Delete`.

### 5.2 Décomposition des sous-systèmes de la Barge

```mermaid
flowchart TD
    B[C_PickupBarge::Update 0xBE8360] --> V[Détection Véhicules<br/>IsInsideEllipse 0xBE6FB0]
    B --> P[Détection Projectiles<br/>ActivePickupList 0xBE8360]
    B --> D[Détection Décor<br/>CheckDynamicObjects 0xBE6970]
    B --> T[Minuteur d'expiration<br/>mTimer -= dt]

    V --> V1[Véhicule dans la zone ?]
    V1 -->|Oui| V2[RegisterHit 0xBAB870<br/>Impulsion physique + Dégâts]

    P --> P1[Projectile dans la zone ?]
    P1 -->|Oui| P2[KillPickup 0xBA6AC0<br/>Destruction du projectile adverse]

    D --> D1[3 objets physiques max<br/>Impulsion C_DynamicObjectApplyImpulseMsg]
```

### 5.3 Réutilisation pour un Power-Up d'onde personnalisé (ex : Onde EMP / Briseur de bouclier)

Pour créer un bonus basé sur la Barge sans modifier le binaire original de la Barge :
1. **Création via Type 10** :
   Dans l'aiguilleur `super_case` (entrée 10 de `CreatePickup`), si le bonus actif est de famille Barge, on déroute vers le constructeur de la Barge (`0xBE9230`) en allouant dans le pool Barge (`mpPickupPools->barge`).
2. **Enregistrement de l'instance** :
   Le pointeur alloué est immédiatement marqué dans `InstanceRegistry` avec `custom_id = CUSTOM_ID_EMPWAVE`.
3. **Surcharge comportementale non-invasive** :
   - **Rayon et Durée** : dès la fin du constructeur, écriture directe dans `[barge + 0x14C]` (`mMajorRadius`), `[barge + 0x150]` (`mMinorRadius`) et `[barge + 0x154]` (`mTimer`) selon les réglages du bonus.
   - **Effets sur les véhicules** : interception de `RegisterHit` (`0xBAB870`). Si l'appelant est enregistré comme `CUSTOM_ID_EMPWAVE`, on applique l'effet EMP (vidange du bouclier adverse, perturbation des commandes, ou dégâts spécifiques) au lieu de l'impulsion de recul standard.
   - **Effets visuels** : remplacement du pointeur SFX dans `PostDelayInitialise` (`0xBE5350`) pour instancier des particules recolorées (ex : dôme électrique ou onde bleue au lieu de la déflagration rouge).
   - **Décor** : bénéficie nativement du système de poussée de décor découvert à `0xBE6970`.

---

## 6. Architecture cible globale

### 6.1 Schéma synoptique

```mermaid
flowchart TD
    subgraph S1 [1. Ramassage & Réserve]
        A[Apparition Type 10 sur piste] --> B[Ramassage 0x47CC60]
        B -->|Joueur Humain| C[Attribution Type 10 dans mPickupStore]
        B -->|IA| D[Attribution Parent déguisé Bolt ou Barge]
        C --> E[Enregistrement dans ReserveRegistry<br/>vehIdx + groupId -> custom_id]
    end

    subgraph S2 [2. Affichage HUD]
        E --> F[UIPerks2::Render 0xC59293]
        F --> G{Hook HUD<br/>Type == 10 ?}
        G -->|Non| H[GetPerkInfo original 0xC554C0]
        G -->|Oui| I[Lecture groupId à eax+0x10<br/>Retourne UIPerkInfo Railgun ou EMP]
    end

    subgraph S3 [3. Déclenchement & Création]
        C --> J[StartPerk / CreatePickup 0xBAADB0]
        J --> K[Table 0xBAB5D8 Entrée 10<br/>Hook MultiAiguilleur]
        K -->|Si custom_id == Railgun| L[Alloue Pool Bolt 0xBACB80<br/>Constructeur Bolt 0xBEE5D0]
        K -->|Si custom_id == EMPWave| M[Alloue Pool Barge 0xBACBA0<br/>Constructeur Barge 0xBE9230]
        L --> N[InstanceRegistry::Register]
        M --> N
    end

    subgraph S4 [4. Exécution & Fin de vie]
        N --> O[Hooks Comportementaux unifiés<br/>GetDamageToApply / RegisterHit / Walls]
        O --> P[C_PickupsManager::Delete 0xBA9D00]
        P --> Q[Hook Delete universel<br/>Libération immédiate du slot registre]
        Q --> R[DynamicPool::Free original]
    end
```

### 6.2 Extensibilité pour de futurs bonus (3e, 4e...)

Cette architecture est totalement découplée :
- **Ajout d'un bonus supplémentaire** :
  1. Déclarer une nouvelle constante `CUSTOM_ID_MON_BONUS` dans l'énumération.
  2. Définir sa classe parente hôte (Bolt pour un projectile, Barge pour une zone, Mine pour un objet posé).
  3. Enregistrer ses réglages (rayon, vitesse, dégâts, icône) dans le fichier de configuration texte.
  4. Associer sa fonction d'action spécifique via la table de callbacks.
- **Zéro régression pour le Railgun** :
  Le Railgun devient simplement le client n°1 de cette infrastructure. Ses 17 points de patch sont intégrés de manière propre et modulaire.

---

## 7. Plan de validation et analyse des risques

### 7.1 Matrice des tests requis

| Réf. | Test à réaliser | Environnement | Condition de succès |
|---|---|---|---|
| **T-M1** | Deux bonus custom simultanés en réserve | Hors ligne (Solo) | Ramasser un Railgun puis une EMP Wave. Les slots 0 et 1 affichent chacun leur icône respective (blanc titane vs onde bleue). |
| **T-M2** | Inversion / cyclage des cases | Hors ligne (Solo) | Appuyer sur la touche de changement de slot. Les deux icônes permutent sans écrasement ni perte d'identité. |
| **T-M3** | Utilisation successive | Hors ligne (Solo) | Tirer le premier bonus (ex: Railgun), puis déclencher le second (ex: EMP Wave). Le premier crée un projectile traversant, le second déclenche l'onde. |
| **T-M4** | Nettoyage sur mort / respawn | Hors ligne (Solo) | Avoir deux bonus en réserve, détruire la voiture (crash/eau). Les réservoirs se vident proprement sans fuite mémoire dans le registre DLL. |
| **T-M5** | Cycle de vie de 100+ projectiles | Hors ligne (Solo) | Course longue avec réapparition accélérée. Vérifier au journal que `0xBA9D00` libère chaque slot à chaque impact/destruction (`active_count` reste stable et ne sature jamais). |
| **T-M6** | Écran partagé (2 joueurs locaux) | Hors ligne (Split-screen) | Le joueur 1 et le joueur 2 ramassent un bonus custom. Chacun voit son propre HUD et ses propres tirs fonctionner indépendamment. |
| **T-M7** | Interaction avec les mods originaux | Hors ligne (Carrière) | Shannon / Carver / mod Overbolt. Vérifier que les bonus d'origine ne sont pas altérés lorsque le bonus custom n'est pas actif. |
| **T-M8** | Synchronisation LAN | Réseau local (2 PC avec DLL) | Les tirs sont visibles sur les deux machines. Évaluer la cohérence de l'affichage et des impacts. |

---

## 8. Verdict et Recommandation

> [!IMPORTANT]
> **VERDICT : L'INFRASTRUCTURE EST SUFFISAMMENT COMPRISE POUR ÊTRE DÉVELOPPÉE.**
>
> 1. Les 3 inconnues motrices fondamentales sont désormais **résolues et confirmées au niveau binaire** (`Delete` `0xBA9D00`, `HUD` `0xC59293`, `Barge` `0xEE0D58` / `0xBE8360`).
> 2. L'ambiguïté de `mPickupGroupId` est levée : ce n'est pas un ID de type mais un compteur par véhicule, ce qui permet de concevoir une clé composite `(vehIdx, groupId)` 100 % fiable.
> 3. Le cycle de vie des objets est totalement balisé, éliminant les risques de saturation ou de pointeurs orphelins du prototype v7.
> 4. Aucune investigation théorique supplémentaire n'est requise avant d'entamer la structuration logicielle de la nouvelle DLL commune.
