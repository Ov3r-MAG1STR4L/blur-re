/* Check of aimods on the bytes of the real Blur.exe, placed at their own addresses (not run).
   Build and run (x86 tools):
     cl /nologo /O2 test_aimods.c /link /BASE:0x30000000 /FIXED /DYNAMICBASE:NO && test_aimods.exe "<path>\Blur.exe"
   Prints FAIL and returns 1 on any mismatch. */
#include "aimods.c"

static int fails = 0;
static void check(int ok, const char *what) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); fails += !ok; }

int main(int argc, char **argv)
{
    /* the two spots of Blur.exe at their own addresses: pages reserved here, bytes read from the file
       (.text: file offset = VA - 0x400C00) */
    const unsigned char *g = (const unsigned char *)(size_t)SETUP;
    static const unsigned spots[2][2] = {{CALL_SITE, 5}, {SETUP, SETUP_LEN}};
    FILE *exe;
    int i, k;
    if (argc < 2) { printf("usage: test_aimods <Blur.exe>\n"); return 2; }
    if (fopen_s(&exe, argv[1], "rb")) { printf("cannot open %s\n", argv[1]); return 2; }
    for (i = 0; i < 2; i++) {
        unsigned page = spots[i][0] & ~0xFFFu;
        DWORD old;
        if (!VirtualAlloc((void *)(size_t)page, 0x2000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) { printf("no page at 0x%X\n", page); return 2; }
        fseek(exe, (long)(spots[i][0] - 0x400C00u), SEEK_SET);
        fread((void *)(size_t)spots[i][0], 1, spots[i][1], exe);
        VirtualProtect((void *)(size_t)page, 0x2000, PAGE_EXECUTE_READ, &old);
    }
    fclose(exe);
    logfile = stdout;
    check(!memcmp((void *)(size_t)CALL_SITE, CALL_OLD, 5), "original call bytes before");
    patch();
    check(!memcmp((void *)(size_t)CALL_SITE, CALL_NEW, 5), "call redirected to 0xDF3B20");
    check(g[0] == 0x51 && g[0x97] == 0xC3, "setup code written (push ecx ... ret)");
    check(g[0x45] == 0x0F && g[0x46] == 0xB6 && *(const unsigned *)(g + 0x48) == 0xDF3BE8, "slot 1 reads its table at 0xDF3BE8");
    for (k = 0, i = 0x4F; i < 0x64; i++) k += g[i] == 0x90;
    check(k == 21, "dead Drifter block replaced by nops");
    check(!memcmp(g + 0xC8, SLOT1, 20) && !memcmp(g + 0xA0, SLOT2, 20) && !memcmp(g + 0xB4, SLOT3, 20), "3 tables in place");
    for (i = 0; i < 20; i++) {
        static const int ok1[] = {0, 2, 4, 6, 7, 2}, ok2[] = {8, 9, 10, 11, 12, 13, 14, 15}, ok3[] = {16, 17, 18, 21, 22, 23};
        int a = 0, b = 0, c = 0, j;
        for (j = 0; j < 6; j++) a |= SLOT1[i] == ok1[j];
        for (j = 0; j < 8; j++) b |= SLOT2[i] == ok2[j];
        for (j = 0; j < 6; j++) c |= SLOT3[i] == ok3[j];
        if (!(a && b && c)) { printf("AI %d: %d %d %d\n", i, SLOT1[i], SLOT2[i], SLOT3[i]); check(0, "mod in the player's lists"); }
    }
    patch();   /* loaded twice: must not patch again */
    check(!memcmp((void *)(size_t)CALL_SITE, CALL_NEW, 5), "second patch left as it is");
    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
