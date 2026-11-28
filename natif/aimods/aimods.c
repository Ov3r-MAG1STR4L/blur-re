/* aimods.dll - AI racers get mods in custom races with Mods on (LAN pack, 2026-11-28). Loaded from amax\dlls.

   Based on Md's "AI with mods" patch (Blur Map Builder, csharp/src/Bmb.Core/GameTweaks.cs, MIT, Copyright (c) 2026
   MDPRO; see LICENSE_aimods.txt). Md patches Blur REBORN.exe on disk; this DLL applies the same bytes in memory at
   load, after checking the original ones (AMAX's Blur.exe 1.2 has them too, checked 2026-11-28), so Blur.exe stays
   untouched on disk and removing the DLL removes the change.
   - VA 0xBFA102: the AI setup's call to OfflineValues (e8 49 2d fc ff) -> the setup code below.
   - VA 0xDF3B20 (int3 gap, 224 bytes): calls OfflineValues, counts, then for an AI in a race with Mods on gives it
     slot 1 / 2 / 3 mods read from three 20-byte tables (one byte per AI number, so every PC in the race gives each
     AI the same mods) through the game's own loadout calls. Md's slot 1 was a constant (Front Runner) followed by a
     Drifter block that never runs (its test compares the AI number with 0); here those 31 bytes read a slot 1 table.
   Mod numbers (the shipped exe's MultiplayerAbilityType table, 0x10F92xx): 0 IronFist, 1 JumpTheGun, 2 FrontRunner,
   3 Drifter, 4 TitaniumArmour, 5 ShowyFlourish, 6 StableFrame, 7 BatteringRam, 8 DecoyDrop, 9 RoadSweeper (Magnetic
   Field), 10 Scrambler, 11 SplashDamage, 12 ShieldingEfficiency, 13 SafetyNet (Adaptive Shielding), 14
   ShieldedBoosters (Safety Net), 15 ShieldedBay, 16 ECM, 17 VampiricWreck, 18 Bribe, 19 FanFavourite, 20 LaserSight,
   21 SilentRunning, 22 LastGasp, 23 Mastermine. The player's picks (2026-11-28), mods without an activation effect only: slot 1 {2},
   slot 2 {8 9 11 12 13 14}, slot 3 {16 18 23}; tables shuffled with a fixed seed, each mod about as often. Log: aimods.log.
   Also: an AI far from every human erases its held power-up now and then (VLC_Pickups_AI::DropPickups, gated by the
   dev variable Perks.AI.DropWhenOutOfRangeOfHuman, Debug::Bool 0x112C60C, true, read once at 0x47116F): erased, not
   dropped on the track, so no Decoy. Set to false (player 2026-11-28): AI keep their power-ups, use them or drop them
   on the track (EvaluatePickupChange: full health with a repair, a mine...), where Decoy Drop turns them into decoys. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <share.h>

#define CALL_SITE 0xBFA102u
#define SETUP     0xDF3B20u
#define SETUP_LEN 224

static const unsigned char CALL_OLD[5] = {0xE8, 0x49, 0x2D, 0xFC, 0xFF};
static const unsigned char CALL_NEW[5] = {0xE8, 0x19, 0x9A, 0x1F, 0x00};   /* call 0xDF3B20 */

/* Md's setup code (GameTweaks.cs AiModPatches[1] "New"), tables at +0xA0 (slot 2) and +0xB4 (slot 3) */
static const char SETUP_HEX[] =
    "51e82a93dcff59ff05009f250189d82b442418750ac705089f2501000000008b542414837a2801756e803d05e92301017565"
    "ff05049f250183f8137605b81300000083ec0cc704240200000083f8007313c70424030000000fab1d089f2501e8dcb2ffff"
    "0fb690c03bdf00895424040fb690d43bdf008954240889e283e9385152e85a7a63ff89c1e8137b63ff89c1e87c25dcff83c4"
    "0cc3cccccccccccccccc0b080c0c0c0b0b0c0c0c080c0c0c080c080b0b0c1515171517151017101715171717171710101015"
    "cccccccccccccccccccccccccccccccccccccccccccccccc";

/* aimods.txt (next to the dll): Preset=player (default) | md (Md's own picks) | off (no patch). 2026-11-28: the
   player's picks crashed the race start twice (camera lookup for a car's viewport, 0x434E11, after the AI got
   their mods): presets to find the mod at fault without a rebuild */
static const unsigned char MD1[20] = {2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2};
static const unsigned char MD2[20] = {11, 8, 12, 12, 12, 11, 11, 12, 12, 12, 8, 12, 12, 12, 8, 12, 8, 11, 11, 12};
static const unsigned char MD3[20] = {21, 21, 23, 21, 23, 21, 16, 23, 16, 23, 21, 23, 23, 23, 23, 23, 16, 16, 16, 21};
/* only mods without an activation special effect (2026-11-28): 3 race crashes (0x434E11, camera of the car's
   viewport, null for an AI) on cars 8, 16, 4 that had Battering Ram / Titanium Armour / Stable Frame in slot 1;
   OnActivateSpecialFX (multiplayer.bin) shows Local / Internal effects drawn in the activating car's view.
   Left out: IronFist, StableFrame, BatteringRam, TitaniumArmour, Scrambler, ShieldedBay, LastGasp, SilentRunning,
   VampiricWreck (and JumpTheGun) */
static const unsigned char SLOT1[20] = {2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2};
static const unsigned char SLOT2[20] = {11, 9, 14, 13, 8, 12, 13, 9, 14, 8, 11, 12, 14, 11, 13, 9, 12, 8, 9, 12};
static const unsigned char SLOT3[20] = {23, 18, 16, 16, 23, 18, 16, 18, 23, 18, 23, 16, 16, 18, 23, 18, 16, 23, 23, 18};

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

#define BOOL_VTABLE 0xE83B80u
#define DROP_VAR    0x112C60Cu

static DWORD WINAPI keep_pickups(LPVOID p)   /* wait for the game's static constructors, then the variable to false */
{
    const unsigned *o = (const unsigned *)(size_t)DROP_VAR;
    int tries;
    (void)p;
    for (tries = 0; tries < 600; tries++) {
        if (!IsBadReadPtr(o, 0x28) && o[0] == BOOL_VTABLE && !IsBadReadPtr((void *)(size_t)o[3], 1)
            && !strcmp((const char *)(size_t)o[3], "Perks.AI.DropWhenOutOfRangeOfHuman")) {
            unsigned char *v = (unsigned char *)(size_t)(DROP_VAR + 0x24);
            say("Perks.AI.DropWhenOutOfRangeOfHuman %d -> 0 (AI no longer erase their power-ups)", *v);
            *v = 0;
            return 0;
        }
        Sleep(100);
    }
    say("Perks.AI.DropWhenOutOfRangeOfHuman not found: AI still erase power-ups far from humans");
    return 0;
}

static int hexval(char c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; }

static int preset_md;

static void build_setup(unsigned char *out)
{
    /* slot 1: +0x45..+0x63 (mov [esp],2 / dead Drifter block, 31 bytes) -> movzx edx,[eax+0xDF3BE8] / mov [esp],edx */
    static const unsigned char SLOT1_CODE[10] = {0x0F, 0xB6, 0x90, 0xE8, 0x3B, 0xDF, 0x00, 0x89, 0x14, 0x24};
    int i;
    for (i = 0; i < SETUP_LEN; i++) out[i] = (unsigned char)(hexval(SETUP_HEX[2 * i]) * 16 + hexval(SETUP_HEX[2 * i + 1]));
    memcpy(out + 0x45, SLOT1_CODE, sizeof SLOT1_CODE);
    memset(out + 0x45 + sizeof SLOT1_CODE, 0x90, 31 - sizeof SLOT1_CODE);
    memcpy(out + 0xA0, preset_md ? MD2 : SLOT2, 20);
    memcpy(out + 0xB4, preset_md ? MD3 : SLOT3, 20);
    memcpy(out + 0xC8, preset_md ? MD1 : SLOT1, 20);   /* VA 0xDF3BE8, in the trailing int3 bytes */
}

static int write_code(unsigned addr, const unsigned char *bytes, int len)
{
    DWORD old;
    if (!VirtualProtect((void *)(size_t)addr, len, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy((void *)(size_t)addr, bytes, len);
    VirtualProtect((void *)(size_t)addr, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)(size_t)addr, len);
    return 1;
}

static void patch(void)
{
    unsigned char setup[SETUP_LEN];
    const unsigned char *gap = (const unsigned char *)(size_t)SETUP;
    int i;
    if (IsBadReadPtr((void *)(size_t)CALL_SITE, 5) || IsBadReadPtr(gap, SETUP_LEN)) { say("addresses not readable: NOT patched"); return; }
    if (!memcmp((void *)(size_t)CALL_SITE, CALL_NEW, 5)) { say("already patched (Blur.exe patched on disk?): left as it is"); return; }
    if (memcmp((void *)(size_t)CALL_SITE, CALL_OLD, 5)) { say("call site 0x%X not the expected bytes (other Blur.exe?): NOT patched", CALL_SITE); return; }
    for (i = 0; i < SETUP_LEN; i++)
        if (gap[i] != 0xCC) { say("gap 0x%X not free (byte %d = %02X): NOT patched", SETUP, i, gap[i]); return; }
    build_setup(setup);
    if (!write_code(SETUP, setup, SETUP_LEN) || !write_code(CALL_SITE, CALL_NEW, 5)) { say("VirtualProtect failed: NOT patched"); return; }
    say("AI mods on (custom races with Mods on): slot 1 / 2 / 3 tables written, call 0x%X redirected", CALL_SITE);
    say("counters (VA): 0x1259F00 AI set up, 0x1259F04 AI given mods");
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        char path[MAX_PATH], *slash;
        SYSTEMTIME st;
        DisableThreadLibraryCalls(h);
        GetModuleFileNameA(h, path, sizeof path);
        slash = strrchr(path, '\\');
        if (slash) strcpy_s(slash + 1, sizeof path - (slash + 1 - path), "aimods.log");
        logfile = _fsopen(path, "a", _SH_DENYNO);
        GetLocalTime(&st);
        say("==== %04d-%02d-%02d %02d:%02d:%02d aimods loaded", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        {   /* preset */
            char cfg[MAX_PATH], line[128];
            FILE *f;
            int off = 0;
            strcpy_s(cfg, sizeof cfg, path);
            slash = strrchr(cfg, '\\');
            if (slash) strcpy_s(slash + 1, sizeof cfg - (slash + 1 - cfg), "aimods.txt");
            if (!fopen_s(&f, cfg, "r")) {
                while (fgets(line, sizeof line, f)) {
                    if (!_strnicmp(line, "Preset=md", 9)) preset_md = 1;
                    if (!_strnicmp(line, "Preset=off", 10)) off = 1;
                }
                fclose(f);
            }
            say("preset: %s", off ? "off (nothing patched)" : preset_md ? "md (Md's picks)" : "player");
            if (!off) patch();
        }
        {
            HANDLE t = CreateThread(NULL, 0, keep_pickups, NULL, 0, NULL);
            if (t) CloseHandle(t);
        }
    }
    return TRUE;
}
