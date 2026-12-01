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

/* ---- DllMain ---- */
BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    if (reason == DLL_PROCESS_ATTACH) {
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
            return FALSE;
        }

        /* ---- Step 3: Apply Railgun Module (transaction step 2) ---- */
        if (!Railgun_Init()) {
            if (g_logfile) {
                fprintf(g_logfile, "CRITICAL ERROR: Railgun_Init failed – rolling back Delete hook\n");
                fflush(g_logfile);
            }
            CM_Rollback_DeleteHook();
            CM_Shutdown();
            return FALSE;
        }

        if (g_logfile) {
            fprintf(g_logfile, "blur_mods: all components successfully initialized and transactionally verified\n");
            fflush(g_logfile);
        }
    }
    else if (reason == DLL_PROCESS_DETACH) {
        /* Only perform clean thread termination if unloaded explicitly (not process termination) */
        if (r == NULL) {
            Railgun_Shutdown();
            CM_Shutdown();
        }
        if (g_logfile) {
            fclose(g_logfile);
            g_logfile = NULL;
        }
    }
    return TRUE;
}
