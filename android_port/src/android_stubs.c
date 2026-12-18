/*
 * Features of the 3DS backend not on Android yet, answered as the 3DS
 * answers when they are off: local wireless (no adapter session), the
 * frame profiler.
 */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "3ds_platform.h"

/* ── Profiler (3ds_prof.c) ────────────────────────────────────────────── */
void CtrProf_EndFrame(float workMs, unsigned kind, unsigned flags, uint64_t frame,
                      const struct CtrVideoFrameReport *report)
{
    (void)workMs; (void)kind; (void)flags; (void)frame; (void)report;
}
void CtrProf_LogIdentity(void)
{
    extern const char gCtrBuildVersion[], gCtrBuildCommit[];
    CtrLog_Write(CTR_LOG_BOOT, "Emerald Android %s (%s)", gCtrBuildVersion, gCtrBuildCommit);
}
static uintptr_t sScene;
uintptr_t CtrProf_Scene(void) { return sScene; }
void CtrProf_Close(void) {}
uint32_t Port_ProfTick(void) { return 0; }
unsigned Port_ProfOn(void) { return 0; }
void Port_ProfBattle(unsigned animKind, unsigned animId, unsigned battle, unsigned sprites)
{
    (void)animKind; (void)animId; (void)battle; (void)sprites;
}
void Port_ProfAdd(unsigned section, uint32_t start) { (void)section; (void)start; }
void Port_ProfScene(const void *callback2) { sScene = (uintptr_t)callback2; }
