/* railgun_module.c - Railgun powerup module for the Multi-Manager architecture.
   Migrated from railgun.c v7/v8: its 19 patches + 2 (railgun-only actor init, optional mirror particles),
   plus the Delete hook in common/custom_manager.c. STAB-02: threads started last, explicit railgun-only only.
   Uses InstanceRegistry instead of rails[32]. */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <share.h>
#include <math.h>
#include <mmsystem.h>

#include "../../common/custom_manager.h"
#include "railgun_module.h"

/* ---- Gameplay parameters ---- */
float rg_speed        = 600.f;
float rg_radius       = 0.8f;
float rg_height       = 0.3f;
float rg_fallrate     = 2.f;
float rg_base_damage  = 50.f;
float rg_falloff[3]   = {1.5f, 1.0f, 0.5f};
int   rg_crush        = 9999;
float rg_spawn        = 0.35f;
float rg_front_delay  = 1.0f;
float rg_rear_delay   = 0.5f;
float rg_rear_speed   = 300.f;
float rg_rear_offset  = 4.5f;
float rg_volume       = 0.7f;
float rg_duck_depth   = 0.45f;
float rg_duck_hold    = 0.3f;
float rg_duck_release = 1.0f;
float rg_impact_range = 300.f;
float rg_loop_range   = 400.f;
float rg_fire_range   = 400.f;

/* ---- Static RailState pool (128 slots, never malloc'd) ---- */
static RailState rg_rail_states[128];
static int       rg_state_used[128];

/* ---- Module-local state ---- */
static int           next_is_rail = 0, next_shooter = -1;
static unsigned      pending_uid;
static int           armed[32];
static int           in_trigger = 0, in_trigger_rear = 0;
static int           test_mode = 0;
static int           rg_mirror_particles = 0;   /* railgun.txt "mirror_particles": 0 (default) = mirror as in the game */
static int           lan_on = 1;
static volatile LONG draws = 0;
static volatile LONG passes = 0, walls_cnt = 0, shields_cnt = 0, fired_cnt = 0;
static volatile DWORD duck_t0 = 0;
static volatile float duck_delay = 1.f;
static char          rg_dir[MAX_PATH];     /* folder of the dll */
static FILE         *rg_log = NULL;
static CustomInstance *g_registry_ref = NULL;

/* cm_log implementation used by custom_manager.c (linked together) */
void cm_log(const char *fmt, ...)
{
    va_list a;
    if (!rg_log) return;
    va_start(a, fmt); vfprintf(rg_log, fmt, a); va_end(a);
    fputc('\n', rg_log); fflush(rg_log);
}

static void say(const char *fmt, ...)
{
    va_list a;
    if (!rg_log) return;
    va_start(a, fmt); vfprintf(rg_log, fmt, a); va_end(a);
    fputc('\n', rg_log); fflush(rg_log);
}

/* ---- Audio ---- */
enum { S_FIRE, S_FIRE_REAR, S_HIT_CAR, S_HIT_WALL, S_LOOP, S_LOOP_REAR, NSND };
static const char *snd_file[NSND] = {
    "railgun_fire.wav", "railgun_fire_rear.wav", "railgun_hit_car.wav",
    "railgun_hit_wall.wav", "railgun_loop.wav", "railgun_loop_rear.wav"
};
static char *snd_data[NSND];
static DWORD  snd_len[NSND];

#define NVOICE 16
#define BLOCK  1024
#define NBUF   4
typedef struct { int snd, on, loop, rail, stop; DWORD pos, t; float l, r, cl, cr; } Voice;
static Voice          vc[NVOICE];
static HWAVEOUT       mix_out;
static volatile LONG  q_head = 0, q_tail = 0;
static int   q_snd[32];
static float q_at[32][3];

static void play_at(int snd, const float *at)
{
    LONG h = q_head;
    if (!at || h - q_tail >= 32) return;
    q_snd[h & 31] = snd;
    memcpy(q_at[h & 31], at, sizeof q_at[0]);
    q_head = h + 1;
}

static float hear(const float *at, float range, float *pan)
{
    int pi = CM_GetPlayerIndex();
    const float *me = CM_GetVehiclePosition(pi), *side;
    float d[3], dist;
    *pan = 0.f;
    if (!me || !at) return 0.f;
    side = me - (0x130 - 0xCC) / 4;
    d[0] = at[0] - me[0]; d[1] = at[1] - me[1]; d[2] = at[2] - me[2];
    dist = sqrtf(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]);
    if (!(dist < range)) return 0.f;
    if (dist > 1.f) *pan = (d[0]*side[0] + d[1]*side[1] + d[2]*side[2]) / dist;
    return rg_volume * powf(1.f - dist / range, 0.6f);
}

static void gain(int v, float vol, float pan)
{
    if (v < 0) return;
    vc[v].l = vol * (pan > 0.f ? 1.f - 0.7f * pan : 1.f);
    vc[v].r = vol * (pan < 0.f ? 1.f + 0.7f * pan : 1.f);
}

static int start_voice(int snd, float vol, float pan, int rail)
{
    int v, best = -1;
    if (!snd_data[snd]) return -1;
    for (v = 0; v < NVOICE; v++) {
        if (vc[v].on && vc[v].rail >= 0) continue;
        if (!vc[v].on) { best = v; break; }
        if (best < 0 || vc[v].t < vc[best].t) best = v;
    }
    if (best < 0) return -1;
    v = best;
    vc[v].snd = snd; vc[v].pos = 0; vc[v].loop = rail >= 0; vc[v].rail = rail;
    vc[v].t = GetTickCount(); vc[v].stop = 0; vc[v].cl = vc[v].cr = 0.f;
    gain(v, vol, pan);
    vc[v].on = 1;
    return v;
}

static float duck_gain(void)
{
    float t, d = duck_delay;
    if (!duck_t0) return 1.f;
    t = (GetTickCount() - duck_t0) / 1000.f;
    if (t < d) return 1.f - rg_duck_depth * t / d;
    if (t < d + rg_duck_hold) return 1.f - rg_duck_depth;
    if (t < d + rg_duck_hold + rg_duck_release) return 1.f - rg_duck_depth * (1.f - (t - d - rg_duck_hold) / rg_duck_release);
    return 1.f;
}

static void mix(short *dst)
{
    static float acc[BLOCK * 2];
    float g = duck_gain(), comp = 1.f / (g < 0.001f ? 0.001f : g);
    int v, f;
    memset(acc, 0, sizeof acc);
    for (v = 0; v < NVOICE; v++) {
        const short *src;
        DWORD frames;
        if (!vc[v].on) continue;
        src    = (const short *)snd_data[vc[v].snd];
        frames = snd_len[vc[v].snd] / 4;
        {
            float tl = vc[v].stop ? 0.f : vc[v].l, tr = vc[v].stop ? 0.f : vc[v].r;
            float dl = (tl - vc[v].cl) / BLOCK, dr = (tr - vc[v].cr) / BLOCK;
            float gl = vc[v].cl, gr = vc[v].cr;
            for (f = 0; f < BLOCK; f++) {
                if (vc[v].pos >= frames) {
                    if (!vc[v].loop) { vc[v].on = 0; break; }
                    vc[v].pos = 0;
                }
                gl += dl; gr += dr;
                acc[2*f]   += src[2*vc[v].pos]   * gl;
                acc[2*f+1] += src[2*vc[v].pos+1] * gr;
                vc[v].pos++;
            }
            vc[v].cl = tl; vc[v].cr = tr;
            if (vc[v].stop) vc[v].on = 0;
        }
    }
    for (f = 0; f < BLOCK * 2; f++) {
        float x = acc[f] * comp, a = x < 0.f ? -x : x;
        if (a > 26214.f) x = (x < 0.f ? -1.f : 1.f) * (26214.f + 6553.f * tanhf((a - 26214.f) / 6553.f));
        dst[f] = (short)x;
    }
    {
        static float last = 1.f;
        if (g != last && (g == 1.f || last - g > 0.01f || g - last > 0.01f)) {
            waveOutSetVolume(mix_out, ((DWORD)(g * 0xFFFF) << 16) | (DWORD)(g * 0xFFFF));
            last = g;
        }
    }
}

static void load_sounds(void)
{
    int i;
    for (i = 0; i < NSND; i++) {
        char path[MAX_PATH], *b = NULL, *c;
        long n = 0;
        FILE *f;
        sprintf_s(path, sizeof path, "%s%s", rg_dir, snd_file[i]);
        if (!fopen_s(&f, path, "rb")) {
            fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
            b = (char *)malloc(n);
            if (b && fread(b, 1, n, f) != (size_t)n) n = 0;
            fclose(f);
        }
        for (c = b ? b + 12 : NULL; c && c + 8 <= b + n; c += 8 + *(DWORD *)(c + 4)) {
            if (!memcmp(c, "fmt ", 4) && (*(WORD *)(c + 10) != 2 || *(DWORD *)(c + 12) != 44100 || *(WORD *)(c + 22) != 16))
                break;
            if (!memcmp(c, "data", 4)) { snd_data[i] = c + 8; snd_len[i] = *(DWORD *)(c + 4); break; }
        }
        say(snd_data[i] ? "sound %s: %.1f s" : "sound %s: missing or not 44.1 kHz 16-bit stereo",
            snd_file[i], snd_len[i] / 176400.0);
    }
}

/* Per-instance voice index for loops – stored by registry slot index */
static int rg_loop_voice[INSTANCE_REGISTRY_CAPACITY];
static int rg_loop_init = 0;

/* Thread lifecycle (STAB-02 / B1): permanent residence.
   The dll is pinned by blur_mods.c once every patch is in place, then the two threads are started. They run
   until the process ends (Windows terminates them at exit); there is no stop signal, no per-thread dll
   reference and no FreeLibraryAndExitThread: nothing waits for an event that can never come. */
static volatile LONG g_audio_running = 0;   /* 1 while the sound output is open (diagnostic only) */

static void loops(void)
{
    unsigned i;
    if (!rg_loop_init) {
        for (i = 0; i < INSTANCE_REGISTRY_CAPACITY; i++) rg_loop_voice[i] = -1;
        rg_loop_init = 1;
    }

    /* Lock registry so no instance, pPickup, or RailState can be freed/recycled
       while the audio thread reads their state. */
    CM_LockRegistry();

    for (i = 0; i < INSTANCE_REGISTRY_CAPACITY; i++) {
        CustomInstance *inst = &CM_GetRegistry()->instances[i];
        char *p;
        int alive = 0;
        RailState *rs;
        float pan = 0.f, vol = 0.f;
        int rear = 0;

        if (!inst->is_alive || inst->custom_id != CUSTOM_ID_RAILGUN) {
            if (rg_loop_voice[i] >= 0) {
                vc[rg_loop_voice[i]].stop = 1;
                vc[rg_loop_voice[i]].rail = -1;
                rg_loop_voice[i] = -1;
            }
            continue;
        }

        p  = (char *)inst->p;
        rs = (RailState *)inst->custom_data;
        if (!p || !rs) continue;

        rear = rs->rear;
        alive = (CM_SafeReadUint((unsigned)p + 0x28) & 0xFF) &&
                !(CM_SafeReadUint((unsigned)p + 0x24) & 0xFF) &&
                CM_SafeReadUint((unsigned)p + 0x80 + 8);
        vol = alive ? hear((const float *)(p + 0x80), rg_loop_range, &pan) : 0.f;

        if (alive && rg_loop_voice[i] < 0)
            rg_loop_voice[i] = start_voice(rear ? S_LOOP_REAR : S_LOOP, vol, pan, (int)i);
        else if (alive)
            gain(rg_loop_voice[i], vol, pan);
        else if (rg_loop_voice[i] >= 0) {
            vc[rg_loop_voice[i]].stop = 1;
            vc[rg_loop_voice[i]].rail = -1;
            rg_loop_voice[i] = -1;
        }
    }

    CM_UnlockRegistry();
}

static DWORD WINAPI audio_thread(LPVOID unused)
{
    static short buf[NBUF][BLOCK * 2];
    static WAVEHDR hdr[NBUF];
    WAVEFORMATEX fmt = {WAVE_FORMAT_PCM, 2, 44100, 44100 * 4, 4, 16, 0};
    HWAVEOUT out;
    HANDLE ev = CreateEventA(NULL, FALSE, FALSE, NULL);
    int b;
    (void)unused;

    load_sounds();
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    if (!ev || waveOutOpen(&out, WAVE_MAPPER, &fmt, (DWORD_PTR)ev, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR || !(mix_out = out)) {
        /* this thread only: it ends here, the game and the patches go on without railgun sounds */
        say("DEGRADED: no sound output (event or waveOutOpen failed), railgun sounds disabled");
        if (ev) CloseHandle(ev);
        return 0;
    }

    for (b = 0; b < NBUF; b++) {
        hdr[b].lpData = (char *)buf[b];
        hdr[b].dwBufferLength = sizeof buf[b];
        waveOutPrepareHeader(out, &hdr[b], sizeof hdr[b]);
        hdr[b].dwFlags |= WHDR_DONE;
    }

    g_audio_running = 1;

    /* Runs until the process ends. ev and the waveOut handle stay open for the whole process: Windows
       reclaims them at exit, nothing closes them while this thread uses them. */
    for (;;) {
        WaitForSingleObject(ev, 20);   /* a buffer came back, or 20 ms */

        for (b = 0; b < NBUF; b++) {
            if (!(hdr[b].dwFlags & WHDR_DONE)) continue;
            while (q_tail != q_head) {
                int k = q_snd[q_tail & 31];
                float pan2, range = (k == S_HIT_CAR || k == S_HIT_WALL) ? rg_impact_range : rg_fire_range;
                float vol2 = hear(q_at[q_tail & 31], range, &pan2);
                if (vol2 > 0.f) {
                    CM_LockRegistry();
                    start_voice(k, vol2, pan2, -1);
                    CM_UnlockRegistry();
                }
                q_tail++;
            }
            loops();

            CM_LockRegistry();
            mix(buf[b]);
            CM_UnlockRegistry();

            hdr[b].dwFlags &= ~WHDR_DONE;
            waveOutWrite(out, &hdr[b], sizeof hdr[b]);
        }
    }
}

/* ---- Own effects (rail_level) ---- */
typedef char *(__fastcall *TypeFn)(void *db, void *edx, int type);

static char *rail_level(int rear)
{
    static char *level[2];
    static int tried;
    if (!tried) {
        char *t = ((TypeFn)GET_PICKUP_TYPE)((void *)0x1133220, NULL, 10);
        int i;
        tried = 1;
        for (i = 0; i < 2 && t; i++) {
            char *h = t + 0x34 + 8 * i;
            unsigned table = *(unsigned *)h;
            if (table && *(unsigned short *)table == *(unsigned short *)(h + 4) && *(unsigned *)(table + 8))
                level[i] = (char *)(*(unsigned *)(table + 8) + *(unsigned short *)(h + 6));
        }
        if (!level[1]) level[1] = level[0];
        say(level[0] ? "railgun effects: own levels found" : "railgun effects: no own level (Bolt effects)");
    }
    return level[rear != 0];
}

static char *__cdecl level_for(void *self)
{
    CustomInstance *inst = InstanceRegistry_FindByPtr(self);
    RailState *rs = inst ? (RailState *)inst->custom_data : NULL;
    return rs ? rail_level(rs->rear) : NULL;
}

static char *__cdecl level_for_hit(int type)
{
    return in_trigger && type == 3 ? rail_level(in_trigger_rear) : NULL;
}

static __declspec(naked) void base_level_thunk(void)
{
    __asm {
        push ecx
        push ecx
        call level_for
        add  esp, 4
        pop  ecx
        test eax, eax
        jz   orig
        ret  4
    orig:
        push esi
        mov  esi, ecx
        mov  eax, [esi + 8]
        push BASE_LEVEL_CONT
        ret
    }
}

static __declspec(naked) void vlc_level_thunk(void)
{
    __asm {
        push ecx
        push dword ptr [esp + 8]
        call level_for_hit
        add  esp, 4
        pop  ecx
        test eax, eax
        jz   orig
        ret  8
    orig:
        mov  eax, [esp + 4]
        push eax
        mov  ecx, 0x1133220
        push VLC_LEVEL_CONT
        ret
    }
}

/* ---- Helpers ---- */
static int __cdecl is_rail(void *p) { return InstanceRegistry_FindByPtr(p) != NULL; }
static int __cdecl is_human_local(int v) { return CM_IsHumanVehicle(v); }

/* ---- RailState pool allocation ---- */
static RailState *alloc_rail_state(void)
{
    int i;
    for (i = 0; i < 128; i++) {
        if (!rg_state_used[i]) {
            rg_state_used[i] = 1;
            memset(&rg_rail_states[i], 0, sizeof rg_rail_states[i]);
            return &rg_rail_states[i];
        }
    }
    return NULL;
}

static void free_rail_state(RailState *rs)
{
    int i;
    if (!rs) return;
    for (i = 0; i < 128; i++) {
        if (&rg_rail_states[i] == rs) { rg_state_used[i] = 0; return; }
    }
}

/* ---- Lifecycle callbacks ---- */
void Railgun_OnDestroy(CustomInstance *inst)
{
    int i;
    RailState *rs = inst ? (RailState *)inst->custom_data : NULL;
    CustomInstance *base = g_registry_ref ? g_registry_ref : CM_GetRegistry()->instances;
    /* Stop loop voice if any */
    for (i = 0; i < INSTANCE_REGISTRY_CAPACITY; i++) {
        if (rg_loop_voice[i] >= 0 && &base[i] == inst) {
            vc[rg_loop_voice[i]].stop = 1;
            vc[rg_loop_voice[i]].rail = -1;
            rg_loop_voice[i] = -1;
            break;
        }
    }
    if (rs) {
        say("railgun destroyed: %d pierced (%d vehicle(s), %d wall(s))", rs->pierced, rs->pierced - rs->walls, rs->walls);
        free_rail_state(rs);
    }
    if (inst) inst->custom_data = NULL;
}

void Railgun_OnHitVehicle(CustomInstance *inst, int target_idx)
{
    (void)inst; (void)target_idx; /* handled inline in trigger_hook */
}

void Railgun_OnHitWall(CustomInstance *inst, const float *pos)
{
    (void)inst; (void)pos; /* handled inline in wall_hit */
}

void Railgun_OnCreate(CustomInstance *inst, int rear)
{
    (void)inst; (void)rear; /* post-ctor setup done inline */
}

/* ---- Creation / super_setup ---- */
static void overrides(char *self, RailState *rs)
{
    char *lvl;
    *(float *)(self + 0x150) = rg_radius;
    *(float *)(self + 0x154) = rg_height;
    *(float *)(self + 0x158) = rg_speed;
    *(float *)(self + 0x15C) = rg_fallrate;
    *(float *)(self + 0xB0)  = 1e9f;
    *(char **)(self + 0x56C) = rs->bal;
    lvl = rail_level(rs->rear);
    if (lvl && *(unsigned *)(lvl + 0x1C))
        *(unsigned *)(self + 0x570) = *(unsigned *)(lvl + 0x1C);
    if (rs->rear) *(float *)(self + 0x158) = rg_rear_speed;
}

static void __cdecl before_ctor(char *self)
{
    CustomInstance *inst = InstanceRegistry_FindByPtr(self);
    if (inst) InstanceRegistry_Release(inst);
}

static void __cdecl after_ctor(char *self)
{
    CustomInstance *inst;
    RailState *rs;
    int rear;
    if (!next_is_rail) return;
    rear         = next_is_rail == 2;
    next_is_rail = 0;

    rs = alloc_rail_state();
    if (!rs) { say("railgun: RailState pool full – this shot is a plain Bolt"); return; }
    rs->rear     = rear;
    rs->pierced  = 0;
    rs->last_wall = 0;
    rs->bal      = (char *)CM_SafeReadUint((unsigned)self + 0x56C);

    inst = InstanceRegistry_Register(self, CM_SafeReadUint((unsigned)self + 0x14),
                                     CUSTOM_ID_RAILGUN, next_shooter, (unsigned char)(rear ? 2 : 0));
    if (!inst) {
        say("railgun: InstanceRegistry full – this shot is a plain Bolt");
        free_rail_state(rs);
        return;
    }
    inst->custom_data  = rs;
    inst->OnDestroy    = Railgun_OnDestroy;
    inst->OnHitVehicle = Railgun_OnHitVehicle;
    inst->OnHitWall    = Railgun_OnHitWall;

    overrides(self, rs);
    InterlockedIncrement(&fired_cnt);

    if (CM_IsHumanVehicle(next_shooter)) {
        play_at(rear ? S_FIRE_REAR : S_FIRE, CM_GetVehiclePosition(next_shooter));
        duck_delay = rear ? rg_rear_delay : rg_front_delay;
        duck_t0 = GetTickCount();
    }
}

static void __cdecl super_setup(char *info)
{
    int rear         = *(int *)(info + 4) == 2;
    next_is_rail     = rear ? 2 : 1;
    if (rear) *(int *)(info + 4) = 0;
    next_shooter     = *(int *)(info + 8);
    pending_uid      = *(unsigned *)(info + 0x14);
    *(float *)(info + 0x10) = rear ? rg_rear_delay : rg_front_delay;
}

static void __cdecl bolt_setup(char *info)
{
    int f = *(int *)(info + 8);
    if (f >= 0 && f < 32 && armed[f] && !CM_IsHumanVehicle(f)) { armed[f] = 0; super_setup(info); }
}

static __declspec(naked) void bolt_case(void)
{
    __asm {
        push ecx
        push edx
        push esi
        call bolt_setup
        add  esp, 4
        pop  edx
        pop  ecx
        mov  eax, BOLT_CASE
        jmp  eax
    }
}

/* pdi_hook: PostDelayInitialise – turn rear railgun around */
typedef void (__fastcall *PdiFn)(void *self, void *edx, const float *m, void *sfx);

static void __fastcall pdi_hook(char *self, void *edx, const float *m, void *sfx)
{
    CustomInstance *inst = InstanceRegistry_FindByPtr(self);
    RailState *rs = inst ? (RailState *)inst->custom_data : NULL;
    float c[12];
    int i;
    (void)edx;
    if (rs && rs->rear && m) {
        memcpy(c, m, sizeof c);
        for (i = 0; i < 3; i++) { c[9+i] -= rg_rear_offset * c[6+i]; c[i] = -c[i]; c[6+i] = -c[6+i]; }
        m = c;
    }
    ((PdiFn)BOLT_PDI)(self, NULL, m, sfx);
}

static __declspec(naked) void super_case(void)
{
    __asm {
        push ecx
        push edx
        push esi
        call super_setup
        add  esp, 4
        pop  edx
        pop  ecx
        mov  eax, BOLT_CASE
        jmp  eax
    }
}

static __declspec(naked) void ctor_wrap(void)
{
    __asm {
        push ecx
        push ecx
        call before_ctor
        add  esp, 4
        pop  ecx
        push ecx
        push dword ptr [esp + 0x1C]
        push dword ptr [esp + 0x1C]
        push dword ptr [esp + 0x1C]
        push dword ptr [esp + 0x1C]
        push dword ptr [esp + 0x1C]
        push dword ptr [esp + 0x1C]
        mov  eax, BOLT_CTOR
        call eax
        pop  ecx
        push eax
        push ecx
        call after_ctor
        add  esp, 4
        pop  eax
        ret  0x18
    }
}

/* ---- Vehicle hit ---- */
typedef void (__fastcall *TriggerFn)(void *self, void *edx, int idx);
typedef char *(__fastcall *ActorFn)(void *layer, void *edx, int idx);

static void __fastcall trigger_hook(char *self, void *edx, int idx)
{
    CustomInstance *inst = InstanceRegistry_FindByPtr(self);
    RailState *rs = inst ? (RailState *)inst->custom_data : NULL;
    char *bal;
    int old;
    (void)edx;
    if (!inst || !rs) { ((TriggerFn)TRIGGER)(self, NULL, idx); return; }
    bal = rs->bal;
    old = bal ? *(int *)(bal + 0x1C) : 0;
    if (bal) *(int *)(bal + 0x1C) = (int)(rg_base_damage * rg_falloff[rs->pierced < 2 ? rs->pierced : 2] + 0.5f);
    *(unsigned char *)(self + 0xF0) = 0xFE;
    in_trigger      = 1;
    in_trigger_rear = rs->rear;
    ((TriggerFn)TRIGGER)(self, NULL, idx);
    in_trigger = 0;
    if (bal) *(int *)(bal + 0x1C) = old;
    if (*(unsigned char *)(self + 0xF0) != 0xFE) {
        unsigned layer = CM_SafeReadUint(APP);
        char *actor;
        if (layer) layer = CM_SafeReadUint(layer + 0xC90);
        actor = layer ? ((ActorFn)GET_LOGIC_ACTOR)((void *)CM_SafeReadUint(layer + 0x50), NULL, idx) : NULL;
        if (actor && *(float *)(actor + 0xBC) > 0.f) {
            *(float *)(actor + 0xC0) = 0.f;
            InterlockedIncrement(&shields_cnt);
        }
        rs->pierced++;
        InterlockedIncrement(&passes);
        play_at(S_HIT_CAR, CM_GetVehiclePosition(idx));
    }
}

static __declspec(naked) void kill_thunk(void)
{
    __asm {
        push ecx
        push ecx
        call is_rail
        add  esp, 4
        pop  ecx
        test eax, eax
        jnz  skip
        mov  eax, KILL_PICKUP
        jmp  eax
    skip:
        ret  8
    }
}

/* ---- Walls ---- */
static int __cdecl wall_hit(void *self, const char *result)
{
    CustomInstance *inst = InstanceRegistry_FindByPtr(self);
    RailState *rs = inst ? (RailState *)inst->custom_data : NULL;
    DWORD now;
    if (!inst || !rs) return 0;
    now = GetTickCount();
    if (now - rs->last_wall > WALL_GAP_MS) {
        rs->pierced++;
        rs->walls++;
        InterlockedIncrement(&walls_cnt);
        play_at(S_HIT_WALL, result ? (const float *)(result + 0x10) : NULL);
    }
    rs->last_wall = now;
    return 1;
}

static __declspec(naked) void wall_thunk(void)
{
    __asm {
        push ecx
        push dword ptr [esp + 8]
        push ecx
        call wall_hit
        add  esp, 8
        pop  ecx
        test eax, eax
        jnz  nowall
        mov  eax, WALL_CHECK
        jmp  eax
    nowall:
        xor  eax, eax
        ret  4
    }
}

/* ---- Other pickups (crush) ---- */
static __declspec(naked) void dmg_thunk(void)
{
    __asm {
        push ecx
        push ecx
        call is_rail
        add  esp, 4
        pop  ecx
        test eax, eax
        jz   normal
        mov  eax, rg_crush
        ret
    normal:
        mov  eax, [ecx + 8]
        push eax
        mov  ecx, 0x1133220
        mov  eax, DMG_TO_APPLY_CONT
        jmp  eax
    }
}

/* ---- Spawn ---- */
static int __cdecl spawn_roll(void) { return lan_on >= 2 || (lan_on && rand() < (int)(rg_spawn * RAND_MAX)); }

static __declspec(naked) void spawn_thunk(void)
{
    __asm {
        cmp  ebp, 0xA
        jne  other
        push eax
        push ecx
        push edx
        call spawn_roll
        test eax, eax
        pop  edx
        pop  ecx
        pop  eax
        jnz  keep
        mov  dword ptr [esp], SPAWN_IGNORE
    keep:
        ret
    other:
        cmp  lan_on, 3
        jne  keep
        mov  dword ptr [esp], SPAWN_IGNORE
        ret
    }
}

static __declspec(naked) void shuffle_thunk(void)
{
    __asm {
        cmp  ebp, 0xA
        jne  normal
        cmp  lan_on, 3
        je   any_pos
        test byte ptr [edi + 0x108], 8
        jz   refuse
    any_pos:
        lock inc draws
        mov  dword ptr [esp], SHUFFLE_OK
        ret
    refuse:
        mov  dword ptr [esp], SHUFFLE_NO
        ret
    normal:
        mov  eax, 1
        ret
    }
}

static __declspec(naked) void next_ecx_thunk(void)
{
    __asm {
        mov  ecx, [esi + 0x1C4]
        pushfd
        cmp  lan_on, 3
        jne  keep
        mov  ecx, 0xA
    keep:
        popfd
        ret
    }
}

static __declspec(naked) void next_eax_thunk(void)
{
    __asm {
        mov  eax, [esi + 0x1C4]
        pushfd
        cmp  lan_on, 3
        jne  keep
        mov  eax, 0xA
    keep:
        popfd
        ret
    }
}

/* 1 if [p, p+len) lies in one committed, readable region */
static int readable(const void *p, unsigned len)
{
    MEMORY_BASIC_INFORMATION m;
    if (!p || !VirtualQuery(p, &m, sizeof m) || m.State != MEM_COMMIT ||
        (m.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
        return 0;
    return (const char *)p + len <= (const char *)m.BaseAddress + m.RegionSize;
}

/* ---- Track pickup setup (railgun-only, host's explicit request only) ---- */
static void __cdecl setup_pickup_actor(void *actor)
{
    unsigned char *a = (unsigned char *)actor;
    unsigned char *ls, *prob_data = NULL;
    int i, count = 0;

    /* STAB-02: railgun-only exists ONLY on the host's explicit request (Lua -> railgun_only -> lan_on 3).
       No more auto-detection from "8 vanilla probabilities at zero": a race set up without power-ups must
       stay without power-ups. Nothing is written into LevelState any more (mPickupsEnabled is the game's,
       the v8 Lua keeps the Bolt on behind the scenes so the game enables the positions itself). */
    if (!a || lan_on != 3) return;
    ls = (unsigned char *)CM_SafeReadUint((unsigned)(a + 0x1B0)); /* mpLevelState */
    if (ls) {
        count = (int)CM_SafeReadUint((unsigned)(ls + 0xD0));
        prob_data = (unsigned char *)CM_SafeReadUint((unsigned)(ls + 0xC8));
        /* the whole table must be committed, readable memory, else it is not read at all */
        if (count < 8 || count > 64 || !readable(prob_data, count * 8))
            prob_data = NULL;
    }

    /* Inconsistent state guard: railgun-only was asked (lan_on 3) but this race draws vanilla power-ups other
       than the Bolt. Either lan_on is stale (a later race that did not go through the custom-race Lua, e.g.
       career) or the setup is not ours: stop forcing, never add. The v8 Lua keeps only the Bolt on, and the
       Bolt is type 3, so "any vanilla type but 3 above zero" is the signal. */
    if (prob_data) {
        for (i = 0; i < count; i++) {
            int type = *(int *)(prob_data + i * 8);
            float prob = *(float *)(prob_data + i * 8 + 4);
            if (type >= 0 && type <= 7 && type != 3 && prob > 0.0f) {
                lan_on = 1;
                say("setup_pickup_actor: vanilla power-up %d in this race, railgun-only dropped (lan_on 3 -> 1)", type);
                return;
            }
        }
    }
    /* Host asked for railgun-only: this position shows a railgun now and next (same as GenerateNextPickupType). */
    *(int *)(a + 0x1C0) = 0xA; /* mPickupType = 10 (Railgun) */
    *(int *)(a + 0x1C4) = 0xA; /* mNextPickupType = 10 (Railgun) */
}

static __declspec(naked) void init_actor_thunk(void)
{
    __asm {
        mov  eax, [esi + 0x1B0]
        pushad
        push esi
        call setup_pickup_actor
        add  esp, 4
        popad
        mov  ecx, [esi + 0x1C0]
        ret
    }
}

/* ---- Audio message filter ---- */
static int __cdecl rail_msg(const unsigned *msg)
{
    unsigned i;
    if (!msg || !CM_SafeReadUint((unsigned)msg) || !CM_SafeReadUint((unsigned)(msg + 12))) return 0;
    for (i = 1; i <= 12; i++) {
        unsigned u = msg[i];
        if (!u || u == 0xFFFFFFFF) continue;
        if (u == pending_uid) return 1;
        if (InstanceRegistry_FindByUid(u)) return 1;
    }
    return 0;
}

static __declspec(naked) void audio_msg_thunk(void)
{
    __asm {
        cmp  dword ptr [esp + 4], 9
        jne  orig
        push ecx
        push dword ptr [esp + 0x14]
        call rail_msg
        add  esp, 4
        pop  ecx
        test eax, eax
        jz   orig
        ret  0x10
    orig:
        mov  eax, [ecx]
        test eax, eax
        jz   skip
        push AUDIO_CONT
        ret
    skip:
        push AUDIO_SKIP
        ret
    }
}

/* ---- AI pick-up ---- */
static int __cdecl pick(int vehicle, int *type)
{
    if (*type == 10 && !CM_IsHumanVehicle(vehicle)) {
        *type = 3;
        if (vehicle >= 0 && vehicle < 32) armed[vehicle] = 1;
        return 1;
    }
    if (*type == 3 && test_mode && CM_IsHumanVehicle(vehicle)) *type = 10;
    return -1;
}

static __declspec(naked) void pick_thunk(void)
{
    __asm {
        push ecx
        push edx
        lea  eax, [esp + 0xC]
        push eax
        push dword ptr [ecx + 0x2C]
        call pick
        add  esp, 8
        pop  edx
        pop  ecx
        push eax
        mov  eax, [esp + 8]
        mov  [edi + 0x14], eax
        pop  eax
        test eax, eax
        js   normal
        ret  4
    normal:
        mov  eax, SHOTS_AWARDED
        jmp  eax
    }
}

/* ---- Patching ---- */
typedef struct {
    unsigned       addr;
    int            len;
    const char    *orig;
    int            kind;
    void          *to;
    const char    *what;
    unsigned char  saved[16];
    DWORD          orig_protect;
    int            applied;
} Patch;
enum { CALL, JMP, PTR, RAW };

static Patch patches[] = {
    {0xB5B497, 5, "83fd0a7405",         CALL, NULL, "SetRandomPickupType: SuperShield (railgun) allowed", {0}, 0, 0},
    {0xB5B4AF, 5, "b801000000",         CALL, NULL, "SetRandomPickupType: railgun where the position allows the Bolt", {0}, 0, 0},
    {0x535770, 6, "8b0185c07428",       JMP,  NULL, "SendMessageToSubsystem: no Bolt sounds for a railgun", {0}, 0, 0},
    {0x47CC60, 5, "e88bcdfeff",         CALL, NULL, "PickedUp: an AI gets a Bolt instead (test mode: player Bolt -> railgun)", {0}, 0, 0},
    {0xBAB600, 4, "00b4ba00",           PTR,  NULL, "CreatePickup: SuperShield -> railgun Bolt", {0}, 0, 0},
    {0xBAAF9F, 5, "e82c360400",         CALL, NULL, "Bolt constructor call 1", {0}, 0, 0},
    {0xBAB083, 5, "e848350400",         CALL, NULL, "Bolt constructor call 2", {0}, 0, 0},
    {0xBEED50, 5, "e87bf8ffff",         CALL, NULL, "Bolt constructor call (reversed Bolt)", {0}, 0, 0},
    {0xEE15C0, 4, "40c5be00",           PTR,  NULL, "Bolt vtable: Trigger", {0}, 0, 0},
    {0xEE1620, 4, "40c5be00",           PTR,  NULL, "reversed Bolt vtable: Trigger", {0}, 0, 0},
    {0xBECB2A, 5, "e8919ffbff",         CALL, NULL, "Trigger: no KillPickup for a railgun", {0}, 0, 0},
    {0xBE654B, 5, "e8c0e7ffff",         CALL, NULL, "CheckCollisions: walls ignored by a railgun", {0}, 0, 0},
    {0xBA8CC0, 9, "8b410850b920321301", JMP,  NULL, "GetDamageToApply: railgun crushes pickups", {0}, 0, 0},
    {0xBA8D00, 6, "568bf18b4608",       JMP,  NULL, "C_PickupBase::GetRLSubTypeLevel: railgun level (charge, flash)", {0}, 0, 0},
    {0x474170,10, "8b44240450b920321301", JMP, NULL, "VLC GetRLSubTypeLevel: railgun level during its hits", {0}, 0, 0},
    {0xEE1580, 4, "c0e6be00",           PTR,  NULL, "Bolt vtable: PostDelayInitialise (rear railgun turned around)", {0}, 0, 0},
    {0xBAB5E4, 4, "59afba00",           PTR,  NULL, "CreatePickup: Bolt case (an AI's railgun)", {0}, 0, 0},
    {0xB52D85, 6, "8b8ec4010000",       CALL, NULL, "GenerateNextPickupType: railgun only, next type = railgun (host)", {0}, 0, 0},
    {0xB52D5C, 6, "8b86c4010000",       CALL, NULL, "GenerateNextPickupType: railgun only, next type = railgun (client)", {0}, 0, 0},
    {0xB5B048, 6, "8b86b0010000",       CALL, NULL, "SetRandomPickupTypeMpSetup: init railgun-only on actors", {0}, 0, 0},
    {0x4294C5, 5, "f7d1214828",         RAW,  NULL, "MirrorView: keep DynamicEffectRenderer enabled (particles in mirror)", {0}, 0, 0},
};

#define MIRROR_VIEW_SITE 0x4294C5

/* Optional patches. MirrorView changes the rear-view mirror for EVERY effect of the game (original power-ups
   included), not only the railgun: off unless railgun.txt says "mirror_particles 1". */
static int patch_wanted(const Patch *p)
{
    return p->addr != MIRROR_VIEW_SITE || rg_mirror_particles;
}

static void unhex(const char *s, unsigned char *out, int n)
{
    int i; unsigned v;
    for (i = 0; i < n; i++) { sscanf_s(s + 2*i, "%2x", &v); out[i] = (unsigned char)v; }
}

int Railgun_Apply_Patches(void)
{
    void *to[] = {
        (void *)spawn_thunk, (void *)shuffle_thunk, (void *)audio_msg_thunk, (void *)pick_thunk,
        (void *)super_case, (void *)ctor_wrap, (void *)ctor_wrap,
        (void *)ctor_wrap, (void *)trigger_hook, (void *)trigger_hook, (void *)kill_thunk,
        (void *)wall_thunk, (void *)dmg_thunk, (void *)base_level_thunk, (void *)vlc_level_thunk,
        (void *)pdi_hook, (void *)bolt_case, (void *)next_ecx_thunk, (void *)next_eax_thunk,
        (void *)init_actor_thunk, NULL
    };
    unsigned char want[16], put[16];
    int i, n = (int)(sizeof patches / sizeof *patches);
    DWORD tmp;

    int done = 0;

    /* Phase 1: Pre-flight check on every wanted patch site (an optional patch switched off is neither checked
       nor written: its site keeps the game's bytes and whatever another mod may have put there) */
    for (i = 0; i < n; i++) {
        Patch *p = &patches[i];
        p->to = to[i];
        p->applied = 0;
        if (!patch_wanted(p)) continue;
        unhex(p->orig, want, p->len);
        if (!CM_SafeReadUint(p->addr) || memcmp((void *)p->addr, want, p->len) != 0) {
            say("Railgun pre-flight: bytes at 0x%X (%s) mismatch – TRANSACTION ABORTED (nothing patched)", p->addr, p->what);
            return 0;
        }
    }

    /* Phase 2: Sequential atomic write with verified VirtualProtect */
    for (i = 0; i < n; i++) {
        Patch *p = &patches[i];
        unsigned char *site = (unsigned char *)p->addr;
        if (!patch_wanted(p)) { say("skipped 0x%X: %s (option off)", p->addr, p->what); continue; }
        memset(put, 0x90, sizeof put);
        if (p->kind == PTR) {
            *(void **)put = p->to;
        } else if (p->kind == RAW) {
            if (p->to) memcpy(put, p->to, p->len);
        } else {
            put[0] = p->kind == CALL ? 0xE8 : 0xE9;
            *(int *)(put + 1) = (int)((unsigned char *)p->to - (site + 5));
        }

        /* Save original bytes */
        memcpy(p->saved, site, p->len);

        /* Change protection with verified return */
        if (!VirtualProtect(site, p->len, PAGE_EXECUTE_READWRITE, &p->orig_protect)) {
            say("Railgun patch FAILED at 0x%X (%s): VirtualProtect failed – INITIATING ROLLBACK", p->addr, p->what);
            goto rollback;
        }

        /* Write patch */
        memcpy(site, put, p->len);

        /* Restore original protection */
        VirtualProtect(site, p->len, p->orig_protect, &tmp);
        FlushInstructionCache(GetCurrentProcess(), site, p->len);
        p->applied = 1;
        done++;
        say("patched 0x%X: %s", p->addr, p->what);
    }

    say("All %d wanted Railgun patches (of %d) successfully and transactionally applied", done, n);
    return 1;

rollback:
    for (i = n - 1; i >= 0; i--) {
        Patch *p = &patches[i];
        if (p->applied) {
            unsigned char *site = (unsigned char *)p->addr;
            if (VirtualProtect(site, p->len, PAGE_EXECUTE_READWRITE, &tmp)) {
                memcpy(site, p->saved, p->len);
                VirtualProtect(site, p->len, p->orig_protect, &tmp);
                FlushInstructionCache(GetCurrentProcess(), site, p->len);
                say("rolled back 0x%X: %s", p->addr, p->what);
            }
            p->applied = 0;
        }
    }
    say("Railgun patches: ROLLBACK COMPLETE – binary restored to original state");
    return 0;
}

void Railgun_Rollback_Patches(void)
{
    int i, n = (int)(sizeof patches / sizeof *patches);
    DWORD tmp;
    for (i = n - 1; i >= 0; i--) {
        Patch *p = &patches[i];
        if (p->applied) {
            unsigned char *site = (unsigned char *)p->addr;
            if (VirtualProtect(site, p->len, PAGE_EXECUTE_READWRITE, &tmp)) {
                memcpy(site, p->saved, p->len);
                VirtualProtect(site, p->len, p->orig_protect, &tmp);
                FlushInstructionCache(GetCurrentProcess(), site, p->len);
            }
            p->applied = 0;
        }
    }
    say("Railgun_Rollback_Patches: manual rollback executed");
}

/* ---- Settings ---- */
static void load_settings(void)
{
    char path[MAX_PATH], line[256], key[64];
    float v[3];
    FILE *f;
    sprintf_s(path, sizeof path, "%srailgun.txt", rg_dir);
    if (!fopen_s(&f, path, "r")) {
        while (fgets(line, sizeof line, f)) {
            int k;
            if (line[0] == '#' || sscanf_s(line, "%63s", key, (unsigned)sizeof key) != 1) continue;
            k = sscanf_s(line, "%*s %f %f %f", v, v+1, v+2);
            if (k < 1) continue;
            if (!strcmp(key, "speed"))        rg_speed        = v[0];
            else if (!strcmp(key, "radius"))  rg_radius       = v[0];
            else if (!strcmp(key, "height"))  rg_height       = v[0];
            else if (!strcmp(key, "fallrate")) rg_fallrate    = v[0];
            else if (!strcmp(key, "spawn"))   rg_spawn        = v[0];
            else if (!strcmp(key, "delay"))   rg_front_delay  = v[0];
            else if (!strcmp(key, "rear_delay")) rg_rear_delay = v[0];
            else if (!strcmp(key, "test"))    test_mode       = v[0] != 0;
            else if (!strcmp(key, "mirror_particles")) rg_mirror_particles = v[0] == 1.f; /* only an explicit 1 turns it on */
            else if (!strcmp(key, "impact_range")) rg_impact_range = v[0];
            else if (!strcmp(key, "loop_range"))   rg_loop_range   = v[0];
            else if (!strcmp(key, "fire_range"))   rg_fire_range   = v[0];
            else if (!strcmp(key, "rear_speed"))   rg_rear_speed   = v[0];
            else if (!strcmp(key, "volume"))       rg_volume       = v[0];
            else if (!strcmp(key, "duck"))         rg_duck_depth   = v[0];
            else if (!strcmp(key, "rear_offset"))  rg_rear_offset  = v[0];
            else if (!strcmp(key, "duck_release")) rg_duck_release = v[0];
            else if (!strcmp(key, "damage"))       rg_base_damage  = v[0];
            else if (!strcmp(key, "crush"))        rg_crush        = (int)v[0];
            else if (!strcmp(key, "falloff") && k == 3) memcpy(rg_falloff, v, sizeof v);
        }
        fclose(f);
    }
    say("settings: delay %.2f s, rear %.2f s, speed %.0f radius %.2f height %.2f fallrate %.2f spawn %.2f damage %.0f x %.2f/%.2f/%.2f crush %d",
        rg_front_delay, rg_rear_delay, rg_speed, rg_radius, rg_height, rg_fallrate, rg_spawn,
        rg_base_damage, rg_falloff[0], rg_falloff[1], rg_falloff[2], rg_crush);
}

/* every 2 s, until the process ends */
static DWORD WINAPI reporter(LPVOID unused)
{
    LONG a=0,b=0,c=0,d=0,e=0;
    (void)unused;
    for (;;) {
        Sleep(2000);
        if (fired_cnt != a || passes != b || walls_cnt != c || shields_cnt != d || draws != e) {
            a=fired_cnt; b=passes; c=walls_cnt; d=shields_cnt; e=draws;
            say("so far: %ld railgun(s) fired, %ld vehicle hit(s), %ld wall(s) pierced, %ld shield(s) downed, %ld filtered spawn draw(s) allowed it", a,b,c,d,e);
        }
    }
}

/* ---- Railgun_Init (called from DllMain via blur_mods.c) ----
   Settings + patch transaction only. No thread, no event, no file handle kept: on failure the patches are
   already rolled back by Railgun_Apply_Patches and nothing of ours remains alive, so DllMain may safely
   return FALSE. */
int Railgun_Init(void)
{
    /* rg_dir and rg_log must already be set by blur_mods.c before calling this */
    srand(GetTickCount());
    load_settings();
    if (test_mode) say("TEST MODE: every Bolt the player picks up becomes a railgun");

    if (!Railgun_Apply_Patches()) {
        say("Railgun_Init: patch transaction FAILED (nothing patched, no thread started)");
        return 0;
    }
    say("Railgun module initialised successfully");
    return 1;
}

static int start_thread(LPTHREAD_START_ROUTINE fn, const char *name)
{
    HANDLE t = CreateThread(NULL, 0, fn, NULL, 0, NULL);
    if (!t) {
        say("DEGRADED: %s thread not started (CreateThread error %lu)", name, GetLastError());
        return 0;
    }
    CloseHandle(t);   /* the handle only: the thread lives on, nobody ever waits for it */
    return 1;
}

/* Last step of a successful init, called once the dll is pinned (blur_mods.c). Neither thread is needed by
   the patches: the audio thread only plays the railgun sounds (its queue just stays full without it), the
   reporter only writes the counters. A failure is therefore an explicit, logged degraded mode (no sounds or
   no counters), never a silent one and never a reason to undo working patches. Returns a bit mask:
   bit 0 audio started, bit 1 reporter started (3 = all). */
int Railgun_StartThreads(void)
{
    int ok = 0;
    if (start_thread(audio_thread, "audio"))       ok |= 1;
    if (start_thread(reporter,     "reporter"))    ok |= 2;
    say(ok == 3 ? "threads: audio and reporter started (resident until the process ends)"
                : "threads: DEGRADED start, mask %d (1 = audio, 2 = reporter)", ok);
    return ok;
}

/* Called from blur_mods.c DllMain to pass the directory and logfile */
void Railgun_SetDirAndLog(const char *dir, FILE *log, CustomInstance *registry_base)
{
    strcpy_s(rg_dir, sizeof rg_dir, dir);
    rg_log       = log;
    g_registry_ref = registry_base;
}

/* ---- Lua exports (re-exported via blur_mods.c) ---- */
/* STAB-11: the Lua calls this before every race (custom race screens, career PrepLoading), so it is also the
   race setup: an AI's unfired railgun (armed[]) must not reach the next race's first original Bolt. */
void Railgun_SetLanOn(int v)
{
    lan_on = v;
    memset(armed, 0, sizeof armed);
    say("lan_on = %d (race setup: AI railguns cleared)", v);
}
int  Railgun_GetLanOn(void)   { return lan_on; }
