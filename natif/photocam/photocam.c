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

static void __cdecl drone_pre(unsigned cam, float period)
{
    float *pos = (float *)(size_t)(cam + 0x2C), *orient = (float *)(size_t)(cam + 0x38);
    float *orient2 = (float *)(size_t)(cam + 0x48), *fov = (float *)(size_t)(cam + 0x58);
    const float *in = (const float *)(size_t)(cam + 0xB4);   /* move x, -, z, yaw, pitch, roll, zoom, up */
    float *vel = (float *)(size_t)(cam + 0xD8);
    float thr, yaw, pitch, roll, thrust, up[3], dt, g = set("Gravity");
    static const float Y[3] = {0.f, 1.f, 0.f};
    LARGE_INTEGER now;
    Quat cq;
    int i;
    float tilt;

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
        say("drone on at %.1f %.1f %.1f", pos[0], pos[1], pos[2]);
    } else {
        /* steps come in pairs per frame (TickCount 2): the mean gap between calls is the real step */
        float gap = (float)(now.QuadPart - D.last.QuadPart) / (float)freq.QuadPart;
        D.dt_avg = D.dt_avg * 0.95f + clampf(gap, 0.f, 0.1f) * 0.05f;
    }
    D.last = now;
    dt = clampf(D.dt_avg, 0.002f, 0.05f);
    D.scale = clampf(dt / period, 0.1f, 4.f);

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
            yaw = (float)(key('E') - key('A')) + clampf(in[3], -1.f, 1.f);
        }
        if (xinput_get && xinput_get(0, &xs) == ERROR_SUCCESS) {
            thr += stick(xs.Gamepad.sThumbLY);
            yaw += stick(xs.Gamepad.sThumbLX);
            roll += stick(xs.Gamepad.sThumbRX);
            pitch += stick(xs.Gamepad.sThumbRY);
        }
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

    if (acro != D.was_acro) {          /* heading of the body's forward axis (local z) when angle mode takes over */
        static const float Z[3] = {0.f, 0.f, 1.f};
        float fwd[3];
        qrot(D.body, Z, fwd);
        D.heading = atan2f(fwd[0], fwd[2]);
        D.was_acro = acro;
        say("mode %s", acro ? "acro" : "angle");
    }
    if (acro) {   /* body rates, local axes (x pitch, z roll, y yaw) */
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
    if (D.crash_left > 0.f) { D.crash_left -= dt; thrust = 0.f; }
    else thrust = g * (thr >= 0.f ? 1.f + (set("ThrustToWeight") - 1.f) * thr : 1.f + thr);
    qrot(D.body, Y, up);
    for (i = 0; i < 3; i++) D.v[i] += (up[i] * thrust - D.v[i] * set("Drag")) * dt;
    D.v[1] -= g * dt;

    /* camera = body tilted up, wide angle; velocity in game-step units (the game integrates with its own period) */
    tilt = set(acro ? "CamTilt" : "CamTiltAngle") * set("SignTilt") * 0.0174533f;
    cq = qnorm(qmul(D.body, qaxis(1.f, 0.f, 0.f, -tilt)));
    orient[0] = orient2[0] = -cq.x; orient[1] = orient2[1] = -cq.y;   /* the game's convention: conj */
    orient[2] = orient2[2] = -cq.z; orient[3] = orient2[3] = cq.w;
    *fov = set("DroneFov") * 0.0174533f;
    for (i = 0; i < 3; i++) vel[i] = D.pre_v[i] = D.v[i] * D.scale;

    D.log_t += dt;
    if (D.log_t > 2.f) {
        float sp = sqrtf(D.v[0] * D.v[0] + D.v[1] * D.v[1] + D.v[2] * D.v[2]);
        say("drone %.0f km/h  y %.1f  thr %.2f  dt %.4f  max yaw %.2f thr %.2f roll %.2f pitch %.2f mouse %.2f",
            sp * 3.6f, pos[1], thr, dt, D.in_max[0], D.in_max[1], D.in_max[2], D.in_max[3], D.in_max[4]);
        D.log_t = 0.f;
        for (i = 0; i < 5; i++) D.in_max[i] = 0.f;
    }
}

static void __cdecl drone_post(unsigned cam)
{
    float *vel = (float *)(size_t)(cam + 0xD8);
    float dv[3], hit;
    int i;
    if (!drone_on || !D.active || D.cam != cam) return;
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

static int patch_call(unsigned addr, const unsigned char *orig, int len, void *target)
{
    unsigned char *site = (unsigned char *)(size_t)addr;
    DWORD old;
    int i;
    if (IsBadReadPtr(site, len) || memcmp(site, orig, len)) { say("bytes at 0x%X not the expected ones: NOT patched", addr); return 0; }
    if (!VirtualProtect(site, len, PAGE_EXECUTE_READWRITE, &old)) { say("VirtualProtect failed at 0x%X", addr); return 0; }
    site[0] = 0xE8;
    *(int *)(site + 1) = (int)((unsigned char *)target - (site + 5));
    for (i = 5; i < len; i++) site[i] = 0x90;
    VirtualProtect(site, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, len);
    say("patched 0x%X (%d bytes)", addr, len);
    return 1;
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
    if (!patch_call(0x4119F2, ORIG_PRE, 5, stub_pre)) return 0;
    if (!patch_call(0x411A13, ORIG_POST, 5, stub_post)) return 0;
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
        if (down && !was_down && !photo) {        /* the plugin opens the photo mode: it will be the drone */
            drone_on = 1;
            armed = now.QuadPart;
            say("drone armed");
        }
        if (!photo && drone_on != (set("Drone") != 0.f) && now.QuadPart - armed > 3 * freq.QuadPart)
            drone_on = set("Drone") != 0.f;      /* photo mode closed: the menu's photo mode is back to normal */
        if (mdown && !was_mdown) acro = !acro;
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
        load_xinput();
        say("pad: %s", xinput_get ? "XInput found" : "no XInput");
        drone_on = set("Drone") != 0.f;
        acro = set("Acro") != 0.f;
        t = CreateThread(NULL, 0, worker, NULL, 0, NULL);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
