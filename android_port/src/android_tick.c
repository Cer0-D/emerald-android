/*
 * svcGetSystemTick as a symbol, for code that declares it itself instead of
 * including libctru's header (voxel_entities.c). The same clock as the
 * shim's inline one (android_port/include/3ds.h), which this file must not
 * see: there it is static.
 */
#include <time.h>

unsigned long long svcGetSystemTick(void);
unsigned long long svcGetSystemTick(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 268111856ULL + (unsigned long long)ts.tv_nsec * 268111856ULL / 1000000000ULL;
}
