/* custom_manager.h - Multi-Manager infrastructure header for Blur custom powerups.
   Common registry, reserve bindings, and utility functions shared by all powerup modules. */
#ifndef CUSTOM_MANAGER_H
#define CUSTOM_MANAGER_H

#include <windows.h>

/* ---- Constants ---- */
#define INSTANCE_REGISTRY_CAPACITY  128
#define RESERVE_REGISTRY_CAPACITY   64
#define APP                         0x11AA04C

/* ---- CustomPowerupId enum ---- */
typedef enum {
    CUSTOM_ID_NONE    = 0,
    CUSTOM_ID_RAILGUN = 1,
    CUSTOM_ID_MAX
} CustomPowerupId;

/* ---- CustomInstance struct ---- */
typedef struct CustomInstance {
    void            *p;           /* pointer to C_PickupBase object */
    unsigned int     uid;         /* mUniqueId of the game object (+0x14) */
    CustomPowerupId  custom_id;   /* which powerup family */
    int              firing_idx;  /* vehicle index that fired */
    unsigned char    sub_type;    /* Normal=0, Reversed=2 etc. */
    DWORD            spawn_tick;  /* GetTickCount at creation */
    volatile LONG    is_alive;    /* 1 = slot occupied, 0 = free */
    void            *custom_data; /* module-specific state (RailState*, etc.) */

    /* Callbacks set by the module */
    void (*OnDestroy)(struct CustomInstance *inst);
    void (*OnHitVehicle)(struct CustomInstance *inst, int target_idx);
    void (*OnHitWall)(struct CustomInstance *inst, const float *pos);
} CustomInstance;

/* ---- InstanceRegistry ---- */
typedef struct {
    CustomInstance instances[INSTANCE_REGISTRY_CAPACITY];
    volatile LONG  active_count;
} InstanceRegistry;

/* ---- ReserveSlotBinding ---- */
typedef struct {
    int             vehicle_idx;
    int             group_id;
    CustomPowerupId custom_id;
    int             in_use;
} ReserveSlotBinding;

/* ---- ReserveRegistry (array of bindings) ---- */
/* Stored statically in custom_manager.c */

/* ---- Public function prototypes ---- */

/* Core init */
void CM_Init(void);

/* InstanceRegistry */
void            InstanceRegistry_Init(void);
CustomInstance *InstanceRegistry_Register(void *p, unsigned uid, CustomPowerupId custom_id,
                                          int firing_idx, unsigned char sub_type);
CustomInstance *InstanceRegistry_FindByPtr(void *p);
CustomInstance *InstanceRegistry_FindByUid(unsigned uid);
void            InstanceRegistry_Release(CustomInstance *inst);

/* ReserveRegistry */
void            ReserveRegistry_Bind(int vehicle_idx, int group_id, CustomPowerupId custom_id);
CustomPowerupId ReserveRegistry_Find(int vehicle_idx, int group_id);
void            ReserveRegistry_Clear(int vehicle_idx);
CustomPowerupId ReserveRegistry_Consume(int vehicle_idx, int group_id);

/* Utility (mirror of railgun.c helpers) */
unsigned        CM_SafeReadUint(unsigned addr);
int             CM_IsHumanVehicle(int vehicle_idx);
const float    *CM_GetVehiclePosition(int i);
int             CM_GetPlayerIndex(void);

/* Hook install and rollback */
int  CM_Apply_DeleteHook(void);
void CM_Rollback_DeleteHook(void);

/* Synchronization between Game Thread and Audio Thread */
void CM_LockRegistry(void);
void CM_UnlockRegistry(void);

/* Shutdown */
void CM_Shutdown(void);

/* Registry accessor */
InstanceRegistry *CM_GetRegistry(void);

#endif /* CUSTOM_MANAGER_H */
