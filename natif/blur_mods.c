/* blur_mods.c - Main DLL orchestrator for Blur custom powerups (Multi-Manager architecture).
   Calls CM_Init() then Railgun_Init(), exports Lua functions. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <share.h>

#include "common/custom_manager.h"
#include "modules/railgun/railgun_module.h"

/* ---- Global log file (opened early in DllMain) ---- */
static FILE  *g_logfile = NULL;
static char   g_dir[MAX_PATH];

/* cm_log is defined in railgun_module.c; we forward to it.
   However since custom_manager.c references cm_log() as extern,
   and railgun_module.c defines it, the linker resolves it correctly
   when all three TUs are compiled together. No duplicate needed here. */

/* ---- Lua exports ---- */
__declspec(dllexport) int __cdecl railgun_on(void *L)
{
    (void)L;
    Railgun_SetLanOn(2);
    return 0;
}

__declspec(dllexport) int __cdecl railgun_only(void *L)
{
    (void)L;
    Railgun_SetLanOn(3);
    return 0;
}

__declspec(dllexport) int __cdecl railgun_off(void *L)
{
    (void)L;
    Railgun_SetLanOn(0);
    return 0;
}

/* ---- Registry accessor for railgun_module loops() ---- */
/* Provides the base pointer of the InstanceRegistry instances array.
   railgun_module.c references g_registry_ref which is set via Railgun_SetDirAndLog. */

/* Refused load: at this point nothing is patched and no thread of ours exists. The log is closed here, in
   ATTACH, because DETACH does nothing (see below). */
static BOOL refuse_load(void)
{
    Railgun_SetDirAndLog(g_dir, NULL, NULL);
    if (g_logfile) {
        fclose(g_logfile);
        g_logfile = NULL;
    }
    return FALSE;
}

/* ---- DllMain ----
   Lifecycle (STAB-02 / B1, permanent residence):
     ATTACH: Delete hook -> railgun patches -> PIN -> threads. Any failure before the threads undoes what was
             done and refuses the load: no thread exists yet, so none can run in an unloaded dll.
     DETACH: nothing. Once loaded, the dll is pinned: Windows only unloads it at process exit, after having
             terminated our threads; the patches stay until the process memory is gone. Nothing is waited
             for, freed or unpatched under the loader lock. */
BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        HMODULE self = NULL;
        char path[MAX_PATH], *slash;
        DisableThreadLibraryCalls(h);

        /* Determine DLL directory */
        GetModuleFileNameA(h, g_dir, sizeof g_dir);
        slash = strrchr(g_dir, '\\');
        if (slash) slash[1] = 0;

        /* Open log */
        sprintf_s(path, sizeof path, "%sblur_mods.log", g_dir);
        g_logfile = _fsopen(path, "w", _SH_DENYNO);

        /* ---- Step 1: Common infrastructure ---- */
        CM_Init();

        /* Pass dir, log, and registry base to the railgun module */
        {
            InstanceRegistry *reg = CM_GetRegistry();
            Railgun_SetDirAndLog(g_dir, g_logfile, reg ? reg->instances : NULL);
        }

        /* ---- Step 2: Apply Hook Delete (transaction step 1) ---- */
        if (!CM_Apply_DeleteHook()) {
            if (g_logfile) {
                fprintf(g_logfile, "CRITICAL ERROR: CM_Apply_DeleteHook failed – aborting initialization\n");
                fflush(g_logfile);
            }
            CM_Shutdown();
            return refuse_load();
        }

        /* ---- Step 3: Apply Railgun Module (transaction step 2) ---- */
        if (!Railgun_Init()) {
            if (g_logfile) {
                fprintf(g_logfile, "CRITICAL ERROR: Railgun_Init failed – rolling back Delete hook\n");
                fflush(g_logfile);
            }
            CM_Rollback_DeleteHook();
            CM_Shutdown();
            return refuse_load();
        }

        /* ---- Step 4: permanent residence ----
           The game's code now jumps into this dll (22 sites) and nothing ever takes those jumps out again, so
           the dll must outlive every possible caller: PIN makes the loader itself refuse any unload until the
           process ends, instead of trusting that the host (d3d9.dll proxy, Lua package.loadlib) never calls
           FreeLibrary. Taken here, after the patches and before any thread, so that a failure can still be
           undone completely. GetModuleHandleEx(PIN) only flags the module already being loaded (no new load). */
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                (LPCSTR)DllMain, &self)) {
            if (g_logfile) {
                fprintf(g_logfile, "CRITICAL ERROR: cannot pin the dll (error %lu) – rolling back everything\n", GetLastError());
                fflush(g_logfile);
            }
            Railgun_Rollback_Patches();
            CM_Rollback_DeleteHook();
            CM_Shutdown();
            return refuse_load();
        }

        if (g_logfile) {
            fprintf(g_logfile, "blur_mods: all components installed, dll pinned (resident until the process ends)\n");
            fflush(g_logfile);
        }

        /* ---- Step 5: threads, last. From here DllMain always returns TRUE. A thread that cannot start is
           logged as DEGRADED (no sounds / no counters); the patches do not depend on it. ---- */
        Railgun_StartThreads();
    }
    /* DLL_PROCESS_DETACH: intentionally nothing.
       - after a refused load: refuse_load already undid everything and no thread was ever started;
       - at process exit (the only other case, the dll being pinned): Windows has already terminated our
         threads, possibly in the middle of a log write holding the CRT file lock, so even fclose could hang.
         The log is flushed after every line, nothing is lost. */
    return TRUE;
}
