/* photocam.dll - photo camera limits lifted + FPV racing drone (2026-11-27, Blur_test only; loaded from amax\dlls
   like b2gravity). Settings: photocam.txt (same folder, "Name=value" lines, # comments). Log: photocam.log.

   1. Limits. The photo camera (source: amax/game/Game/AmaxCam/PhotoCamera2.cpp) keeps to a 10 m cylinder around the
      car (RangeRadius), 4 m above the ground (HeightLimit), moves at 12 / 4 m/s. Those are Debug::Float variables,
      still in the shipped Blur.exe (debug_values.xml is never read, tried 2026-11-27). Each one is a global object:
      +0x00 vtable (Float 0xE83B68), +0x0C name, +0x24 value. The worker thread waits until the game has built them,
      checks vtable + name (another Blur.exe: nothing written), then writes the values. Confirmed in game.

   2. FPV drone. C_PhotoCamera2::TimeStep (0x411540..0x411AA7, edi = camera, [ebp+8] = step period, 1/60 s):
      orientation from the inputs, velocity = inputs * MoveSpeed, then UpdatePhantom / Height / Range constraints /
      ProcessContacts (collision sphere against the level), then position += velocity * period.
      Camera fields: +0x2C position, +0x38 and +0x48 orientation quaternion (x y z w, both written by SetOrient),
      +0x58 fov (rad), +0xB4..+0xBC input move (x, -, z), +0xC0 input yaw, +0xC4 input pitch, +0xD0 input up,
      +0xD8 velocity. The game fills the inputs from the pad (left stick move, right stick look) or keyboard + mouse.
      Hook A (0x4119F2, call UpdatePhantom, after the last velocity write): drone physics (thrust along the body up axis, gravity, drag,
      acro rates), velocity / orientation / fov written. Hook B (0x411A13, after ProcessContacts): the velocity the
      level left us is read back (bounce, crash). Mode 2: left stick = throttle (up / down) and yaw, right stick =
      pitch and roll; keyboard + mouse: the game's photo keys and mouse. Untested signs are settings (Sign*).
   Quaternion convention (TimeStep 0x4117E5..0x4119B4 transcribed by hand, 2026-11-27): the game builds the standard
   Hamilton matrix R(q) of the stored quaternion and moves by R^T * input, so a local vector v goes to the world as
   conj(q) v q. The drone keeps its body in the usual convention (v -> b v b*, x right, y up, z forward) and
   exchanges conj(b) with the game. Before that fix (first flights), thrust and view disagreed once tilted.
   Controls read by the DLL itself (2026-11-27): keyboard Z / S pitch, Q / D roll, A / E yaw, R / F
   throttle up / down (none = hover), mouse x (the game's photo look input) = yaw; pad (XInput, Mode 2): left stick
   throttle + yaw, right stick pitch + roll. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <share.h>
#include <xinput.h>

#define FLOAT_VTABLE 0xE83B68u
#define BOOL_VTABLE  0xE83B80u   /* Debug::Bool: +0x24 value byte (constructor 0x4F69B0) */

typedef struct { const char *key; unsigned obj; const char *name; unsigned vtable; float value; } Var;

static Var vars[] = {   /* objects found from their constructor calls (mov ecx, obj before call 0x4F6BE0 / 0x4F69B0) */
    {"RangeRadius",    0x111BAB0u, "Camera2.PhotoCamera2.RangeRadius",   FLOAT_VTABLE, 5000.f},
    {"HeightLimit",    0x111B938u, "Camera2.PhotoCamera2.HeightLimit",   FLOAT_VTABLE, 500.f},
    {"MoveSpeed",      0x111B8C8u, "Camera2.PhotoCamera2.MoveSpeed",     FLOAT_VTABLE, 30.f},
    {"VerticalSpeed",  0x111B900u, "Camera2.PhotoCamera2.VerticalSpeed", FLOAT_VTABLE, 15.f},
    {"FovMax",         0x111BA78u, "Camera2.PhotoCamera2.FovMax",        FLOAT_VTABLE, 120.f},
    {"CameraRadius",   0x111BB48u, "Camera2.PhotoCamera2.CameraRadius",  FLOAT_VTABLE, 0.5f},
    /* dev key combos (false in the shipped build): F10 freeze works (2026-11-27); F9 / fly camera do not */
    {"DebugKeyCombos", 0x11AA868u, "GameSys.Debug.KeyCombos",            BOOL_VTABLE,  1.f},
};
#define NVARS (sizeof vars / sizeof vars[0])

/* drone settings (photocam.txt) */
typedef struct { const char *key; float value; } Set;
static Set sets[] = {
    {"Drone", 0.f},               /* 1 = the photo mode of the pause menu is a drone too */
    {"Hooks", 1.f},               /* 0 = no code hook at all (only the camera limits): no drone */
    {"PadDrivesCar", 1.f},        /* 1 = in the drone the pad drives the car, keyboard + mouse fly the drone and run the
                                     photo screen (2026-11-28); 0 = both devices everywhere (the pad flies the drone) */
    {"DroneKey", 71.f},           /* virtual-key code (71 = G): in a race, straight to the drone (plugin photoss opens the
                                     photo mode on the same key, CMN_G); in flight, back to the race */
    {"Gravity", 9.81f},           /* m/s2 */
    {"ThrustToWeight", 3.f},      /* full throttle = 3 g; stick centred = hover, stick down = no thrust */
    {"Drag", 0.30f},              /* 1/s (linear): top speed about (ThrustToWeight - 1) * g / Drag */
    {"Acro", 0.f},                /* 0 = angle mode (self-levelling, tilt up to MaxAngle), 1 = acro (rates, flips) */
    {"ModeKey", 118.f},           /* angle / acro switch: 118 = F7 */
    {"MaxAngle", 40.f},           /* angle mode: tilt at full input, deg */
    {"Level", 6.f},               /* angle mode: how fast the drone reaches the asked tilt, 1/s */
    {"Smooth", 0.12f},            /* input smoothing, s (keyboard and mouse inputs are all-or-nothing) */
    {"PitchRate", 300.f},         /* acro: deg/s at full input */
    {"RollRate", 350.f},
    {"YawRate", 180.f},           /* both modes */
    {"CamTilt", 25.f},            /* acro: camera tilted up from the drone body, deg (flying tilted forward) */
    {"CamTiltAngle", 0.f},        /* angle mode: same, level camera by default */
    {"DroneFov", 110.f},          /* deg */
    {"Bounce", 0.3f},             /* share of the impact given back by a wall */
    {"CrashSpeed", 20.f},         /* m/s lost in one hit: crash */
    {"CrashTime", 1.5f},          /* s without thrust after a crash */
    /* follow modes: Y on / off, keys 1..9, 0 = mode, T = next car (0 = the player's); per-mode values: table below */
    {"TargetKey", 84.f}, {"AutoKey", 89.f},                   /* T: back to your car; Y: follow modes */
    {"UpKey", 79.f}, {"DownKey", 76.f}, {"LeaderKey", 80.f},    /* O / L / P: car ahead, behind, the leader (laptops:
                                                                   no Home / Page keys) */
    {"Transition", 0.8f},
    /* power-up camera (2026-11-28): J on / off while following; off again when O / L / P / T pick another car */
    {"PowerKey", 74.f},                                       /* J */
    {"ShuntDist", 7.f}, {"ShuntHeight", 2.5f},                /* m behind / above the shunt missile */
    {"SkyTime", 0.5f},                                        /* s looking up before the cut to the leader (Mission 53) */
    {"SkyPitch", 70.f},                                       /* deg above the horizon */
    {"SkyDown", 0.6f},                                        /* s gliding down onto the leader (Mission 53) */
    {"ResetKey", 46.f},                                       /* Delete: this mode's live tuning back to default; Shift: all */                                     /* s: camera, zoom and onboard position glide between modes */
    /* follow modes move like a perfectly flown drone (2026-11-27: the thrust-limited autopilot lagged, overshot to
       490 km/h, crashed 13 times and rocked): a critically damped spring to the spot, leaning with its smoothed
       acceleration */
    {"Stiffness", 4.f},                                      /* 1/s: higher = tighter follow (2 soft, 8 glued) */
    {"FollowTilt", 30.f},                                    /* deg: most the drone leans while following */
    {"FollowCollision", 0.f},                                /* 0 = passes through walls, 1 = slides along them */
    {"AutoLevel", 10.f},                                     /* 1/s */
    {"BankCam", 0.25f},                                      /* share of the drone's bank the camera shows */
    {"SignBank", 1.f},
    {"SignThrottle", 1.f}, {"SignYaw", 1.f}, {"SignPitch", 1.f}, {"SignRoll", 1.f}, {"SignTilt", 1.f},
};
#define NSETS (sizeof sets / sizeof sets[0])
static float set(const char *k)
{
    unsigned i;
    for (i = 0; i < NSETS; i++) if (!strcmp(sets[i].key, k)) return sets[i].value;
    return 0.f;
}

static char dir[MAX_PATH];
static FILE *logfile;

static void say(const char *fmt, ...)
{
    va_list a;
    if (!logfile) return;
    va_start(a, fmt);
    vfprintf(logfile, fmt, a);
    va_end(a);
    fputc('\n', logfile);
    fflush(logfile);
}

static void load_config(void)
{
    char path[MAX_PATH], line[256];
    FILE *f;
    unsigned i;
    sprintf_s(path, sizeof path, "%sphotocam.txt", dir);
    if (fopen_s(&f, path, "r")) { say("no photocam.txt: built-in values"); return; }
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (line[0] == '#' || !eq) continue;
        *eq = 0;
        for (i = 0; i < NVARS; i++)
            if (!_stricmp(line, vars[i].key)) vars[i].value = (float)atof(eq + 1);
        for (i = 0; i < NSETS; i++)
            if (!_stricmp(line, sets[i].key)) sets[i].value = (float)atof(eq + 1);
    }
    fclose(f);
}

/* ---- quaternions (x y z w, Hamilton; the game composes local turns as orient * q, as PhotoCamera2 does) ---- */
typedef struct { float x, y, z, w; } Quat;

static Quat qmul(Quat a, Quat b)
{
    Quat r;
    r.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
    r.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
    r.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
    r.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
    return r;
}

static Quat qaxis(float ax, float ay, float az, float angle)   /* unit axis, radians */
{
    Quat q;
    float s = sinf(angle * 0.5f);
    q.x = ax * s; q.y = ay * s; q.z = az * s; q.w = cosf(angle * 0.5f);
    return q;
}

static Quat qnorm(Quat q)
{
    float n = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (n < 1e-6f) { q.x = q.y = q.z = 0.f; q.w = 1.f; return q; }
    q.x /= n; q.y /= n; q.z /= n; q.w /= n;
    return q;
}

static void qrot(Quat q, const float v[3], float out[3])   /* v' = q v q* */
{
    float tx = 2.f * (q.y * v[2] - q.z * v[1]);
    float ty = 2.f * (q.z * v[0] - q.x * v[2]);
    float tz = 2.f * (q.x * v[1] - q.y * v[0]);
    out[0] = v[0] + q.w * tx + (q.y * tz - q.z * ty);
    out[1] = v[1] + q.w * ty + (q.z * tx - q.x * tz);
    out[2] = v[2] + q.w * tz + (q.x * ty - q.y * tx);
}

/* ---- drone state (game thread only, except drone_on) ---- */
static volatile int drone_on = 0, acro = 0;
/* follow modes (2026-11-27, the player's layout): Y = follow modes on / off; while on, the top-row keys 1..9, 0
   (AZERTY & e " ' ( - e _ c a) pick the mode and the flying keys tune the mode live, each key one action:
     Z / S  distance - / +     R / F  height + / -     Q / D  offset - / + (orbit, spiral: speed)     A / E  zoom in / out
   Values kept per mode in photocam_modes.txt (next to the dll), written when a key is released. */
enum { M_MANUAL, M_CHASE, M_LOW, M_SIDE, M_FRONT, M_ORBIT, M_TOP, M_WATCH, M_ONBOARD, M_SPIRAL, M_DUEL, NMODES = M_DUEL };
typedef struct { const char *name; float dist, height, side, fov; } Mode;
static Mode modes[NMODES + 1] = {          /* dist / height / offset in m (orbit, spiral: offset = deg/s), fov deg */
    {"manual", 0.f, 0.f, 0.f, 0.f},
    {"chase", 10.f, 3.f, 0.f, 100.f},       /* 1: behind, on the car's path */
    {"low chase", 6.f, 1.2f, 0.f, 110.f},   /* 2: FPV close to the road */
    {"side", 2.f, 1.5f, 7.f, 90.f},         /* 3: tracking shot, offset = metres to the right (minus: left) */
    {"front", 10.f, 2.f, 0.f, 90.f},        /* 4: ahead, looking back at the car */
    {"orbit", 12.f, 4.f, 35.f, 90.f},       /* 5: round the car */
    {"top", 12.f, 30.f, 0.f, 80.f},         /* 6: high above its path */
    {"watch", 0.f, 0.f, 0.f, 60.f},         /* 7: TV camera: stays, turns and zooms on the car */
    {"onboard", 1.5f, 0.9f, 0.f, 100.f},    /* 8: bumper camera, looks where the car goes */
    {"spiral", 14.f, 6.f, 45.f, 90.f},      /* 9: orbit whose height and radius breathe */
    {"duel", 14.f, 5.f, 0.f, 90.f},         /* 0: behind, framing the car and its nearest rival */
};
static Mode modes_default[NMODES + 1];   /* the table above, kept before photocam_modes.txt is read */
static volatile int auto_on = 0, auto_mode = M_CHASE, target = 0;
static volatile int shock_cine_active = 0, shock_selected_mode_g = -1;

/* ---- power-up camera (2026-11-28, the player's idea): with J on, when the followed car fires
   - a shunt: the camera chases the missile, then follows the car it hits;
   - a shock: it looks up at the sky, cuts behind the leader (the shock's target) and glides down onto it, the
     domes appearing in front of it (they drop about 1 s after the shot).
   Shunt: C_PickupShuntProjectile, vtable 0xEE1518; slot 0xEE1524 = PostDelayInitialise 0xBEB690 (called when it
   is fired: +0x20 firer's car index, +0x5C matrix, position +0x80). Shock: C_ShockManager::RegisterShocks 0xBAA530
   (thiscall: firer, target), called from 0xBAB174, 0xBAB1C0, 0xBADD6D. Source: private source (PickupShunt.cpp,
   ShockManager.cpp), offsets read in the exe. */
#define SHUNT_VTABLE 0xEE1518u
static volatile int pu_on = 0;
static volatile unsigned shunt_new;
static volatile LONG shock_seq;
static volatile int shock_firer = -1, shock_target = -1;
enum { PU_NONE, PU_SHUNT, PU_SKY };
static struct { int phase, ok, firer, leader; unsigned obj; float t, S[3], Sv[3]; LONG seen_shock; } PU;

static __declspec(naked) void stub_shunt(void)   /* thiscall, ecx = the missile; every register kept */
{
    __asm { mov shunt_new, ecx
            mov eax, 0xBEB690
            jmp eax }
}
static __declspec(naked) void stub_shock(void)   /* [esp + 4] firer, [esp + 8] target */
{
    __asm { mov eax, [esp + 4]
            mov shock_firer, eax
            mov eax, [esp + 8]
            mov shock_target, eax
            lock inc shock_seq
            mov eax, 0xBAA530
            jmp eax }
}
static volatile int reset_req = 0;      /* 1 = the current mode, 2 = every mode (set by the key thread) */
static int modes_dirty;

static void modes_save(void)
{
    char path[MAX_PATH];
    FILE *fo;
    int k;
    sprintf_s(path, sizeof path, "%sphotocam_modes.txt", dir);
    if (fopen_s(&fo, path, "w")) return;
    fprintf(fo, "# follow modes: number distance height offset fov (written by photocam.dll; edit with the game closed)\n");
    for (k = 1; k <= NMODES; k++)
        fprintf(fo, "%d %.2f %.2f %.2f %.1f  # %s\n", k, modes[k].dist, modes[k].height, modes[k].side, modes[k].fov, modes[k].name);
    fclose(fo);
}

static void modes_load(void)
{
    char path[MAX_PATH], line[256];
    FILE *fi;
    sprintf_s(path, sizeof path, "%sphotocam_modes.txt", dir);
    if (fopen_s(&fi, path, "r")) return;
    while (fgets(line, sizeof line, fi)) {
        int k;
        float a, b, c, d;
        if (line[0] != '#' && sscanf_s(line, "%d %f %f %f %f", &k, &a, &b, &c, &d) == 5 && k >= 1 && k <= NMODES) {
            modes[k].dist = a; modes[k].height = b; modes[k].side = c; modes[k].fov = d;
        }
    }
    fclose(fi);
}

/* trail of the followed car (its own path): the chase modes fly where it went, not straight at it, so they keep
   to the road it took (no corner cutting through walls) and follow drifts and fast lines */
#define TRAIL 1024
static float trail[TRAIL][3];
static int trail_n, trail_head;

static void trail_reset(void) { trail_n = 0; trail_head = 0; }
static void trail_add(const float P[3])
{
    float *last = trail[(trail_head + TRAIL - 1) % TRAIL];
    float d2 = (P[0] - last[0]) * (P[0] - last[0]) + (P[1] - last[1]) * (P[1] - last[1]) + (P[2] - last[2]) * (P[2] - last[2]);
    if (trail_n && d2 > 150.f * 150.f) trail_reset();        /* respawn / teleport: start again */
    if (trail_n && d2 < 0.5f * 0.5f) return;                 /* one point every 0.5 m */
    trail[trail_head][0] = P[0]; trail[trail_head][1] = P[1]; trail[trail_head][2] = P[2];
    trail_head = (trail_head + 1) % TRAIL;
    if (trail_n < TRAIL) trail_n++;
}
/* point `dist` m back along the trail from the car (P), and the trail's direction there; 0 if the trail is short */
static int trail_back(const float P[3], float dist, float out[3], float tangent[3])
{
    float prev[3] = {P[0], P[1], P[2]}, acc = 0.f;
    int k;
    for (k = 1; k <= trail_n; k++) {
        const float *q = trail[(trail_head + TRAIL - k) % TRAIL];
        float d = sqrtf((q[0] - prev[0]) * (q[0] - prev[0]) + (q[1] - prev[1]) * (q[1] - prev[1]) + (q[2] - prev[2]) * (q[2] - prev[2]));
        if (acc + d >= dist && d > 1e-4f) {
            float t = (dist - acc) / d;
            int i;
            for (i = 0; i < 3; i++) {
                out[i] = prev[i] + (q[i] - prev[i]) * t;
                tangent[i] = (prev[i] - q[i]) / d;
            }
            return 1;
        }
        acc += d;
        prev[0] = q[0]; prev[1] = q[1]; prev[2] = q[2];
    }
    return 0;
}
static volatile LONGLONG photo_seen;   /* last photo-camera step (QPC): photo mode open if recent */
static struct {
    int active;
    unsigned cam;
    Quat body;
    float v[3];          /* m/s, real time */
    float scale;         /* real step / game step (the game steps 1/30 s per frame whatever the frame rate) */
    float crash_left;    /* s */
    float pre_v[3];      /* game-step velocity we gave before the collision code */
    LARGE_INTEGER last;
    float dt_avg, log_t, in_max[5];
    float s_thr, s_yaw, s_pitch, s_roll;   /* smoothed inputs */
    float heading;                          /* angle mode: yaw angle, rad */
    int was_acro;
    float orbit;          /* orbit angle, rad */
    float hold[3];        /* watch: the spot the drone keeps */
    int glued;            /* onboard: camera written on the car, no flight physics */
    int follow;           /* follow mode this step: spring motion, no bounce / crash */
    float kin_a[3], acc_f[3];   /* spring acceleration, its smoothed copy (the lean) */
    float aim[3];         /* smoothed aim point (car positions may step), predicted with the car's speed */
    int aim_ok;
    float glue_pos[3], car_r[3], car_u[3], car_f[3];
    float trans_left;     /* s left in a mode / car / manual change: camera, zoom and onboard spot glide */
    float shock_start[3], shock_target[3];   /* shock transition: start and target positions */
    int shock_trans;      /* 1 while the shock position is being interpolated */
    int shock_cine;       /* 0=idle 1=sky 2=sky_hold 3=return 4=leader_hold 5=final */
    float shock_cine_t;   /* timer for current cinematic phase */
    int shock_selected_mode;  /* -1=none, else mode index to apply at the end */
    float shock_hold;     /* 2.0 s hold behind leader */
    Quat cam_out;         /* camera written last step (body convention) */
    float fov_out;        /* deg */
    int last_mode, last_target;
    float prevP[3];       /* followed position at the last step (car or missile) */
    int prev_ok, prev_src;
} D;
static LARGE_INTEGER freq;

static float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

typedef DWORD (WINAPI *XInputGetStateFn)(DWORD, XINPUT_STATE *);
static XInputGetStateFn xinput_get;
static void load_xinput(void)
{
    static const char *names[] = {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"};
    int i;
    for (i = 0; i < 3 && !xinput_get; i++) {
        HMODULE m = LoadLibraryA(names[i]);
        if (m) xinput_get = (XInputGetStateFn)GetProcAddress(m, "XInputGetState");
    }
}
static float stick(SHORT v)   /* -1..1 with a dead zone */
{
    float f = v / 32767.f, dz = 0.12f;
    if (f > -dz && f < dz) return 0.f;
    return clampf((f - (f > 0.f ? dz : -dz)) / (1.f - dz), -1.f, 1.f);
}
static int key(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

static int readable(const void *p, size_t n)
{
    MEMORY_BASIC_INFORMATION m;
    if (!p || !VirtualQuery(p, &m, sizeof m) || m.State != MEM_COMMIT) return 0;
    if (m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return 0;
    return (const char *)p + n <= (const char *)m.BaseAddress + m.RegionSize;
}
static unsigned rd(unsigned a) { return readable((void *)(size_t)a, 4) ? *(unsigned *)(size_t)a : 0; }

/* race vehicle list (as b2gravity, checked 2026-11-16): R = [[[[0x11AA04C]+0xC90]+0x30]+0xA10], [R+0x1A0] count,
   [R+0x68+i*0x10] vehicle actor (0 = the player's); actor +0xCC Mat43 rows (AX, AY up, AZ, pos), +0x130 position,
   +0x13C velocity. Returns the count, 0 if no race; fills position / velocity / forward of car k. */
static int vehicle(int k, float P[3], float V[3], float F[3])
{
    unsigned r = rd(0x11AA04Cu), n, a;
    const float *m;
    float l;
    int i;
    if (r) r = rd(r + 0xC90);
    if (r) r = rd(r + 0x30);
    if (r) r = rd(r + 0xA10);
    if (!r) return 0;
    n = rd(r + 0x1A0);
    if (n == 0 || n > 20 || k < 0 || k >= (int)n) return 0;
    a = rd(r + 0x68 + k * 0x10);
    if (!a || !readable((void *)(size_t)(a + 0xCC), 0x7C)) return 0;
    m = (const float *)(size_t)a;
    for (i = 0; i < 3; i++) { P[i] = m[0x130 / 4 + i]; V[i] = m[0x13C / 4 + i]; F[i] = m[0xE4 / 4 + i]; }
    l = sqrtf(V[0] * V[0] + V[2] * V[2]);
    if (l > 3.f) { F[0] = V[0] / l; F[1] = 0.f; F[2] = V[2] / l; }   /* moving: its course */
    else {
        l = sqrtf(F[0] * F[0] + F[2] * F[2]);
        if (l < 1e-3f) { F[0] = 0.f; F[2] = 1.f; } else { F[0] /= l; F[2] /= l; }
        F[1] = 0.f;
    }
    return (int)n;
}

static void cross(const float a[3], const float b[3], float o[3]);
static void unit(float v[3]);

/* race order. C_MpResults (static object 0x12260A8, network / LAN races: VLC_NewScoring::GetVehicleIndexAtRacePosition
   reads it when the game is not local): 20 slots of 0xD4 bytes from +0x10C8, one per place (slot p-1 = place p),
   byte +0x10C9 = vehicle index (Blur.exe 0xBBD460, GetVehicleIndexAtRacePosition; 0xBBD420 the other way).
   order[p] = vehicle at place p+1. Returns the count, 0 if the table does not hold each car once (solo race: empty,
   seen 2026-10). */
/* vehicle actor of car k (0 if none) */
static unsigned vehicle_ptr(int k)
{
    unsigned r = rd(0x11AA04Cu);
    if (r) r = rd(r + 0xC90);
    if (r) r = rd(r + 0x30);
    if (r) r = rd(r + 0xA10);
    if (!r || k < 0 || k >= (int)rd(r + 0x1A0)) return 0;
    return rd(r + 0x68 + k * 0x10);
}

/* diagnostics (2026-11-27, stutter now and then): the car's position has copies at +0x130, +0xF0, +0x1CC, +0x5B0;
   how many times a second each one changes, against the camera steps: the one the renderer uses should change on
   every frame */
static const unsigned POS_COPY[4] = {0x130, 0xF0, 0x1CC, 0x5B0};
static float pos_last[4][3];
static int pos_changes[4], pos_calls;
static void pos_watch(int k)
{
    unsigned a = vehicle_ptr(k);
    int c, i;
    if (!a || !readable((void *)(size_t)(a + 0xF0), 0x4CC)) return;
    pos_calls++;
    for (c = 0; c < 4; c++) {
        const float *p = (const float *)(size_t)(a + POS_COPY[c]);
        int moved = 0;
        for (i = 0; i < 3; i++) { if (p[i] != pos_last[c][i]) moved = 1; pos_last[c][i] = p[i]; }
        pos_changes[c] += moved;
    }
}

static int race_order(int order[20])
{
    float P[3], V[3], F[3];
    int n = vehicle(0, P, V, F), seen = 0, p;
    const unsigned char *t = (const unsigned char *)(size_t)(0x12260A8u + 0x10C8u);
    if (n <= 0 || !readable(t, 20 * 0xD4)) return 0;
    for (p = 0; p < n; p++) {
        int v = (signed char)t[p * 0xD4 + 1];
        if (v < 0 || v >= n || (seen & (1 << v))) return 0;
        seen |= 1 << v;
        order[p] = v;
    }
    return n;
}

/* car k's own axes (up = AY +0xD8, forward = AZ +0xE4; right rebuilt as up x forward, the drone's convention) */
static int car_axes(int k, float r[3], float u[3], float f[3])
{
    unsigned rr = rd(0x11AA04Cu), a;
    const float *m;
    int i;
    if (rr) rr = rd(rr + 0xC90);
    if (rr) rr = rd(rr + 0x30);
    if (rr) rr = rd(rr + 0xA10);
    if (!rr || k < 0 || k >= (int)rd(rr + 0x1A0)) return 0;
    a = rd(rr + 0x68 + k * 0x10);
    if (!a || !readable((void *)(size_t)(a + 0xCC), 0x24)) return 0;
    m = (const float *)(size_t)(a + 0xCC);
    for (i = 0; i < 3; i++) { u[i] = m[3 + i]; f[i] = m[6 + i]; }
    unit(u);
    unit(f);
    cross(u, f, r);
    unit(r);
    cross(f, r, u);
    return 1;
}

static void cross(const float a[3], const float b[3], float o[3])
{
    o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0];
}
static void unit(float v[3])
{
    float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 1e-6f) { v[0] /= l; v[1] /= l; v[2] /= l; }
}

static Quat qbasis(const float r[3], const float u[3], const float f[3])   /* columns: right, up, forward */
{
    Quat q;
    float tr = r[0] + u[1] + f[2], S;
    if (tr > 0.f) {
        S = sqrtf(tr + 1.f) * 2.f;
        q.w = 0.25f * S; q.x = (u[2] - f[1]) / S; q.y = (f[0] - r[2]) / S; q.z = (r[1] - u[0]) / S;
    } else if (r[0] > u[1] && r[0] > f[2]) {
        S = sqrtf(1.f + r[0] - u[1] - f[2]) * 2.f;
        q.w = (u[2] - f[1]) / S; q.x = 0.25f * S; q.y = (u[0] + r[1]) / S; q.z = (f[0] + r[2]) / S;
    } else if (u[1] > f[2]) {
        S = sqrtf(1.f + u[1] - r[0] - f[2]) * 2.f;
        q.w = (f[0] - r[2]) / S; q.x = (u[0] + r[1]) / S; q.y = 0.25f * S; q.z = (f[1] + u[2]) / S;
    } else {
        S = sqrtf(1.f + f[2] - r[0] - u[1]) * 2.f;
        q.w = (r[1] - u[0]) / S; q.x = (f[0] + r[2]) / S; q.y = (f[1] + u[2]) / S; q.z = 0.25f * S;
    }
    return qnorm(q);
}

static Quat qease(Quat a, Quat t, float k)   /* normalised lerp, shortest way */
{
    if (a.x * t.x + a.y * t.y + a.z * t.z + a.w * t.w < 0.f) { t.x = -t.x; t.y = -t.y; t.z = -t.z; t.w = -t.w; }
    a.x += (t.x - a.x) * k; a.y += (t.y - a.y) * k; a.z += (t.z - a.z) * k; a.w += (t.w - a.w) * k;
    return qnorm(a);
}

/* ---- split controls (2026-11-28): drive the car with the pad while the drone flies on the keyboard ----
   Blur PC merges keyboard, mouse and pad into one C_GameInput per player (source: GameControls.cpp,
   SetupAmaxUserControlsPC): the car (RaceLogicCore::SendControls), the photo screen's menu actions and the photo camera
   all read it. C_GameInput::Update (0x8435A0, ecx = input; +4 press threshold, +8 buttons (0x10 each: +0 value,
   +8 input tree, +0xC device type), +0x10 count, +0x14 axes (8 each: +0 value, +4 input tree), +0x1C count) is
   replaced by the same loop that tells the two leaf functions which device types to mute for the entry being
   updated: C_ButtonInputFromDevice::GetValueAndDevice (0x843C90, vtable slot 0xEADDDC) and
   C_AxisInputFromDevice::GetValue (0x843D50, slot 0xEADDEC); leaf +8 = device, device +0x34 = type (0 keyboard,
   1 mouse, 2..5 pads). Car buttons 32..60 and axes 10..12 (steering, digital steering, pitch): pad only.
   Menu buttons 61..80 and photo / menu axes 13..22: keyboard + mouse only. Only while the drone flies. */
#define DEV_KEYS 0x03u
#define DEV_PADS 0x3Cu
static unsigned split_mask;   /* game thread, inside gi_update only */
static int split_now(void)
{
    LARGE_INTEGER now;
    if (!drone_on || set("PadDrivesCar") == 0.f) return 0;
    QueryPerformanceCounter(&now);
    return now.QuadPart - photo_seen < freq.QuadPart / 4;
}
static void rec_update(void *rec, float th)   /* C_GameInputButton::Update (thiscall, callee pops) */
{
    __asm { push th
            mov ecx, rec
            mov eax, 0x8431B0
            call eax }
}
static float axis_value(void *inp)
{
    float r;
    __asm { mov ecx, inp
            mov eax, [ecx]
            call dword ptr [eax + 4]
            fstp r }
    return r;
}
static void __stdcall gi_update(unsigned char *gi)
{
    int split = split_now(), i, n = *(int *)(gi + 0x10);
    float th = *(float *)(gi + 4);
    unsigned char *b = *(unsigned char **)(gi + 8);
    for (i = 0; i < n; i++) {
        split_mask = !split ? 0 : (i >= 32 && i <= 60) ? DEV_KEYS : (i >= 61 && i <= 80) ? DEV_PADS : 0;
        rec_update(b + i * 0x10, th);
    }
    b = *(unsigned char **)(gi + 0x14);
    n = *(int *)(gi + 0x1C);
    for (i = 0; i < n; i++) {
        void *in = *(void **)(b + i * 8 + 4);
        split_mask = !split ? 0 : (i >= 10 && i <= 12) ? DEV_KEYS : (i >= 13 && i <= 22) ? DEV_PADS : 0;
        *(float *)(b + i * 8) = in ? axis_value(in) : 0.f;
    }
    split_mask = 0;
}
static __declspec(naked) void stub_gi(void)
{
    __asm { push ecx
            call gi_update
            ret }
}
static __declspec(naked) void leaf_button(void)   /* thiscall (this, int *device), returns st0, ret 4 */
{
    __asm {
        mov eax, split_mask
        test eax, eax
        jz b_org
        mov edx, [ecx + 8]
        mov edx, [edx + 0x34]
        cmp edx, 31
        ja b_org
        bt eax, edx
        jnc b_org
        fldz
        ret 4
    b_org:
        mov eax, 0x843C90
        jmp eax
    }
}
static __declspec(naked) void leaf_axis(void)     /* thiscall (this), returns st0 */
{
    __asm {
        mov eax, split_mask
        test eax, eax
        jz a_org
        mov edx, [ecx + 8]
        mov edx, [edx + 0x34]
        cmp edx, 31
        ja a_org
        bt eax, edx
        jnc a_org
        fldz
        ret
    a_org:
        mov eax, 0x843D50
        jmp eax
    }
}

static Quat sky_look(const float fwd[3], float pitch_deg)   /* the heading of fwd, pitch_deg above the horizon */
{
    static const float Y[3] = {0.f, 1.f, 0.f};
    float h[3], f[3], r[3], u[3], a = pitch_deg * 0.0174533f, l;
    int i;
    h[0] = fwd[0]; h[1] = 0.f; h[2] = fwd[2];
    l = sqrtf(h[0] * h[0] + h[2] * h[2]);
    if (l < 1e-3f) { h[0] = 0.f; h[2] = 1.f; l = 1.f; }
    for (i = 0; i < 3; i++) f[i] = h[i] / l * cosf(a) + Y[i] * sinf(a);
    cross(Y, f, r);
    unit(r);
    cross(f, r, u);
    return qbasis(r, u, f);
}

static void __cdecl drone_pre(unsigned cam, float period)
{
    float *pos = (float *)(size_t)(cam + 0x2C), *orient = (float *)(size_t)(cam + 0x38);
    float *orient2 = (float *)(size_t)(cam + 0x48), *fov = (float *)(size_t)(cam + 0x58);
    const float *in = (const float *)(size_t)(cam + 0xB4);   /* move x, -, z, yaw, pitch, roll, zoom, up */
    float *vel = (float *)(size_t)(cam + 0xD8);
    float thr, yaw, pitch, roll, thrust = 0.f, up[3], dt, g = set("Gravity");
    static const float Y[3] = {0.f, 1.f, 0.f};
    LARGE_INTEGER now;
    Quat cq;
    int i, autop = 0;
    float tilt, manual, P[3], V[3], F[3], Q[3], kt = 0.f, kp = 0.f, kr = 0.f, ky = 0.f;
    float carry[3] = {0.f, 0.f, 0.f};   /* how far the followed thing really moved since the last step */
    int shunt_live = 0, carried = 0;
    Mode sm;
    int mode;

    QueryPerformanceCounter(&now);
    photo_seen = now.QuadPart;
    if (!drone_on) { D.active = 0; return; }
    if (!D.active || D.cam != cam || (now.QuadPart - D.last.QuadPart) > freq.QuadPart / 2) {
        D.active = 1;
        D.cam = cam;
        D.body.x = -orient[0]; D.body.y = -orient[1]; D.body.z = -orient[2]; D.body.w = orient[3];   /* conj */
        D.body = qnorm(D.body);
        D.v[0] = D.v[1] = D.v[2] = 0.f;
        D.crash_left = 0.f;
        D.dt_avg = period;
        D.log_t = 0.f;
        D.s_thr = D.s_yaw = D.s_pitch = D.s_roll = 0.f;
        D.was_acro = -1;
        D.last_mode = -1;
        D.cam_out = D.body;
        D.fov_out = *fov / 0.0174533f;
        D.trans_left = 0.f;
        D.shock_trans = 0;
        D.shock_cine = 0;
        D.shock_cine_t = 0.f;
        D.shock_selected_mode = -1;
        D.shock_hold = 2.0f;
        say("drone on at %.1f %.1f %.1f", pos[0], pos[1], pos[2]);
    } else {
        /* the real time since the last call (2 calls per frame: the frame time, then about 0): the drone moves
           exactly as far as the cars did, whatever the frame rate (a mean lagged when it changed: stutter) */
        float gap = (float)(now.QuadPart - D.last.QuadPart) / (float)freq.QuadPart;
        D.dt_avg = clampf(gap, 0.f, 0.05f);
    }
    D.last = now;
    dt = D.dt_avg;
    D.scale = clampf(dt / period, 0.f, 4.f);

    /* inputs: keyboard (DLL, Blur in front), mouse x (the game's look input), pad (XInput, Mode 2) */
    {
        DWORD pid = 0;
        XINPUT_STATE xs;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        thr = yaw = roll = pitch = 0.f;
        if (pid == GetCurrentProcessId()) {
            thr = (float)(key('R') - key('F'));   /* Space takes the photo, Ctrl opens the effects */
            pitch = (float)(key('Z') - key('S'));
            roll = (float)(key('D') - key('Q'));
            yaw = (float)(key('E') - key('A'));
            kt = thr; kp = pitch; kr = roll; ky = yaw;   /* keys only: the follow modes' tuning */
        }
        if (!split_now() && xinput_get && xinput_get(0, &xs) == ERROR_SUCCESS) {   /* split: the pad is the car's */
            thr += stick(xs.Gamepad.sThumbLY);
            yaw += stick(xs.Gamepad.sThumbLX);
            roll += stick(xs.Gamepad.sThumbRX);
            pitch += stick(xs.Gamepad.sThumbRY);
        }
        manual = fabsf(thr) + fabsf(yaw) + fabsf(roll) + fabsf(pitch);   /* keys and sticks (not the mouse) */
        if (pid == GetCurrentProcessId()) yaw += clampf(in[3], -1.f, 1.f);
        thr = clampf(thr, -1.f, 1.f) * set("SignThrottle");
        yaw = clampf(yaw, -1.f, 1.f) * set("SignYaw");
        roll = clampf(roll, -1.f, 1.f) * set("SignRoll");
        pitch = clampf(pitch, -1.f, 1.f) * set("SignPitch");
    }
    {   /* all-or-nothing keys and mouse: first-order smoothing */
        float k = clampf(dt / (set("Smooth") > 0.001f ? set("Smooth") : 0.001f), 0.f, 1.f);
        D.s_thr += (thr - D.s_thr) * k;
        D.s_yaw += (yaw - D.s_yaw) * k;
        D.s_pitch += (pitch - D.s_pitch) * k;
        D.s_roll += (roll - D.s_roll) * k;
        thr = D.s_thr; yaw = D.s_yaw; pitch = D.s_pitch; roll = D.s_roll;
    }
    for (i = 0; i < 5; i++) {
        float a = fabsf(i == 0 ? yaw : i == 1 ? thr : i == 2 ? roll : i == 3 ? pitch : in[3]);
        if (a > D.in_max[i]) D.in_max[i] = a;
    }

    /* follow modes: where the drone should be next to the target car; the thrust and tilt that take it there; the
       same physics below. The flying keys tune the mode instead of flying. */
    mode = auto_on ? auto_mode : M_MANUAL;
    D.glued = 0;
    (void)manual;
    if (mode != D.last_mode || target != D.last_target) {
        say("follow: %s, car %d%s", modes[mode].name, target, target == 0 ? " (player)" : "");
        if (target != D.last_target) trail_reset();
        if (D.last_mode >= 0) D.trans_left = set("Transition");
        D.shock_trans = 0;
        D.shock_cine = 0;
        D.shock_cine_t = 0.f;
        D.shock_selected_mode = -1;
        shock_cine_active = 0;
        shock_selected_mode_g = -1;
        if ((mode == M_ORBIT || mode == M_SPIRAL) && vehicle(target, P, V, F)) D.orbit = atan2f(pos[0] - P[0], pos[2] - P[2]);
        for (i = 0; i < 3; i++) D.hold[i] = pos[i];
        D.last_mode = mode;
        D.last_target = target;
        D.acc_f[0] = D.acc_f[1] = D.acc_f[2] = 0.f;
        D.aim_ok = 0;
        D.was_acro = -1;                   /* back in manual: angle mode takes the heading again */
    }
    if (reset_req) {   /* Delete / Shift + Delete: defaults back, saved; the camera glides to them */
        int k, all = reset_req == 2;
        for (k = 1; k <= NMODES; k++)
            if (all || k == mode) {
                modes[k].dist = modes_default[k].dist; modes[k].height = modes_default[k].height;
                modes[k].side = modes_default[k].side; modes[k].fov = modes_default[k].fov;
            }
        reset_req = 0;
        modes_save();
        if (mode) D.trans_left = set("Transition");
        say("tuning reset: %s", all ? "every mode" : modes[mode].name);
    }
    if (mode) {   /* live tuning; saved once the keys are let go */
        Mode *m = &modes[mode];
        int spin = mode == M_ORBIT || mode == M_SPIRAL;
        if (kt || kp || kr || ky) {
            m->dist = clampf(m->dist - kp * (2.f + m->dist * 0.5f) * dt, 0.f, 300.f);
            m->height = clampf(m->height + kt * (1.f + fabsf(m->height) * 0.5f) * dt, -5.f, 300.f);
            m->side = clampf(m->side + kr * (spin ? 40.f : 6.f) * dt, spin ? -360.f : -100.f, spin ? 360.f : 100.f);
            m->fov = clampf(m->fov + ky * 40.f * dt, 5.f, 150.f);
            modes_dirty = 1;
        } else if (modes_dirty) {
            modes_dirty = 0;
            modes_save();
            say("%s: distance %.1f, height %.1f, offset %.1f, fov %.0f", m->name, m->dist, m->height, m->side, m->fov);
        }
    }
    {   /* power-up camera: a shot of the followed car starts a sequence */
        unsigned o = shunt_new;
        LONG sq = shock_seq;
        shunt_new = 0;
        if (!pu_on || !mode) PU.phase = PU_NONE;
        else if (PU.phase == PU_NONE) {
            if (o && readable((void *)(size_t)o, 0x90) && rd(o) == SHUNT_VTABLE && (int)rd(o + 0x20) == target) {
                PU.phase = PU_SHUNT; PU.obj = o; PU.t = 0.f; PU.ok = 0; PU.firer = target;
                trail_reset();
                say("power-up camera: shunt fired by car %d", target);
            } else if (sq != PU.seen_shock && shock_firer == target && shock_target >= 0 && shock_target != target) {
                PU.phase = PU_SKY; PU.t = 0.f; PU.leader = shock_target;
                D.shock_cine = 1;
                D.shock_cine_t = 0.f;
                D.shock_selected_mode = -1;
                shock_selected_mode_g = -1;
                shock_cine_active = 1;
                say("power-up camera: shock fired by car %d, leader car %d", target, shock_target);
            }
        }
        PU.seen_shock = sq;
    }
    if (PU.phase == PU_SHUNT) {   /* the missile: alive while its vtable is there; over near a car, or gone */
        int alive = readable((void *)(size_t)PU.obj, 0x90) && rd(PU.obj) == SHUNT_VTABLE, k, n, hit = -1;
        float Pk[3], Vk[3], Fk[3], best = 1e12f;
        PU.t += dt;
        if (alive) {
            const float *mm = (const float *)(size_t)(PU.obj + 0x80);
            if (!PU.ok && vehicle(PU.firer, Pk, Vk, Fk)) for (i = 0; i < 3; i++) PU.Sv[i] = Vk[i];
            else if (PU.ok && dt > 1e-4f)
                for (i = 0; i < 3; i++) PU.Sv[i] += ((mm[i] - PU.S[i]) / dt - PU.Sv[i]) * clampf(dt / 0.1f, 0.f, 1.f);
            for (i = 0; i < 3; i++) PU.S[i] = mm[i];
            PU.ok = 1;
        }
        n = vehicle(0, Pk, Vk, Fk);
        for (k = 0; k < n; k++) {
            float d2;
            if (k == PU.firer || !vehicle(k, Pk, Vk, Fk)) continue;
            d2 = (Pk[0] - PU.S[0]) * (Pk[0] - PU.S[0]) + (Pk[1] - PU.S[1]) * (Pk[1] - PU.S[1]) + (Pk[2] - PU.S[2]) * (Pk[2] - PU.S[2]);
            if (d2 < best) { best = d2; hit = k; }
        }
        if (!PU.ok || !alive || PU.t > 15.f || (PU.t > 0.3f && best < 16.f)) {
            if (PU.ok && hit >= 0 && best < 900.f) target = hit;   /* the car it hit: nearest within 30 m */
            say("power-up camera: shunt over (%s), now car %d", alive ? "next to a car" : "gone", target);
            PU.phase = PU_NONE;
            trail_reset();
            D.trans_left = set("Transition");
        } else shunt_live = 1;
    }
    if (shunt_live) {   /* the missile is followed like a car, in chase */
        float h;
        for (i = 0; i < 3; i++) { P[i] = PU.S[i]; V[i] = PU.Sv[i]; F[i] = PU.Sv[i]; }
        h = sqrtf(F[0] * F[0] + F[1] * F[1] + F[2] * F[2]);
        if (h > 1.f) for (i = 0; i < 3; i++) F[i] /= h; else { F[0] = 0.f; F[1] = 0.f; F[2] = 1.f; }
        mode = M_CHASE;
        sm = modes[M_CHASE];
        sm.dist = set("ShuntDist"); sm.height = set("ShuntHeight"); sm.side = 0.f;
    }
    if (mode && !shunt_live) pos_watch(target);
    if (mode && (shunt_live || vehicle(target, P, V, F))) {
        const Mode *m = shunt_live ? &sm : &modes[mode];
        {   /* close-ups (2026-11-28, "slight offsets on the bodywork"): the car moves by whole physics steps (0, 1 or 2
               per frame), the camera moved by real time: a few cm of shake between them. The camera now carries the
               car's real move each step and only its own offset is smoothed. */
            int src = shunt_live ? -2 : target;
            if (D.prev_ok && D.prev_src == src) {
                float d2 = 0.f;
                for (i = 0; i < 3; i++) { carry[i] = P[i] - D.prevP[i]; d2 += carry[i] * carry[i]; }
                carried = d2 < 30.f * 30.f;   /* not across a reset */
            }
            for (i = 0; i < 3; i++) D.prevP[i] = P[i];
            D.prev_ok = 1; D.prev_src = src;
            if (!carried) for (i = 0; i < 3; i++) carry[i] = V[i] * dt;
        }
        float Dp[3], T[3], th, maxh, mag, L[3], u[3], fw[3], r[3], tdir[3];
        autop = 1;
        trail_add(P);
        for (i = 0; i < 3; i++) Q[i] = P[i];
        if (mode == M_CHASE || mode == M_LOW || mode == M_SIDE || mode == M_TOP || mode == M_DUEL) {
            if (!trail_back(P, m->dist, Dp, tdir))
                for (i = 0; i < 3; i++) { Dp[i] = P[i] - F[i] * m->dist; tdir[i] = F[i]; }
            {   /* offset: to the right of the path */
                float hl = sqrtf(tdir[0] * tdir[0] + tdir[2] * tdir[2]);
                if (hl > 1e-3f) { Dp[0] += tdir[2] / hl * m->side; Dp[2] -= tdir[0] / hl * m->side; }
            }
            Dp[1] += m->height;
            if (mode == M_DUEL) {   /* nearest other car within 150 m: the camera frames both */
                float best = 150.f * 150.f, Pk[3], Vk[3], Fk[3];
                int k, n = vehicle(0, Pk, Vk, Fk);
                for (k = 0; k < n; k++) {
                    float d2;
                    if (k == target || !vehicle(k, Pk, Vk, Fk)) continue;
                    d2 = (Pk[0] - P[0]) * (Pk[0] - P[0]) + (Pk[1] - P[1]) * (Pk[1] - P[1]) + (Pk[2] - P[2]) * (Pk[2] - P[2]);
                    if (d2 < best) { best = d2; for (i = 0; i < 3; i++) Q[i] = Pk[i]; }
                }
            }
        } else if (mode == M_ONBOARD && car_axes(target, D.car_r, D.car_u, D.car_f)) {
            /* bumper camera: no flight, the spot is written on the car itself (its own axes: slopes and roll) */
            for (i = 0; i < 3; i++)
                Dp[i] = D.glue_pos[i] = P[i] + D.car_f[i] * m->dist + D.car_u[i] * m->height + D.car_r[i] * m->side;
            D.glued = 1;
        } else if (mode == M_FRONT || mode == M_ONBOARD) {
            for (i = 0; i < 3; i++) Dp[i] = P[i] + F[i] * m->dist;
            Dp[0] += F[2] * m->side; Dp[2] -= F[0] * m->side;
            Dp[1] += m->height;
        } else if (mode == M_WATCH) {
            for (i = 0; i < 3; i++) Dp[i] = D.hold[i];
        } else {   /* orbit, spiral */
            float rad = m->dist, h = m->height;
            D.orbit += m->side * 0.0174533f * dt;
            if (mode == M_SPIRAL) { rad *= 1.f + 0.3f * cosf(D.orbit * 0.5f); h *= 1.f + 0.6f * sinf(D.orbit * 0.7f); }
            Dp[0] = P[0] + sinf(D.orbit) * rad;
            Dp[2] = P[2] + cosf(D.orbit) * rad;
            Dp[1] = P[1] + h;
        }
        {   /* critically damped spring to the spot, the car's speed as the rest speed (watch: still) */
            float w = shunt_live ? 2.f * set("Stiffness") : set("Stiffness"), k = clampf(dt / 0.3f, 0.f, 1.f);
            for (i = 0; i < 3; i++) {
                D.kin_a[i] = w * w * (Dp[i] - pos[i]) + 2.f * w * ((mode == M_WATCH ? 0.f : V[i]) - D.v[i]);
                D.acc_f[i] += (D.kin_a[i] - D.acc_f[i]) * k;
                T[i] = D.acc_f[i];
            }
        }
        T[1] += g;                         /* the lean a drone would need for that acceleration, capped */
        if (T[1] < 0.3f * g) T[1] = 0.3f * g;
        th = sqrtf(T[0] * T[0] + T[2] * T[2]);
        maxh = T[1] * tanf(set("FollowTilt") * 0.0174533f);
        if (th > maxh) { T[0] *= maxh / th; T[2] *= maxh / th; }
        mag = sqrtf(T[0] * T[0] + T[1] * T[1] + T[2] * T[2]);
        for (i = 0; i < 3; i++) u[i] = T[i] / mag;
        L[0] = P[0] - pos[0]; L[1] = 0.f; L[2] = P[2] - pos[2];   /* nose towards the car */
        if (mode == M_ONBOARD || L[0] * L[0] + L[2] * L[2] < 1.f) { L[0] = F[0]; L[2] = F[2]; }
        th = L[0] * u[0] + L[1] * u[1] + L[2] * u[2];
        for (i = 0; i < 3; i++) fw[i] = L[i] - u[i] * th;
        unit(fw);
        cross(u, fw, r);
        unit(r);
        cross(r, u, fw);
        D.body = qease(D.body, qbasis(r, u, fw), clampf(set("AutoLevel") * dt, 0.f, 1.f));
        D.crash_left = 0.f;
    }

    if (autop) ;
    else if (acro != D.was_acro) {          /* heading of the body's forward axis (local z) when angle mode takes over */
        static const float Z[3] = {0.f, 0.f, 1.f};
        float fwd[3];
        qrot(D.body, Z, fwd);
        D.heading = atan2f(fwd[0], fwd[2]);
        D.was_acro = acro;
        say("mode %s", acro ? "acro" : "angle");
    }
    if (autop) ;
    else if (acro) {   /* body rates, local axes (x pitch, z roll, y yaw) */
        D.body = qmul(D.body, qaxis(1.f, 0.f, 0.f, pitch * set("PitchRate") * 0.0174533f * dt));
        D.body = qmul(D.body, qaxis(0.f, 0.f, 1.f, -roll * set("RollRate") * 0.0174533f * dt));
        D.body = qmul(D.body, qaxis(0.f, 1.f, 0.f, yaw * set("YawRate") * 0.0174533f * dt));
    } else {      /* angle: heading turns at YawRate, tilt asked by the sticks, body eases towards it */
        float a = set("MaxAngle") * 0.0174533f, k = clampf(set("Level") * dt, 0.f, 1.f), d;
        Quat t;
        D.heading += yaw * set("YawRate") * 0.0174533f * dt;
        t = qmul(qaxis(0.f, 1.f, 0.f, D.heading), qaxis(1.f, 0.f, 0.f, clampf(pitch, -1.f, 1.f) * a));
        t = qmul(t, qaxis(0.f, 0.f, 1.f, -clampf(roll, -1.f, 1.f) * a));
        d = D.body.x * t.x + D.body.y * t.y + D.body.z * t.z + D.body.w * t.w;
        if (d < 0.f) { t.x = -t.x; t.y = -t.y; t.z = -t.z; t.w = -t.w; }
        D.body.x += (t.x - D.body.x) * k; D.body.y += (t.y - D.body.y) * k;
        D.body.z += (t.z - D.body.z) * k; D.body.w += (t.w - D.body.w) * k;
    }
    D.body = qnorm(D.body);

    /* thrust along the body up axis: centred stick = hover */
    if (autop) ;
    else if (D.crash_left > 0.f) { D.crash_left -= dt; thrust = 0.f; }
    else thrust = g * (thr >= 0.f ? 1.f + (set("ThrustToWeight") - 1.f) * thr : 1.f + thr);
    D.follow = autop && !D.glued;
    if (autop)   /* follow: the spring moves it */
        for (i = 0; i < 3; i++) D.v[i] = clampf(D.v[i] + D.kin_a[i] * dt, -150.f, 150.f);
    else {
        qrot(D.body, Y, up);
        for (i = 0; i < 3; i++) D.v[i] += (up[i] * thrust - D.v[i] * set("Drag")) * dt;
        D.v[1] -= g * dt;
    }

    /* camera = body tilted up, wide angle; velocity in game-step units (the game integrates with its own period) */
    if (autop) {   /* camera on the car (a little ahead; duel: between the two cars; onboard: where it goes), rolled
                      with part of the drone's bank */
        static const float X[3] = {1.f, 0.f, 0.f};
        float f3[3], r3[3], u3[3], br[3];
        if (D.glued) { for (i = 0; i < 3; i++) f3[i] = D.car_f[i]; }
        else {
            float k = clampf(dt / 0.1f, 0.f, 1.f);
            for (i = 0; i < 3; i++) {   /* follows at the car's speed, eases out its jumps: no lag, no steps */
                float raw = (P[i] + Q[i]) * 0.5f + V[i] * 0.15f, pred = D.aim[i] + carry[i];
                D.aim[i] = D.aim_ok ? pred + (raw - pred) * k : raw;
                f3[i] = D.aim[i] - pos[i];
            }
            D.aim_ok = 1;
            f3[1] += 0.5f;
        }
        unit(f3);
        cross(Y, f3, r3);
        unit(r3);
        cross(f3, r3, u3);
        qrot(D.body, X, br);
        if (D.glued)   /* the car's own frame, a touch down */
            cq = qmul(qbasis(D.car_r, D.car_u, D.car_f), qaxis(1.f, 0.f, 0.f, 0.06f));
        else
            cq = qmul(qbasis(r3, u3, f3), qaxis(0.f, 0.f, 1.f, asinf(clampf(br[1], -1.f, 1.f)) * set("BankCam") * set("SignBank")));
        cq = qnorm(cq);
    } else {
        tilt = set(acro ? "CamTilt" : "CamTiltAngle") * set("SignTilt") * 0.0174533f;
        cq = qnorm(qmul(D.body, qaxis(1.f, 0.f, 0.f, -tilt)));
    }
    if (PU.phase == PU_SKY) {   /* shock: look up, then cut behind the leader, still looking up; the transition
                                   below brings the camera down onto it */
        static const float Z[3] = {0.f, 0.f, 1.f};
        float fw[3], Pl[3], Vl[3], Fl[3];
        PU.t += dt;
        D.shock_cine = 1;
        qrot(D.cam_out, Z, fw);
        cq = qease(D.cam_out, sky_look(fw, set("SkyPitch")), clampf(6.f * dt, 0.f, 1.f));
        if (PU.t >= set("SkyTime")) {
            if (vehicle(PU.leader, Pl, Vl, Fl)) {
                const Mode *mc = &modes[M_CHASE];
                float h = sqrtf(Fl[0] * Fl[0] + Fl[2] * Fl[2]);
                if (h < 1e-3f) { Fl[0] = 0.f; Fl[2] = 1.f; h = 1.f; }
                /* store start and target positions instead of teleporting */
                for (i = 0; i < 3; i++) D.shock_start[i] = pos[i];
                D.shock_target[0] = Pl[0] - Fl[0] / h * mc->dist;
                D.shock_target[2] = Pl[2] - Fl[2] / h * mc->dist;
                D.shock_target[1] = Pl[1] + mc->height;
                for (i = 0; i < 3; i++) { D.v[i] = Vl[i]; D.acc_f[i] = 0.f; carry[i] = 0.f; }
                target = PU.leader;
                auto_mode = M_CHASE;
                D.last_target = target; D.last_mode = M_CHASE;
                trail_reset();
                D.aim_ok = 0; D.prev_ok = 0;
                cq = sky_look(Fl, set("SkyPitch"));
                /* do not overwrite D.cam_out: let the transition block ease from sky to target */
                D.trans_left = 0.f;   /* pause transition during sky_hold */
                D.shock_trans = 0;
                D.shock_cine = 2;     /* sky_hold */
                D.shock_cine_t = 0.f;
                say("power-up camera: behind the leader, car %d", target);
            } else {
                D.shock_trans = 0;
                D.shock_cine = 0;
                shock_cine_active = 0;
            }
            PU.phase = PU_NONE;
        }
    }
    /* shock cinematic state machine */
    if (D.shock_cine == 2) {   /* sky_hold: keep looking up briefly */
        D.shock_cine_t += dt;
        cq = D.cam_out;   /* stay looking up, no change */
        if (D.shock_cine_t >= 0.2f) {   /* Mission 51: shortened sky_hold */
            D.shock_cine = 3;
            D.shock_cine_t = 0.f;
            D.trans_left = set("SkyDown");
            D.shock_trans = 1;
        }
    }
    if (D.shock_cine == 3 && D.trans_left <= 0.f) {   /* return done -> leader_hold */
        D.shock_cine = 4;
        D.shock_cine_t = 0.f;
        D.shock_hold = 2.0f;
    }
    if (D.shock_cine == 4) {   /* leader_hold: stay behind leader for 2 s */
        float Pl[3], Vl[3], Fl[3];
        D.shock_cine_t += dt;
        /* keep tracking the leader position */
        if (vehicle(target, Pl, Vl, Fl)) {
            const Mode *mc = &modes[M_CHASE];
            float h = sqrtf(Fl[0]*Fl[0] + Fl[2]*Fl[2]);
            if (h < 1e-3f) { Fl[0] = 0.f; Fl[2] = 1.f; h = 1.f; }
            pos[0] = Pl[0] - Fl[0] / h * mc->dist;
            pos[1] = Pl[1] + mc->height;
            pos[2] = Pl[2] - Fl[2] / h * mc->dist;
        }
        if (D.shock_cine_t >= D.shock_hold) {
            D.shock_cine = 5;
            D.shock_cine_t = 0.f;
            D.trans_left = set("Transition");
            /* apply selected mode if any */
            if (shock_selected_mode_g >= 0 && shock_selected_mode_g <= NMODES) {
                auto_mode = shock_selected_mode_g;
                auto_on = 1;
                D.shock_selected_mode = shock_selected_mode_g;
            }
        }
    }
    if (D.shock_cine == 5) {   /* final_transition: return to normal or selected mode */
        if (D.trans_left <= 0.f) {
            D.shock_cine = 0;
            D.shock_trans = 0;
            shock_cine_active = 0;
            D.shock_selected_mode = -1;
            shock_selected_mode_g = -1;
        }
    }
    {   /* transition: from the camera / zoom of the last step towards the new ones, reached when it ends */
        float fv = autop ? modes[mode].fov : set("DroneFov");
        if (D.trans_left > 0.f) {
            float k = clampf(2.f * dt / D.trans_left, 0.f, 1.f);   /* twice the linear share: fast start, soft end */
            if (D.shock_trans) {
                for (i = 0; i < 3; i++) pos[i] = D.shock_start[i] + (D.shock_target[i] - D.shock_start[i]) * k;
            }
            cq = qease(D.cam_out, cq, k);
            fv = D.fov_out + (fv - D.fov_out) * k;
            D.trans_left -= dt;
            if (D.trans_left <= 0.f) D.shock_trans = 0;
        }
        D.cam_out = cq;
        D.fov_out = fv;
        *fov = fv * 0.0174533f;
    }
    orient[0] = orient2[0] = -cq.x; orient[1] = orient2[1] = -cq.y;   /* the game's convention: conj */
    orient[2] = orient2[2] = -cq.z; orient[3] = orient2[3] = cq.w;
    if (D.glued && !D.shock_trans && D.shock_cine == 0) {   /* on the car, its speed; arriving from another mode: glide to the spot */
        float k = D.trans_left > 0.f ? clampf(dt / D.trans_left, 0.f, 1.f) : 1.f;
        for (i = 0; i < 3; i++) { pos[i] += (D.glue_pos[i] - pos[i]) * k; D.v[i] = V[i]; }
    }
    if (D.follow && set("FollowCollision") == 0.f && !D.shock_trans && D.shock_cine == 0) {
        /* through the walls: the DLL moves the camera itself. The game only moves it when it finds ground under the
           new point; inside the scenery it found none, the camera froze then jumped (log 2026-11-27: 720-795 km/h at
           a fixed height). The game gets no velocity, so its own move and contacts do nothing. */
        if (mode != M_WATCH)   /* the car's (missile's) real move + the camera's own smoothed offset */
            for (i = 0; i < 3; i++) { pos[i] += carry[i] + (D.v[i] - V[i]) * dt; vel[i] = D.pre_v[i] = 0.f; }
        else
            for (i = 0; i < 3; i++) { pos[i] += D.v[i] * dt; vel[i] = D.pre_v[i] = 0.f; }
    } else
        for (i = 0; i < 3; i++) vel[i] = D.pre_v[i] = D.v[i] * D.scale;

    D.log_t += dt;
    if (D.log_t > 2.f) {
        float sp = sqrtf(D.v[0] * D.v[0] + D.v[1] * D.v[1] + D.v[2] * D.v[2]);
        say("drone %.0f km/h  y %.1f  thr %.2f  dt %.4f  max yaw %.2f thr %.2f roll %.2f pitch %.2f mouse %.2f",
            sp * 3.6f, pos[1], thr, dt, D.in_max[0], D.in_max[1], D.in_max[2], D.in_max[3], D.in_max[4]);
        if (pos_calls) {
            say("  car %d position changes / 2 s: +130 %d, +F0 %d, +1CC %d, +5B0 %d (camera steps %d)", target,
                pos_changes[0], pos_changes[1], pos_changes[2], pos_changes[3], pos_calls);
            pos_calls = pos_changes[0] = pos_changes[1] = pos_changes[2] = pos_changes[3] = 0;
        }
        D.log_t = 0.f;
        for (i = 0; i < 5; i++) D.in_max[i] = 0.f;
    }
}

static void __cdecl drone_post(unsigned cam)
{
    float *vel = (float *)(size_t)(cam + 0xD8);
    float dv[3], hit;
    int i;
    if (!drone_on || !D.active || D.cam != cam || D.glued) return;   /* onboard: no bounce, no crash */
    if (D.scale < 1e-4f) return;           /* a step of no time: nothing moved */
    if (D.follow) {   /* follow: through the walls (the level's push undone) or sliding along them; never a crash */
        if (set("FollowCollision") == 0.f) for (i = 0; i < 3; i++) vel[i] = D.pre_v[i];
        else for (i = 0; i < 3; i++) D.v[i] = vel[i] / D.scale;
        return;
    }
    for (i = 0; i < 3; i++) dv[i] = (vel[i] - D.pre_v[i]) / D.scale;   /* what the level took off, real units */
    hit = sqrtf(dv[0] * dv[0] + dv[1] * dv[1] + dv[2] * dv[2]);
    if (hit < 0.01f) return;
    for (i = 0; i < 3; i++) D.v[i] += dv[i] * (1.f + set("Bounce"));
    if (hit > set("CrashSpeed") && D.crash_left <= 0.f) {
        D.crash_left = set("CrashTime");
        say("crash: %.0f km/h lost", hit * 3.6f);
    }
    for (i = 0; i < 3; i++) vel[i] = D.v[i] * D.scale;
}

/* hook A at 0x4119F2 replaces "call 0x410D40" (UpdatePhantom, ecx = edi already); hook B at 0x411A13 replaces
   "movss xmm3, [ebp+8]". Every register is kept. */
static __declspec(naked) void stub_pre(void)
{
    __asm {
        pushad
        pushfd
        sub esp, 128
        movups [esp], xmm0
        movups [esp + 16], xmm1
        movups [esp + 32], xmm2
        movups [esp + 48], xmm3
        movups [esp + 64], xmm4
        movups [esp + 80], xmm5
        movups [esp + 96], xmm6
        movups [esp + 112], xmm7
        push dword ptr [ebp + 8]
        push edi
        call drone_pre
        add esp, 8
        movups xmm0, [esp]
        movups xmm1, [esp + 16]
        movups xmm2, [esp + 32]
        movups xmm3, [esp + 48]
        movups xmm4, [esp + 64]
        movups xmm5, [esp + 80]
        movups xmm6, [esp + 96]
        movups xmm7, [esp + 112]
        add esp, 128
        popfd
        popad
        mov ecx, edi
        mov eax, 0x410D40
        call eax
        ret
    }
}

static __declspec(naked) void stub_post(void)
{
    __asm {
        pushad
        pushfd
        sub esp, 128
        movups [esp], xmm0
        movups [esp + 16], xmm1
        movups [esp + 32], xmm2
        movups [esp + 48], xmm3
        movups [esp + 64], xmm4
        movups [esp + 80], xmm5
        movups [esp + 96], xmm6
        movups [esp + 112], xmm7
        push edi
        call drone_post
        add esp, 4
        movups xmm0, [esp]
        movups xmm1, [esp + 16]
        movups xmm2, [esp + 32]
        movups xmm3, [esp + 48]
        movups xmm4, [esp + 64]
        movups xmm5, [esp + 80]
        movups xmm6, [esp + 96]
        movups xmm7, [esp + 112]
        add esp, 128
        popfd
        popad
        movss xmm3, dword ptr [ebp + 8]
        ret
    }
}

static const unsigned char ORIG_PRE[5] = {0xE8, 0x49, 0xF3, 0xFF, 0xFF};
static const unsigned char ORIG_POST[5] = {0xF3, 0x0F, 0x10, 0x5D, 0x08};

static int patch_call(unsigned addr, const unsigned char *orig, int len, void *dest)
{
    unsigned char *site = (unsigned char *)(size_t)addr;
    DWORD old;
    int i;
    if (IsBadReadPtr(site, len) || memcmp(site, orig, len)) { say("bytes at 0x%X not the expected ones: NOT patched", addr); return 0; }
    if (!VirtualProtect(site, len, PAGE_EXECUTE_READWRITE, &old)) { say("VirtualProtect failed at 0x%X", addr); return 0; }
    if (len == 5 && ((size_t)site & 7) <= 3) {   /* one aligned 8-byte write: never half an instruction */
        volatile LONGLONG *blk = (volatile LONGLONG *)((size_t)site & ~(size_t)7);
        unsigned char nb[8];
        LONGLONG cur = *blk, neu;
        int o = (int)((size_t)site & 7);
        memcpy(nb, (const void *)blk, 8);
        nb[o] = 0xE8;
        *(int *)(nb + o + 1) = (int)((unsigned char *)dest - (site + 5));
        memcpy(&neu, nb, 8);
        InterlockedCompareExchange64(blk, neu, cur);
    } else {
        site[0] = 0xE8;
        *(int *)(site + 1) = (int)((unsigned char *)dest - (site + 5));
        for (i = 5; i < len; i++) site[i] = 0x90;
    }
    VirtualProtect(site, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, len);
    say("patched 0x%X (%d bytes)", addr, len);
    return 1;
}

static int patch_ptr(unsigned addr, unsigned orig, void *dest)   /* a vtable slot */
{
    unsigned *slot = (unsigned *)(size_t)addr;
    DWORD old;
    if (IsBadReadPtr(slot, 4) || *slot != orig) { say("slot 0x%X not the expected one: NOT patched", addr); return 0; }
    if (!VirtualProtect(slot, 4, PAGE_READWRITE, &old)) { say("VirtualProtect failed at 0x%X", addr); return 0; }
    *slot = (unsigned)(size_t)dest;
    VirtualProtect(slot, 4, old, &old);
    return 1;
}
static void split_install(void)
{
    static const unsigned char GI_ORIG[16] = {0x53, 0x55, 0x56, 0x8B, 0xF1, 0x8B, 0x5E, 0x10,
                                              0x57, 0x85, 0xDB, 0x7E, 0x1C, 0x33, 0xFF, 0x90};
    unsigned char *site = (unsigned char *)0x8435A0;
    DWORD old;
    if (IsBadReadPtr(site, 16) || memcmp(site, GI_ORIG, 16)) { say("GameInput::Update not the expected bytes: no split controls"); return; }
    if (!patch_ptr(0xEADDDC, 0x843C90, leaf_button)) return;
    if (!patch_ptr(0xEADDEC, 0x843D50, leaf_axis)) { patch_ptr(0xEADDDC, (unsigned)(size_t)leaf_button, (void *)0x843C90); return; }
    if (!VirtualProtect(site, 8, PAGE_EXECUTE_READWRITE, &old)) { say("VirtualProtect failed at GameInput::Update"); return; }
    {   /* the game thread runs this function: one aligned 8-byte write (jmp rel32 + the 3 next bytes kept) */
        unsigned char nb[8];
        LONGLONG cur = *(volatile LONGLONG *)site, neu;
        memcpy(nb, site, 8);
        nb[0] = 0xE9;
        *(int *)(nb + 1) = (int)((unsigned char *)stub_gi - (site + 5));
        memcpy(&neu, nb, 8);
        InterlockedCompareExchange64((volatile LONGLONG *)site, neu, cur);
    }
    VirtualProtect(site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    say("split controls ready (PadDrivesCar=%g): in the drone, pad = car, keyboard + mouse = drone", set("PadDrivesCar"));
}

static void powerup_install(void)
{
    static const unsigned sites[3] = {0xBAB174u, 0xBAB1C0u, 0xBADD6Du};
    int i, n = 0;
    for (i = 0; i < 3; i++) {
        unsigned char orig[5];
        orig[0] = 0xE8;
        *(int *)(orig + 1) = (int)(0xBAA530u - (sites[i] + 5));
        n += patch_call(sites[i], orig, 5, stub_shock);
    }
    n += patch_ptr(0xEE1524u, 0xBEB690u, stub_shunt);
    say("power-up camera %s (key %d)", n == 4 ? "ready" : "NOT complete", (int)set("PowerKey"));
}

static void drone_hooks(void)   /* once, on first use */
{
    static int done;
    if (done || set("Hooks") == 0.f) return;
    done = 1;
    if (!patch_call(0x4119F2, ORIG_PRE, 5, stub_pre) || !patch_call(0x411A13, ORIG_POST, 5, stub_post)) return;
    if (set("PadDrivesCar") != 0.f) split_install();
}

static int built(const Var *v)   /* object constructed (vtable is set last) and it is the variable we expect */
{
    const unsigned *o = (const unsigned *)(size_t)v->obj;
    return !IsBadReadPtr(o, 0x38) && o[0] == v->vtable && !IsBadReadPtr((void *)(size_t)o[3], 1)
        && !strcmp((const char *)(size_t)o[3], v->name);
}

static DWORD WINAPI worker(LPVOID p)
{
    unsigned i, tries;
    int key = (int)set("DroneKey"), mkey = (int)set("ModeKey"), was_down = 0, was_mdown = 0;
    int tkey = (int)set("TargetKey"), akey = (int)set("AutoKey"), was_t = 0, was_a = 0, was_digit[10] = {0};
    int rkey = (int)set("ResetKey"), was_r = 0, pkey = (int)set("PowerKey"), was_p = 0;
    int ukey = (int)set("UpKey"), dkey = (int)set("DownKey"), lkey = (int)set("LeaderKey"), was_u = 0, was_d = 0, was_l = 0;
    (void)p;
    for (tries = 0; tries < 600; tries++) {   /* up to 60 s: the exe's static constructors may not have run yet */
        for (i = 0; i < NVARS && built(&vars[i]); i++) ;
        if (i == NVARS) break;
        Sleep(100);
    }
    if (tries == 600) { say("variables not found (other Blur.exe?): nothing written, no drone"); return 0; }
    Sleep(500);
    for (i = 0; i < NVARS; i++) {
        if (vars[i].vtable == BOOL_VTABLE) {
            unsigned char *b = (unsigned char *)(size_t)(vars[i].obj + 0x24);
            say("%-14s %8d -> %8d", vars[i].key, *b, vars[i].value != 0.f);
            *b = vars[i].value != 0.f;
        } else {
            float *val = (float *)(size_t)(vars[i].obj + 0x24);
            say("%-14s %8.2f -> %8.2f", vars[i].key, *val, vars[i].value);
            *val = vars[i].value;
        }
    }
    /* 2026-11-28: the first run in the real install (AMAX online modules) stopped in the menus 22 s after the start
       (abort, MSVCR90, never seen before) with every hook set at load. The code hooks are now set only when used:
       G (drone: camera hooks, split controls), J (power-up camera); until then only the variables above. Hooks=0 in
       photocam.txt: never any code hook (variables only). */
    if (set("Drone") != 0.f) drone_hooks();
    say("menu photo: %s; key %d = race <-> drone", set("Drone") != 0.f ? "drone" : "normal", key);
    for (;;) {
        DWORD pid = 0;
        int down, mdown, front, photo;
        LARGE_INTEGER now;
        static LONGLONG armed;
        Sleep(30);
        QueryPerformanceCounter(&now);
        photo = now.QuadPart - photo_seen < freq.QuadPart / 2;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        front = pid == GetCurrentProcessId();
        down = front && (GetAsyncKeyState(key) & 0x8000);
        mdown = front && (GetAsyncKeyState(mkey) & 0x8000);
        if (down && !was_down) drone_hooks();
        if (down && !was_down && !photo) {        /* the plugin opens the photo mode: it will be the drone */
            drone_on = 1;
            armed = now.QuadPart;
            say("drone armed");
        }
        if (!photo && drone_on != (set("Drone") != 0.f) && now.QuadPart - armed > 3 * freq.QuadPart)
            drone_on = set("Drone") != 0.f;      /* photo mode closed: the menu's photo mode is back to normal */
        if (mdown && !was_mdown) acro = !acro;
        {   /* photo mode open only. T: next car of the race list; Y: follow modes on / off; 1..9, 0: mode */
            int t = front && photo && (GetAsyncKeyState(tkey) & 0x8000), a = front && photo && (GetAsyncKeyState(akey) & 0x8000);
            float P[3], V[3], F[3];
            int n, k;
            if (t && !was_t) { target = 0; if (pu_on) { pu_on = 0; say("power-up camera off (car change)"); } }   /* T: own car */
            {   /* J: power-up camera on / off */
                int pp = front && photo && (GetAsyncKeyState(pkey) & 0x8000);
                if (pp && !was_p) {
                    static int installed;
                    if (!installed && set("Hooks") != 0.f) { installed = 1; powerup_install(); }
                    if (!pu_on) { pu_on = 1; say("power-up camera on"); }
                    else { say("power-up camera already on (idempotent)"); }   /* feedback: J pressed but already active */
                }
                was_p = pp;
            }
            {   /* O / L: the car one place ahead / behind in the race; P: the leader */
                int u = front && photo && (GetAsyncKeyState(ukey) & 0x8000), dn = front && photo && (GetAsyncKeyState(dkey) & 0x8000);
                int l = front && photo && (GetAsyncKeyState(lkey) & 0x8000), order[20], m;
                if ((u && !was_u) || (dn && !was_d) || (l && !was_l)) {
                    if ((m = race_order(order)) > 0) {
                        int pl = 0;
                        while (pl < m && order[pl] != target) pl++;
                        if (pl == m) pl = 0;
                        if (l && !was_l) pl = 0;
                        else if (u && !was_u) pl = pl > 0 ? pl - 1 : 0;
                        else pl = pl < m - 1 ? pl + 1 : m - 1;
                        target = order[pl];
                        say("race order: place %d = car %d", pl + 1, target);
                        if (pu_on) { pu_on = 0; say("power-up camera off (car change)"); }
                    } else if ((n = vehicle(0, P, V, F)) > 0) {            /* no race order: list order */
                        if (l && !was_l) target = 0;
                        else target = (target + ((u && !was_u) ? n - 1 : 1)) % n;
                        say("no race order (MpResults table empty): list order, car %d", target);
                        if (pu_on) { pu_on = 0; say("power-up camera off (car change)"); }
                    }
                }
                was_u = u; was_d = dn; was_l = l;
            }
            if (a && !was_a) auto_on = !auto_on;
            for (k = 0; k < 10; k++) {
                int d = front && photo && auto_on && (GetAsyncKeyState('0' + k) & 0x8000);
                if (d && !was_digit[k]) auto_mode = k == 0 ? 10 : k;
                was_digit[k] = d;
            }
            if (shock_cine_active) {   /* during shock, 0-9 record the mode for later, without interrupting */
                for (k = 0; k < 10; k++) {
                    int d = front && photo && (GetAsyncKeyState('0' + k) & 0x8000);
                    static int was_shock_digit[10] = {0};
                    if (d && !was_shock_digit[k]) shock_selected_mode_g = (k == 0 ? 10 : k);
                    was_shock_digit[k] = d;
                }
            }
            {
                int rr = front && photo && (GetAsyncKeyState(rkey) & 0x8000);
                if (rr && !was_r) reset_req = (GetAsyncKeyState(VK_SHIFT) & 0x8000) ? 2 : 1;
                was_r = rr;
            }
            was_t = t;
            was_a = a;
        }
        was_down = down;
        was_mdown = mdown;
    }
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        char path[MAX_PATH], *slash;
        SYSTEMTIME st;
        HANDLE t;
        DisableThreadLibraryCalls(h);
        GetModuleFileNameA(h, dir, sizeof dir);
        slash = strrchr(dir, '\\');
        if (slash) slash[1] = 0;
        sprintf_s(path, sizeof path, "%sphotocam.log", dir);
        logfile = _fsopen(path, "a", _SH_DENYNO);
        GetLocalTime(&st);
        say("==== %04d-%02d-%02d %02d:%02d:%02d photocam loaded", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        QueryPerformanceFrequency(&freq);
        load_config();
        memcpy(modes_default, modes, sizeof modes);
        modes_load();
        load_xinput();
        say("pad: %s", xinput_get ? "XInput found" : "no XInput");
        drone_on = set("Drone") != 0.f;
        acro = set("Acro") != 0.f;
        t = CreateThread(NULL, 0, worker, NULL, 0, NULL);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
