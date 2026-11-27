/* photocam.dll - photo camera limits lifted (2026-11-27, Blur_test only; loaded from amax\dlls like b2gravity).
   The photo camera (source: amax/game/Game/AmaxCam/PhotoCamera2.cpp) keeps to a 10 m cylinder around the car
   (RangeRadius), 4 m above the ground (HeightLimit), moves at 12 / 4 m/s. Those are Debug::Float variables, still
   in the shipped Blur.exe, but debug_values.xml is never read (tried 2026-11-27). Each one is a global object:
   +0x00 vtable (Float 0xE83B68), +0x0C name, +0x24 value (read by the camera code, e.g. 0x4103BE for RangeRadius).
   This DLL waits until the game has built them, checks vtable + name (another Blur.exe: nothing written), then
   writes the values of photocam.txt (same folder, "Name=value" lines, # comments). Log: photocam.log. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <share.h>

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
    /* dev key combos (false in the shipped build): F9 debug camera menu (Fly), pad Back + LB fly camera on / off,
       fly camera on keyboard (WASD + mouse, Shift fast, Ctrl slow), F10 freeze, F11 debug menu */
    {"DebugKeyCombos", 0x11AA868u, "GameSys.Debug.KeyCombos",            BOOL_VTABLE,  1.f},
};
#define NVARS (sizeof vars / sizeof vars[0])

/* drone key: the game's own fly-camera toggle (pad Back + LB, 0x40B6E0) flips Camera2.CameraChoice (Debug::Enum
   0x111B378, vtable 0xE66980, value +0x28 = 0x111B3A0) between 1 (game feed) and 806 (Cam2::E_FlyCamera); the switcher
   then calls SetType itself. Same flip on a keyboard key (virtual-key code, Blur window in front only). */
#define CHOICE_OBJ    0x111B378u
#define ENUM_VTABLE   0xE66980u
#define CAM_GAMEFEED  1
#define CAM_FLY       806
static int drone_key = VK_F8;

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
        if (!_stricmp(line, "DroneKey")) drone_key = atoi(eq + 1);
    }
    fclose(f);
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
    (void)p;
    for (tries = 0; tries < 600; tries++) {   /* up to 60 s: the exe's static constructors may not have run yet */
        for (i = 0; i < NVARS && built(&vars[i]); i++) ;
        if (i == NVARS) break;
        Sleep(100);
    }
    if (tries == 600) { say("variables not found (other Blur.exe?): nothing written"); return 0; }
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
    say("drone key: virtual-key %d", drone_key);
    {
        const unsigned *o = (const unsigned *)(size_t)CHOICE_OBJ;
        int was_down = 0;
        if (o[0] != ENUM_VTABLE || strcmp((const char *)(size_t)o[3], "Camera2.CameraChoice")) {
            say("Camera2.CameraChoice not found: no drone key");
            return 0;
        }
        for (;;) {
            DWORD pid = 0;
            int down;
            Sleep(30);
            GetWindowThreadProcessId(GetForegroundWindow(), &pid);
            down = pid == GetCurrentProcessId() && (GetAsyncKeyState(drone_key) & 0x8000);
            if (down && !was_down) {
                volatile int *choice = (volatile int *)(size_t)(CHOICE_OBJ + 0x28);
                *choice = *choice == CAM_FLY ? CAM_GAMEFEED : CAM_FLY;
                say("camera choice -> %d", *choice);
            }
            was_down = down;
        }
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
        load_config();
        t = CreateThread(NULL, 0, worker, NULL, 0, NULL);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
