/* custom_manager.c - Multi-Manager infrastructure implementation for Blur custom powerups.
   Static registry, delete hook (0xBA9D00), and shared utilities. */
#include <windows.h>
#include <string.h>
#include <stdio.h>
#include "custom_manager.h"

/* ---- Static storage ---- */
static InstanceRegistry       g_registry;
static ReserveSlotBinding     g_reserve_bindings[RESERVE_REGISTRY_CAPACITY];
static CRITICAL_SECTION       g_cs_registry;
static int                    g_cs_initialized = 0;

/* Hook rollback storage */
static unsigned char          g_delete_saved_bytes[7];
static DWORD                  g_delete_orig_protect = 0;
static int                    g_delete_hook_applied = 0;

/* External log function (provided by blur_mods.c or the caller module).
   Declared weak so each module can define its own. */
extern void cm_log(const char *fmt, ...);

/* ---- Safe memory read ---- */
static unsigned rd(unsigned a)
{
    MEMORY_BASIC_INFORMATION m;
    if (!a || !VirtualQuery((void *)a, &m, sizeof m) ||
        m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
        return 0;
    return *(unsigned *)a;
}

/* ---- Synchronization ---- */

void CM_LockRegistry(void)
{
    if (g_cs_initialized) EnterCriticalSection(&g_cs_registry);
}

void CM_UnlockRegistry(void)
{
    if (g_cs_initialized) LeaveCriticalSection(&g_cs_registry);
}

/* ---- InstanceRegistry ---- */

void InstanceRegistry_Init(void)
{
    if (!g_cs_initialized) {
        InitializeCriticalSection(&g_cs_registry);
        g_cs_initialized = 1;
    }
    EnterCriticalSection(&g_cs_registry);
    memset(&g_registry, 0, sizeof g_registry);
    LeaveCriticalSection(&g_cs_registry);
}

CustomInstance *InstanceRegistry_Register(void *p, unsigned uid, CustomPowerupId custom_id,
                                          int firing_idx, unsigned char sub_type)
{
    unsigned base, i, slot;
    if (!p) return NULL;
    CM_LockRegistry();
    if (g_registry.active_count >= INSTANCE_REGISTRY_CAPACITY) {
        CM_UnlockRegistry();
        cm_log("InstanceRegistry: FULL (%d slots) – powerup becomes vanilla", INSTANCE_REGISTRY_CAPACITY);
        return NULL;
    }
    /* Hash by pointer for O(1) first probe */
    base = (((unsigned)p >> 4) ^ ((unsigned)p >> 10)) % INSTANCE_REGISTRY_CAPACITY;
    for (i = 0; i < INSTANCE_REGISTRY_CAPACITY; i++) {
        slot = (base + i) % INSTANCE_REGISTRY_CAPACITY;
        if (!g_registry.instances[slot].is_alive) {
            CustomInstance *inst = &g_registry.instances[slot];
            memset(inst, 0, sizeof *inst);
            inst->p          = p;
            inst->uid        = uid;
            inst->custom_id  = custom_id;
            inst->firing_idx = firing_idx;
            inst->sub_type   = sub_type;
            inst->spawn_tick = GetTickCount();
            inst->is_alive   = 1;
            InterlockedIncrement(&g_registry.active_count);
            CM_UnlockRegistry();
            return inst;
        }
    }
    CM_UnlockRegistry();
    cm_log("InstanceRegistry: hash table saturated (all 128 probes occupied)");
    return NULL;
}

CustomInstance *InstanceRegistry_FindByPtr(void *p)
{
    unsigned i;
    if (!p) return NULL;
    CM_LockRegistry();
    for (i = 0; i < INSTANCE_REGISTRY_CAPACITY; i++) {
        CustomInstance *inst = &g_registry.instances[i];
        if (inst->is_alive && inst->p == p) {
            CM_UnlockRegistry();
            return inst;
        }
    }
    CM_UnlockRegistry();
    return NULL;
}

CustomInstance *InstanceRegistry_FindByUid(unsigned uid)
{
    unsigned i;
    if (!uid) return NULL;
    CM_LockRegistry();
    for (i = 0; i < INSTANCE_REGISTRY_CAPACITY; i++) {
        CustomInstance *inst = &g_registry.instances[i];
        if (inst->is_alive && inst->uid == uid) {
            CM_UnlockRegistry();
            return inst;
        }
    }
    CM_UnlockRegistry();
    return NULL;
}

void InstanceRegistry_Release(CustomInstance *inst)
{
    void (*cb)(CustomInstance *) = NULL;
    if (!inst) return;
    CM_LockRegistry();
    if (!inst->is_alive) {
        CM_UnlockRegistry();
        return;  /* guard against double free */
    }
    cb = inst->OnDestroy;
    InterlockedExchange(&inst->is_alive, 0);
    inst->p         = NULL;
    inst->custom_id = CUSTOM_ID_NONE;
    InterlockedDecrement(&g_registry.active_count);
    /* Invoke callback inside the lock: ensures audio voice stopping and
       RailState freeing happen atomically before audio thread can re-examine inst. */
    if (cb) cb(inst);
    CM_UnlockRegistry();
}

/* ---- ReserveRegistry ---- */

void ReserveRegistry_Bind(int vehicle_idx, int group_id, CustomPowerupId custom_id)
{
    int i;
    /* Overwrite existing entry for same key */
    for (i = 0; i < RESERVE_REGISTRY_CAPACITY; i++) {
        ReserveSlotBinding *b = &g_reserve_bindings[i];
        if (b->in_use && b->vehicle_idx == vehicle_idx && b->group_id == group_id) {
            b->custom_id = custom_id;
            return;
        }
    }
    /* Find free slot */
    for (i = 0; i < RESERVE_REGISTRY_CAPACITY; i++) {
        ReserveSlotBinding *b = &g_reserve_bindings[i];
        if (!b->in_use) {
            b->vehicle_idx = vehicle_idx;
            b->group_id    = group_id;
            b->custom_id   = custom_id;
            b->in_use      = 1;
            return;
        }
    }
    cm_log("ReserveRegistry: FULL – binding (veh=%d, group=%d) dropped", vehicle_idx, group_id);
}

CustomPowerupId ReserveRegistry_Find(int vehicle_idx, int group_id)
{
    int i;
    for (i = 0; i < RESERVE_REGISTRY_CAPACITY; i++) {
        ReserveSlotBinding *b = &g_reserve_bindings[i];
        if (b->in_use && b->vehicle_idx == vehicle_idx && b->group_id == group_id)
            return b->custom_id;
    }
    return CUSTOM_ID_NONE;
}

void ReserveRegistry_Clear(int vehicle_idx)
{
    int i;
    for (i = 0; i < RESERVE_REGISTRY_CAPACITY; i++) {
        ReserveSlotBinding *b = &g_reserve_bindings[i];
        if (b->in_use && b->vehicle_idx == vehicle_idx)
            memset(b, 0, sizeof *b);
    }
}

CustomPowerupId ReserveRegistry_Consume(int vehicle_idx, int group_id)
{
    int i;
    for (i = 0; i < RESERVE_REGISTRY_CAPACITY; i++) {
        ReserveSlotBinding *b = &g_reserve_bindings[i];
        if (b->in_use && b->vehicle_idx == vehicle_idx && b->group_id == group_id) {
            CustomPowerupId id = b->custom_id;
            memset(b, 0, sizeof *b);
            return id;
        }
    }
    return CUSTOM_ID_NONE;
}

/* ---- Utility functions (mirrors of railgun.c helpers) ---- */

unsigned CM_SafeReadUint(unsigned addr) { return rd(addr); }

int CM_IsHumanVehicle(int vehicle_idx)
{
    unsigned r = rd(APP);
    if (r) r = rd(r + 0xC90);
    if (r) r = rd(r + 0x30);
    if (r) r = rd(r + 0xA10);
    return r && vehicle_idx == (int)(rd(r + 0x2EC) & 0xFF);
}

const float *CM_GetVehiclePosition(int i)
{
    unsigned r = rd(APP), o;
    if (r) r = rd(r + 0xC90);
    if (r) r = rd(r + 0x30);
    if (r) r = rd(r + 0xA10);
    if (!r || i < 0 || i >= (int)rd(r + 0x1A0) || i > 20) return NULL;
    o = rd(r + 0x68 + i * 0x10);
    return o && rd(o + 0x130 + 8) ? (const float *)(o + 0x130) : NULL;
}

int CM_GetPlayerIndex(void)
{
    unsigned r = rd(APP);
    if (r) r = rd(r + 0xC90);
    if (r) r = rd(r + 0x30);
    if (r) r = rd(r + 0xA10);
    return r ? (int)(rd(r + 0x2EC) & 0xFF) : -1;
}

/* ---- Universal delete hook at 0xBA9D00 ---- */
/*
   0xBA9D00: 8B 44 24 04   mov eax, [esp+4]   ; eax = pPickup
   0xBA9D04: 8B ...         mov edx, [eax+4]   ; edx = mClassType  (not patched)
   We patch 5 bytes (8B 44 24 04 8B) with JMP to delete_thunk.
   delete_thunk:
     - restores "mov eax,[esp+4]" semantics
     - calls delete_hook_logic(pPickup)
     - jumps to 0xBA9D05 (the byte AFTER our 5-byte patch, which is the second byte of
       "mov edx,[eax+4]" = 8B 50 04).
   NOTE: 0xBA9D04 starts "8B 50 04" which is mov edx,[eax+4]; the 5th patched byte is
   the first byte of that instruction. We jump to 0xBA9D05 to skip the first byte we
   overwrote with the 5th NOP.  Actually the 5-byte patch covers exactly bytes 0..4 of
   the function.  Byte 4 (at 0xBA9D04) is 0x8B (start of "mov edx,[eax+4]").
   So our thunk must:
     1. Execute  mov eax,[esp+4]      (the 4 bytes at 0xBA9D00 we replaced)
     2. Call our logic
     3. Jump to 0xBA9D05             (skip byte 0xBA9D04 which we replaced with our 5th patch byte)
   Wait: the 5 bytes at 0xBA9D00 are: 8B 44 24 04 8B
   We replace them with: E9 xx xx xx xx (JMP rel32).
   The jump target is delete_thunk.  After our logic we jump to 0xBA9D05 so the game
   continues from "50 04" which is part of "mov edx,[eax+4]" but eax is already set.
   Actually 0xBA9D04 is the start of "mov edx, [eax+4]" (8B 50 04), we only patched
   the first byte (8B) with the 5th byte of our JMP. So we must re-execute that byte
   too. We jump back to 0xBA9D04 (not 0xBA9D05) and let the original instruction run.
   But we patched 0xBA9D04 to 8B (same value – our JMP is E9 xx xx xx 8B? No.)
   The JMP opcode is E9 and takes 4 bytes of offset, so bytes 0-4 of the patch are:
     [0] = E9, [1-4] = rel32 offset
   The 5th byte we overwrote was the 8B at 0xBA9D04. But 8B is NOT the last byte of
   the JMP, it's the byte AT index 4 (0xBA9D04). The JMP rel32 is 5 bytes total and
   they span 0xBA9D00..0xBA9D04. So byte at 0xBA9D04 becomes part of the JMP encoding
   (specifically the highest byte of the little-endian offset). After we JMP, execution
   continues at delete_thunk. We must then re-run "mov edx,[eax+4]" before continuing.
   Simplest: jump to 0xBA9D04 after setting eax = pPickup in the thunk
   (the original 8B at 0xBA9D04 is now overwritten by the 5th byte of our E9 patch,
   which is the high byte of the relative offset – NOT 8B any more!).
   Correct approach: jump back to 0xBA9D05, as 0xBA9D05 = "50 04" is the 2nd+3rd byte
   of "mov edx,[eax+4]" = 8B 50 04. That would be a partial instruction.
   The safe and standard approach used in railgun.c-style trampolines:
     - Copy the 5 replaced bytes to the trampoline.
     - Execute them.
     - Jump to 0xBA9D05 (the instruction right after the 5 original bytes).
   The 5 original bytes are: 8B 44 24 04 8B
   Those decode as:
     8B 44 24 04 = mov eax, [esp+4]       (4 bytes, complete instruction)
     8B           = first byte of next instruction (incomplete)
   So we can only safely re-execute the first 4 bytes (mov eax,[esp+4]), then we
   need to handle the 5th byte differently.  We jump to 0xBA9D04 for the remaining
   "8B 50 04" instruction to run, BUT 0xBA9D04 is now the 5th byte of our JMP patch!
   RESOLUTION: Use a 5-byte static trampoline buffer that holds:
     8B 44 24 04       (mov eax, [esp+4])
     8B                (re-inserted 5th original byte – start of mov edx,[eax+4])
     50 04             (remaining bytes of mov edx,[eax+4] from 0xBA9D05)
     E9 xx xx xx xx   (JMP back to 0xBA9D07 to continue the function from cmp)
   This is the classic 5-byte hook with a trampoline. See CM_Apply_DeleteHook below.
*/

static void delete_hook_logic(void *pPickup)
{
    CustomInstance *inst = InstanceRegistry_FindByPtr(pPickup);
    if (inst) InstanceRegistry_Release(inst);
}

/* Trampoline: holds the displaced bytes (7 bytes) + jump back to 0xBA9D07 */
static unsigned char delete_trampoline[16];

/* Naked thunk: called from the patched JMP at 0xBA9D00
   Stack on entry (thiscall context, called as "call 0xBA9D00" from game):
     ECX = C_PickupsManager* (this, __thiscall)
     [ESP+4] = pPickup  (first explicit arg)
   We push ECX so that [ESP+8] becomes pPickup after. */
static __declspec(naked) void delete_thunk(void)
{
    __asm {
        push ecx
        mov  eax, dword ptr [esp + 8]   /* pPickup */
        push eax
        call delete_hook_logic
        add  esp, 4
        pop  ecx
        /* jump into the trampoline to execute displaced bytes and return to 0xBA9D07 */
        lea  edx, delete_trampoline
        jmp  edx
    }
}

int CM_Apply_DeleteHook(void)
{
    /* 7 full bytes covering exactly two complete instructions:
         0xBA9D00: 8B 44 24 04  mov eax, [esp+4]   (4 bytes)
         0xBA9D04: 8B 50 04     mov edx, [eax+4]   (3 bytes)
       Next instruction starts cleanly at 0xBA9D07: 83 FA 13 (cmp edx, 0x13). */
    static const unsigned char expected[7] = {0x8B, 0x44, 0x24, 0x04, 0x8B, 0x50, 0x04};
    unsigned char *site = (unsigned char *)0xBA9D00;
    unsigned char  patch[7];
    DWORD old, tmp;
    int   rel;

    /* Verify all 7 original bytes */
    if (!CM_SafeReadUint((unsigned)site) || memcmp(site, expected, 7) != 0) {
        cm_log("CM_Apply_DeleteHook: bytes at 0xBA9D00 not as expected (7 bytes mismatch) – hook ABORTED");
        return 0;
    }

    /* Save original 7 bytes for clean rollback */
    memcpy(g_delete_saved_bytes, site, 7);

    /* Build trampoline:
         delete_trampoline + 0: 8B 44 24 04   = mov eax, [esp+4]       (4 bytes)
         delete_trampoline + 4: 8B 50 04      = mov edx, [eax+4]        (3 bytes)
         delete_trampoline + 7: E9 xx xx xx xx = JMP back to 0xBA9D07   (5 bytes)
         delete_trampoline + 12: 90           = nop
    */
    delete_trampoline[0]  = 0x8B; delete_trampoline[1] = 0x44;
    delete_trampoline[2]  = 0x24; delete_trampoline[3] = 0x04; /* mov eax,[esp+4] */
    delete_trampoline[4]  = 0x8B; delete_trampoline[5] = 0x50;
    delete_trampoline[6]  = 0x04;                               /* mov edx,[eax+4] */
    delete_trampoline[7]  = 0xE9;                               /* JMP rel32 */
    rel = (int)(0xBA9D07 - ((unsigned)delete_trampoline + 7 + 5));
    memcpy(delete_trampoline + 8, &rel, 4);
    delete_trampoline[12] = 0x90;

    /* Make trampoline executable with verified return */
    if (!VirtualProtect(delete_trampoline, sizeof delete_trampoline, PAGE_EXECUTE_READWRITE, &old)) {
        cm_log("CM_Apply_DeleteHook: VirtualProtect failed on trampoline – hook ABORTED");
        return 0;
    }
    FlushInstructionCache(GetCurrentProcess(), delete_trampoline, sizeof delete_trampoline);

    /* Build 7-byte patch: 5-byte JMP rel32 + 2 NOPs */
    patch[0] = 0xE9;
    rel = (int)((unsigned char *)delete_thunk - (site + 5));
    memcpy(patch + 1, &rel, 4);
    patch[5] = 0x90;  /* NOP: fills leftover byte at 0xBA9D05 */
    patch[6] = 0x90;  /* NOP: fills leftover byte at 0xBA9D06 */

    /* Change protection with verified return */
    if (!VirtualProtect(site, 7, PAGE_EXECUTE_READWRITE, &g_delete_orig_protect)) {
        cm_log("CM_Apply_DeleteHook: VirtualProtect failed at 0xBA9D00 – hook ABORTED");
        return 0;
    }
    memcpy(site, patch, 7);
    VirtualProtect(site, 7, g_delete_orig_protect, &tmp);
    FlushInstructionCache(GetCurrentProcess(), site, 7);
    g_delete_hook_applied = 1;

    cm_log("CM_Apply_DeleteHook: cleanly installed at 0xBA9D00 (7 bytes: JMP+2NOP) -> delete_thunk, trampoline -> 0xBA9D07");
    return 1;
}

void CM_Rollback_DeleteHook(void)
{
    if (g_delete_hook_applied) {
        unsigned char *site = (unsigned char *)0xBA9D00;
        DWORD tmp;
        if (VirtualProtect(site, 7, PAGE_EXECUTE_READWRITE, &tmp)) {
            memcpy(site, g_delete_saved_bytes, 7);
            VirtualProtect(site, 7, g_delete_orig_protect, &tmp);
            FlushInstructionCache(GetCurrentProcess(), site, 7);
            cm_log("CM_Rollback_DeleteHook: 0xBA9D00 restored to original 7 bytes");
        }
        g_delete_hook_applied = 0;
    }
}

/* ---- CM_GetRegistry (for modules that need direct array access) ---- */
InstanceRegistry *CM_GetRegistry(void) { return &g_registry; }

/* ---- CM_Init ---- */
void CM_Init(void)
{
    memset(g_reserve_bindings, 0, sizeof g_reserve_bindings);
    InstanceRegistry_Init();
    /* Note: CM_Apply_DeleteHook is coordinated via blur_mods.c transaction */
}

/* ---- CM_Shutdown ---- */
void CM_Shutdown(void)
{
    CM_Rollback_DeleteHook();
    if (g_cs_initialized) {
        DeleteCriticalSection(&g_cs_registry);
        g_cs_initialized = 0;
    }
}
