#include "recomp_game.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <windows.h>
#include <stdint.h>

extern char recomp_guest_cmdline[16];
int e2_testing;
/* Private smoke runs use the indirect guest calls as independent evidence
   of activity changes. Do not infer success just from a posted menu item. */
void e2_observe(uint16_t seg, uint16_t off) {
    static int previous;
    const char *which;
    if (seg == 16 && off == 0x1DB6) {
        fprintf(stderr,"[guest] MENU 16:1DB6\n");
        return;
    }
    switch(seg) {
        case 22: which="CREATURE"; break;
        case 27: which="MAZE"; break;
        case 32: which="SHOOT"; break;
        case 37: which="AMAZE"; break;
        case 43: which="E2MAINCD"; break;
        default: return;
    }
    if (previous==seg) return;
    previous=seg;
    fprintf(stderr,"[guest] %s %u:%04X\n",which,seg,off);
}
static void configure(struct CPU *cpu) {
    (void)cpu;
    /* Let Windows apply the user's display scale unless raw pixels are requested. */
    if (getenv("E2_NATIVE_PIXELS")) SetProcessDPIAware();
    if (GetFileAttributesA(".disposable-test")==INVALID_FILE_ATTRIBUTES) {
        _putenv_s("E2_TEST","");
        _putenv_s("E2_CAPTURE_DIR","");
    }
    e2_testing=getenv("E2_TEST")!=NULL;
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
    setvbuf(stdout,NULL,_IONBF,0);
    setvbuf(stderr,NULL,_IONBF,0);
    _putenv_s("RECOMP_DESKTOP", "1");
    strcpy(recomp_guest_cmdline, "C:\\E2\\E2CD.BAP");
}
const RecompGame recomp_game = {
    .title = "Secret of the Lost City",
    .guest_dir = "C:\\E2",
    .ini_fallbacks = { "ATLAS4.INI", NULL },
    .start = configure, .real_windows = 1,
    .create_message = 1, .destroy_message = 1, .real_clock = 1
};
