/*
 * ARM11 bundle loader: game data, scripts and songs.
 *
 * Three regions of the executable are reserved empty and filled from the game
 * data before AgbMain runs. Script bytecode and MP2K song data are bundled
 * because their pointers sit at unaligned offsets and 3dsxtool refuses to build
 * a relocation table for them; the game's linked read-only data is bundled
 * because it is game content and ships in the data pack, not in the 3DSX. Each
 * region has exactly the payload's size, with every symbol already at its real
 * offset inside it (scripts/ctr_bundle.py, scripts/gen_gamedata_bundle.py).
 *
 * Because each region is where its symbols already point, `EventScript_X`,
 * `gScriptCmdTable` and `gSongTable[n].header` need no resolution hook.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "port_platform.h"
#include "port_log.h"
#include "3ds_assets.h"
#include "3ds_data.h"

#define BUNDLE_VERSION 1
/* An arm64 library's game data also holds 8-byte pointers (the C units'):
 * version 2 adds their two lists after the 4-byte ones. */
#define BUNDLE_VERSION_WIDE 2

#define SCRIPT_BUNDLE_PATH "scripts/scripts.bin"
#define SCRIPT_RELOC_PATH "romfs:/scripts/scripts.rel"
#define SCRIPT_BUNDLE_MAGIC 0x42533343u /* "C3SB", little endian */

#define SONG_BUNDLE_PATH "sound/songs.bin"
#define SONG_RELOC_PATH "romfs:/sound/songs.rel"
#define SONG_BUNDLE_MAGIC 0x42413343u /* "C3AB", little endian */

#define GAMEDATA_BUNDLE_PATH "gamedata/gamedata.bin"
#define GAMEDATA_RELOC_PATH "romfs:/gamedata/gamedata.rel"
#define GAMEDATA_BUNDLE_MAGIC 0x44473343u /* "C3GD", little endian */

extern u8 __ctr_script_blob[], __ctr_script_blob_end[];
extern u8 __ctr_song_blob[], __ctr_song_blob_end[];
/* The game's linked read-only data, reserved NOLOAD by emerald3ds.ld.in. */
extern u8 __ctr_gamedata[], __ctr_gamedata_end[];
void AgbMain(void);

struct BundleHeader
{
    u32 magic;
    u32 version;
    u32 payloadBytes;
    u32 referenceAddress;
    u32 internalCount;
    u32 externalCount;
};

struct BundleHeaderWide
{
    u32 internal64Count;
    u32 external64Count;
};

static u32 sScriptBytes;
/* The scripts' trainerbattle commands, see CtrScripts_TrainerBattles. */
static u32 *sTrainerBattles;
static u32 sTrainerBattleCount;
static u32 sSongBytes;
static u32 sGameDataBytes;

static void *ReadFile(const char *path, u32 *outSize)
{
    FILE *file = fopen(path, "rb");
    long size;
    void *buffer;

    if (file == NULL)
        return NULL;
    if (fseek(file, 0, SEEK_END) != 0 || (size = ftell(file)) <= 0
     || fseek(file, 0, SEEK_SET) != 0)
    {
        fclose(file);
        return NULL;
    }
    buffer = malloc((size_t)size);
    if (buffer == NULL || fread(buffer, 1, (size_t)size, file) != (size_t)size)
    {
        free(buffer);
        fclose(file);
        return NULL;
    }
    fclose(file);
    *outSize = (u32)size;
    return buffer;
}

/* Relocation sites are unaligned by construction: never store through a u32*. */
static u32 ReadSite(const u8 *at)
{
    u32 value;

    memcpy(&value, at, sizeof(value));
    return value;
}

static void WriteSite(u8 *at, u32 value)
{
    memcpy(at, &value, sizeof(value));
}

static void WriteSite64(u8 *at, uint64_t value)
{
    memcpy(at, &value, sizeof(value));
}

static uint64_t ReadSite64(const u8 *at)
{
    uint64_t value;

    memcpy(&value, at, sizeof(value));
    return value;
}

/*
 * Every trainerbattle command of the scripts, by offset, in order: an opcode
 * (0x5C) and five bytes no pointer covers, then a pointer into the scripts
 * (the first text), the trainer under TRAINERS_COUNT. Only the relocation
 * list tells a command from bytes of a pointer or of text that look like
 * one, and it is not kept: the list is made while it is there. Every
 * language has the same commands in the same order (their text differs, and
 * where it sits): co-op battles name a command by its place in this list
 * (3ds_coop_battle.c).
 */
#define SCR_OP_TRAINERBATTLE 0x5C
#define TRAINER_BATTLE_TYPES 13
#define TRAINERBATTLE_TRAINERS 855 /* TRAINERS_COUNT (constants/opponents.h) */

static void IndexTrainerBattles(const u8 *blob, u32 region, const u32 *sites, u32 internal, u32 narrow,
                                u32 wide)
{
    u8 *covered = calloc((region + 7) / 8, 1), *starts = calloc((region + 7) / 8, 1);
    u32 i, j, o, count = 0;

    free(sTrainerBattles);
    sTrainerBattles = NULL;
    sTrainerBattleCount = 0;
    if (covered == NULL || starts == NULL)
        goto done;
    for (i = 0; i < narrow + wide; i++)
    {
        u32 width = i < narrow ? 4 : 8;

        if (i < internal)
            starts[sites[i] >> 3] |= 1 << (sites[i] & 7);
        for (j = 0; j < width && sites[i] + j < region; j++)
            covered[(sites[i] + j) >> 3] |= 1 << ((sites[i] + j) & 7);
    }
    for (int pass = 0; pass < 2; pass++)
    {
        for (o = 0; o + 10 <= region; o++)
        {
            u32 trainer;

            if (blob[o] != SCR_OP_TRAINERBATTLE || blob[o + 1] >= TRAINER_BATTLE_TYPES
             || !(starts[(o + 6) >> 3] & (1 << ((o + 6) & 7))))
                continue;
            for (j = 0; j < 6 && !(covered[(o + j) >> 3] & (1 << ((o + j) & 7))); j++)
                ;
            trainer = blob[o + 2] | (blob[o + 3] << 8);
            if (j < 6 || trainer >= TRAINERBATTLE_TRAINERS)
                continue;
            if (pass == 1)
                sTrainerBattles[count] = o;
            count++;
        }
        if (pass == 0)
        {
            sTrainerBattles = malloc((count ? count : 1) * sizeof(*sTrainerBattles));
            if (sTrainerBattles == NULL)
                goto done;
            count = 0;
        }
    }
    sTrainerBattleCount = count;
done:
    free(covered);
    free(starts);
}

u32 CtrScripts_TrainerBattles(const u32 **offsets)
{
    *offsets = sTrainerBattles;
    return sTrainerBattleCount;
}

static bool LoadBundle(const char *what, const char *payloadPath, const char *relocPath,
                       u32 magic, u8 *blob, const u8 *blobEnd, u32 *outBytes)
{
    u32 region = (u32)(blobEnd - blob);
    struct BundleHeader header;
    struct BundleHeaderWide wide = {0, 0};
    u8 *relocs = NULL;
    FILE *payload = NULL;
    u32 payloadBytes = 0, relocBytes = 0, i, headerBytes = sizeof(header);
    const u32 *sites;
    uintptr_t delta;

    relocs = ReadFile(relocPath, &relocBytes);
    if (relocs == NULL || !CtrData_Size(payloadPath, &payloadBytes))
    {
        PORT_LOG("[ERROR] %s bundle missing (%s, %s)\n", what, payloadPath, relocPath);
        goto fail;
    }
    if (relocBytes < sizeof(header))
    {
        PORT_LOG("[ERROR] %s relocation table truncated\n", what);
        goto fail;
    }
    memcpy(&header, relocs, sizeof(header));
    if (header.version == BUNDLE_VERSION_WIDE && relocBytes >= sizeof(header) + sizeof(wide))
    {
        memcpy(&wide, relocs + sizeof(header), sizeof(wide));
        headerBytes += sizeof(wide);
    }
    if (header.magic != magic
     || (header.version != BUNDLE_VERSION && header.version != BUNDLE_VERSION_WIDE)
     || header.payloadBytes != payloadBytes || payloadBytes != region
     || (uint64_t)relocBytes != headerBytes + 4ull * ((uint64_t)header.internalCount + header.externalCount
                                                     + wide.internal64Count + wide.external64Count))
    {
        PORT_LOG("[ERROR] %s bundle does not match this executable "
                "(payload %lu, region %lu)\n",
                what, (unsigned long)payloadBytes, (unsigned long)region);
        goto fail;
    }

    /* Straight into the reserved region: no second copy of the payload. */
    payload = CtrData_Open(payloadPath);
    if (payload == NULL || fread(blob, 1, payloadBytes, payload) != payloadBytes)
    {
        PORT_LOG("[ERROR] %s payload could not be read\n", what);
        goto fail;
    }
    fclose(payload);
    payload = NULL;

    /* Everything the bundle knows about the executable was recorded at link
     * time; one symbol is enough to learn where the image actually landed. */
    delta = (uintptr_t)AgbMain - header.referenceAddress;
#ifdef PLATFORM_ANDROID
    /* A shared library moves as a whole: AgbMain lands exactly the load bias
     * from where the link put it. Anything else is data from another link,
     * which would relocate every pointer to the wrong place. */
    {
        extern const char __ehdr_start[];
        if (delta != (uintptr_t)__ehdr_start)
        {
            PORT_LOG("[ERROR] %s bundle was made for another build of the library "
                     "(AgbMain at %08lX, here %08lX)\n", what,
                     (unsigned long)header.referenceAddress,
                     (unsigned long)((uintptr_t)AgbMain - (uintptr_t)__ehdr_start));
            goto fail;
        }
    }
#endif
    /* A 4-byte site holds the whole address only below 4 GiB, where the
     * arm64 build loads the library (android_boot.c). */
    if ((uintptr_t)blobEnd > 0xFFFFFFFFu && (header.internalCount || header.externalCount))
    {
        PORT_LOG("[ERROR] %s: the library is above 4 GiB, its 32-bit addresses cannot reach it\n", what);
        goto fail;
    }

    sites = (const u32 *)(relocs + headerBytes);
    for (i = 0; i < header.internalCount; i++)
    {
        u32 site = sites[i];

        if (site > region || region - site < 4)   /* site + 4 can wrap */
            goto badSite;
        WriteSite(blob + site, (u32)(uintptr_t)blob + ReadSite(blob + site));
    }
    sites += header.internalCount;
    for (i = 0; i < header.externalCount; i++)
    {
        u32 site = sites[i];

        if (site > region || region - site < 4)
            goto badSite;
        WriteSite(blob + site, ReadSite(blob + site) + (u32)delta);
    }
    sites += header.externalCount;
    for (i = 0; i < wide.internal64Count; i++)
    {
        u32 site = sites[i];

        if (site > region || region - site < 8)
            goto badSite;
        WriteSite64(blob + site, (uintptr_t)blob + ReadSite64(blob + site));
    }
    sites += wide.internal64Count;
    for (i = 0; i < wide.external64Count; i++)
    {
        u32 site = sites[i];

        if (site > region || region - site < 8)
            goto badSite;
        WriteSite64(blob + site, ReadSite64(blob + site) + delta);
    }

    if (magic == SCRIPT_BUNDLE_MAGIC)
    {
        sites = (const u32 *)(relocs + headerBytes);
        IndexTrainerBattles(blob, region, sites, header.internalCount,
                            header.internalCount + header.externalCount,
                            wide.internal64Count + wide.external64Count);
        PORT_LOG("[FS] scripts: %lu trainerbattle commands\n", (unsigned long)sTrainerBattleCount);
    }
    free(relocs);
    *outBytes = payloadBytes;
    PORT_LOG("[FS] %s: %lu KiB in place, %lu internal + %lu external relocs (+ %lu + %lu 64-bit), rebase %ld\n",
            what, (unsigned long)(payloadBytes >> 10), (unsigned long)header.internalCount,
            (unsigned long)header.externalCount, (unsigned long)wide.internal64Count,
            (unsigned long)wide.external64Count, (long)delta);
    return true;

badSite:
    PORT_LOG("[ERROR] %s relocation site outside the reserved region\n", what);
fail:
    if (payload != NULL)
        fclose(payload);
    free(relocs);
    return false;
}

bool CtrGameData_Init(void)
{
    static bool ready, tried;

    if (tried)
        return ready;
    tried = true;
    /* A build that keeps the game's read-only data in place reserves no
     * region (the Android development link): nothing to load. */
    if (__ctr_gamedata_end == __ctr_gamedata)
    {
        PORT_LOG("[FS] game data: linked in place, no bundle\n");
        return ready = true;
    }
    ready = LoadBundle("game data",GAMEDATA_BUNDLE_PATH, GAMEDATA_RELOC_PATH, GAMEDATA_BUNDLE_MAGIC,
                       __ctr_gamedata, __ctr_gamedata_end, &sGameDataBytes);
    return ready;
}

u32 CtrGameData_Bytes(void)
{
    return sGameDataBytes;
}

bool CtrScripts_Init(void)
{
    static bool ready, tried;

    if (tried)
        return ready;
    tried = true;
    ready = LoadBundle("scripts", SCRIPT_BUNDLE_PATH, SCRIPT_RELOC_PATH, SCRIPT_BUNDLE_MAGIC,
                       __ctr_script_blob, __ctr_script_blob_end, &sScriptBytes);
    return ready;
}

u32 CtrScripts_Bytes(void)
{
    return sScriptBytes;
}

bool CtrSongs_Init(void)
{
    static bool ready, tried;

    if (tried)
        return ready;
    tried = true;
    ready = LoadBundle("songs", SONG_BUNDLE_PATH, SONG_RELOC_PATH, SONG_BUNDLE_MAGIC,
                       __ctr_song_blob, __ctr_song_blob_end, &sSongBytes);
    return ready;
}

u32 CtrSongs_Bytes(void)
{
    return sSongBytes;
}

/*
 * The script data occupies the addresses its symbols already had, so these are
 * the identity. They exist because the shared game tree calls them; keeping the
 * call sites untouched is what lets the same sources build for both ports.
 */
const u8 *Port_ResolveScriptPointer(const u8 *ptr) { return ptr; }
const u8 *Port_ResolveTextPointer(const u8 *ptr) { return ptr; }
const void *Port_ResolveEventPointer(const void *ptr) { return ptr; }
