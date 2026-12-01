/* railgun_module.h - Railgun powerup module header for the Multi-Manager architecture.
   Migrated from railgun.c v7. All Railgun-specific constants, state, and prototypes. */
#ifndef RAILGUN_MODULE_H
#define RAILGUN_MODULE_H

#include <windows.h>
#include "../../common/custom_manager.h"

/* ---- Game addresses (identical to railgun.c v7) ---- */
#define VT_BOLT             0xEE1578
#define VT_BOLT_REV         0xEE15D8
#define TRIGGER             0xBEC540
#define KILL_PICKUP         0xBA6AC0
#define WALL_CHECK          0xBE4D10
#define BOLT_CTOR           0xBEE5D0
#define BOLT_CASE           0xBAAF59
#define DMG_TO_APPLY_CONT   0xBA8CC9
#define GET_LOGIC_ACTOR     0xB915D0
#define SHOTS_AWARDED       0x4699F0
#define SPAWN_IGNORE        0xB5B4A1
#define GET_PICKUP_TYPE     0x4811A0
#define BASE_LEVEL_CONT     0xBA8D06
#define VLC_LEVEL_CONT      0x47417A
#define BOLT_PDI            0xBEE6C0
#define SHUFFLE_OK          0xB5B517
#define SHUFFLE_NO          0xB5B6C4
#define AUDIO_CONT          0x535776
#define AUDIO_SKIP          0x53579E

/* ---- Wall deduplication gap (ms) ---- */
#define WALL_GAP_MS         150

/* ---- RailState: per-instance flight state ---- */
typedef struct {
    int   pierced;    /* number of vehicles or walls pierced (drives the damage falloff) */
    int   walls;      /* walls crossed: wall_hit contacts more than WALL_GAP_MS apart (STAB-02) */
    DWORD last_wall;  /* GetTickCount of last wall pierce */
    int   rear;       /* 0 = forward shot, 1 = rear shot */
    char *bal;        /* Bolt Normal balancing pointer ([self+0x56C]) */
} RailState;

/* ---- Gameplay parameters (overridable via railgun.txt) ---- */
extern float rg_speed;
extern float rg_radius;
extern float rg_height;
extern float rg_fallrate;
extern float rg_base_damage;
extern float rg_falloff[3];
extern int   rg_crush;
extern float rg_spawn;
extern float rg_front_delay;
extern float rg_rear_delay;
extern float rg_rear_speed;
extern float rg_rear_offset;
extern float rg_volume;
extern float rg_duck_depth;
extern float rg_duck_hold;
extern float rg_duck_release;
extern float rg_impact_range;
extern float rg_loop_range;
extern float rg_fire_range;

/* ---- Module public prototypes ---- */
int  Railgun_Init(void);                                                 /* load settings + apply patches (returns 1 on success); starts no thread */
int  Railgun_Apply_Patches(void);                                        /* returns 1 if all applied, 0 if rolled back */
void Railgun_Rollback_Patches(void);
int  Railgun_StartThreads(void);                                         /* audio + reporter, resident until process exit; mask 1|2, logged */
void Railgun_SetDirAndLog(const char *dir, FILE *log, CustomInstance *registry_base);
void Railgun_SetLanOn(int v);
int  Railgun_GetLanOn(void);

/* Lifecycle callbacks (registered into CustomInstance) */
void Railgun_OnCreate(CustomInstance *inst, int rear);
void Railgun_OnHitVehicle(CustomInstance *inst, int target_idx);
void Railgun_OnHitWall(CustomInstance *inst, const float *pos);
void Railgun_OnDestroy(CustomInstance *inst);

#endif /* RAILGUN_MODULE_H */
