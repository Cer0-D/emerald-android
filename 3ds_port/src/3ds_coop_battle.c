/*
 * Co-op battles (include/3ds_coop_battle.h): two players met on the map
 * (multiplayer mode) fight a trainer together.
 *
 * The waiting and the linking happen in 3ds_overworld_activity.c, the way a
 * trade or a battle between the two is set up. This file is the battle's
 * side: the parties and the trainer on each game, the hooks the game's
 * battle code calls, the way back to the field, and after it, the EXP the
 * battle gave each game's own POKéMON.
 *
 * Why the EXP comes after the battle, on each game: only the host's game
 * runs the battle (link battles are run by their master; the other game
 * shows what it is told). Given in the battle, the helper's POKéMON's level
 * ups would be worked out on the host's copy of them, and their "delete a
 * move?" questions asked and answered on the host's screen (the battle asks
 * them itself, not through a battler's controller), then told back: a copy
 * that can drift, and questions in the wrong hands. So the host's battle
 * only writes down each foe that faints (its species, level, and which
 * POKéMON of each side fought it and still stood), and both games get the
 * list when it ends. Each then gives its own POKéMON what the battle's
 * getexp would have (the same sums, its own EXP Share and Lucky Egg, traded
 * POKéMON boosted by its own trainer id, its own OPTIONS), with the field's
 * messages, the summary screen to forget a move, and the evolution scene.
 * The one thing lost: a POKéMON that grows a level mid-battle fights on at
 * its old stats.
 */
#include <string.h>
#include "global.h"
#include "battle.h"
#include "battle_pyramid.h"
#include "battle_setup.h"
#include "data.h"
#include "event_data.h"
#include "evolution_scene.h"
#include "field_message_box.h"
#include "field_screen_effect.h"
#include "field_weather.h"
#include "item.h"
#include "link.h"
#include "main.h"
#include "menu.h"
#include "money.h"
#include "overworld.h"
#include "palette.h"
#include "pokedex.h"
#include "pokemon.h"
#include "pokemon_summary_screen.h"
#include "script.h"
#include "sound.h"
#include "string_util.h"
#include "strings.h"
#include "task.h"
#include "trainer_hill.h"
#include "trainer_see.h"
#include "constants/battle.h"
#include "constants/hold_effects.h"
#include "constants/items.h"
#include "constants/songs.h"
#include "constants/trainers.h"
#include "3ds_assets.h"
#include "3ds_coop_battle.h"
#include "3ds_extras.h"
#include "3ds_locale.h"
#include "3ds_locale_text.h"
#include "3ds_log.h"
#include "3ds_net_presence.h"
#include "3ds_overworld_link.h"

/* battle_setup.c (patch 0090) */
u8 BattleSetup_CoopTransition(void);
void BattleSetup_CoopStartHelperBattle(u8 transition);
void BattleSetup_CoopWon(bool8 rematch);
const u8 *BattleSetup_CoopRawLoseText(bool8 trainerB);
void BattleSetup_SetCoopLoseTexts(const u8 *a, const u8 *b);
/* 3ds_overworld_activity.c */
void OverworldActivity_CoopLinkClosed(void);
void OverworldActivity_CoopDone(bool8 release);

#define SETUP_MAGIC 0xC0
#define RESULTS_MAGIC 0xC1
#define TEXT_MAX 240
#define FAINTS_MAX 12
#define END_TIMEOUT_FRAMES (60 * 10)

struct CoopSetup
{
    u8 magic, block, helperReady, oneFoe;
    u16 opponentA, opponentB;
    u32 vanillaFlags;
    u8 transition, environment;
    u8 textRefA, textRefB; /* the trainers' defeat texts (FindTextRef) */
};

struct CoopText
{
    u8 magic, block, pad[2];
    u8 text[TEXT_MAX];
};

struct CoopFaint
{
    u16 species;
    u8 level;
    u8 sentIn;   /* combined party slots that fought it (gSentPokesToOpponent) */
    u8 alive;    /* combined party slots standing when it fainted */
    u8 pad[3];
    u32 personality;
};

struct CoopResults
{
    u8 magic, outcome, count, pad;
    u32 money;
    struct CoopFaint faints[FAINTS_MAX];
};

bool8 gCoopBattle;

static struct
{
    bool8 host;
    bool8 rematch;
    bool8 bypass;
    bool8 running;           /* from the start to the end of the EXP */
    bool8 begun;             /* the battle itself began */
    bool8 oneFoe;
    u32 vanillaFlags;
    u16 opponentA, opponentB;
    u16 savedOpponentA, savedOpponentB;
    u8 transition, environment;
    struct CoopSetup setup;
    struct CoopText textA, textB;
    struct CoopResults results;
    /* The party as it was, and where its first three went: battle slot
     * base + i holds party slot order[i] (0xFF: none). */
    struct Pokemon party[PARTY_SIZE];
    u8 order[MULTI_PARTY_SIZE];
    u16 timer;
} sCoop;

/* ---- Small things --------------------------------------------------------- */

bool8 CoopBattle_IsHost(void)
{
    return sCoop.host;
}

bool8 CoopBattle_OneFoe(void)
{
    return sCoop.oneFoe;
}

u32 CoopBattle_VanillaFlags(void)
{
    return sCoop.vanillaFlags;
}

bool8 CoopBattle_Bypass(void)
{
    return sCoop.bypass;
}

bool8 CoopBattle_Running(void)
{
    return sCoop.running;
}

static bool8 CanFight(struct Pokemon *mon)
{
    return GetMonData(mon, MON_DATA_SPECIES) != SPECIES_NONE && !GetMonData(mon, MON_DATA_IS_EGG)
        && GetMonData(mon, MON_DATA_HP) != 0;
}

bool8 CoopBattle_FirstThreeCanFight(void)
{
    u32 i;

    for (i = 0; i < MULTI_PARTY_SIZE; i++)
        if (CanFight(&gPlayerParty[i]))
            return TRUE;
    return FALSE;
}

/* The party saved, its first three put in battle slots 0-2 (where each game
 * sends its own from), one that can fight first: the battle sends out the
 * first of each trio. */
static void PrepareParty(void)
{
    u32 i, n = 0;

    memcpy(sCoop.party, gPlayerParty, sizeof(sCoop.party));
    memset(sCoop.order, 0xFF, sizeof(sCoop.order));
    for (i = 0; i < MULTI_PARTY_SIZE; i++)
        if (CanFight(&sCoop.party[i]))
        {
            sCoop.order[n++] = i;
            break;
        }
    for (i = 0; i < MULTI_PARTY_SIZE; i++)
        if (n < MULTI_PARTY_SIZE && (n == 0 || sCoop.order[0] != i))
            sCoop.order[n++] = i;
    for (i = 0; i < MULTI_PARTY_SIZE; i++)
    {
        if (sCoop.order[i] != 0xFF)
            gPlayerParty[i] = sCoop.party[sCoop.order[i]];
        else
            ZeroMonData(&gPlayerParty[i]);
    }
}

/* The battle's copy of this game's three, back where they came from; the
 * other three as they were. */
static void RestoreParty(void)
{
    u32 base = sCoop.host ? 0 : MULTI_PARTY_SIZE;
    u32 i;

    for (i = 0; i < MULTI_PARTY_SIZE; i++)
    {
        u8 slot = sCoop.order[i];

        if (slot < PARTY_SIZE && GetMonData(&sCoop.party[slot], MON_DATA_SPECIES) != SPECIES_NONE)
            sCoop.party[slot] = gPlayerParty[base + i];
    }
    memcpy(gPlayerParty, sCoop.party, sizeof(sCoop.party));
    CalculatePlayerPartyCount();
}

/* ---- Waiting for a partner ------------------------------------------------ */

bool8 OverworldActivity_CoopWaitBegin(bool8 rematch);

bool8 CoopBattle_InterceptTrainerBattle(bool8 rematch)
{
    bool8 twoFoes = gNoOfApproachingTrainers == 2;

    if (sCoop.bypass || sCoop.running)
        return FALSE;
    if (NetPresence_Status() != NET_PRESENCE_IN || NetPresence_Players() < 2)
        return FALSE;
    if (gTrainerBattleOpponent_A == 0 || gTrainerBattleOpponent_A >= TRAINERS_COUNT
     || gTrainerBattleOpponent_A == TRAINER_SECRET_BASE)
        return FALSE;
    if (CurrentBattlePyramidLocation() != PYRAMID_LOCATION_NONE || InTrainerHillChallenge())
        return FALSE;
    if (twoFoes ? (gTrainerBattleOpponent_B == 0 || gTrainerBattleOpponent_B >= TRAINERS_COUNT)
                : gTrainers[gTrainerBattleOpponent_A].partySize < 2)
        return FALSE;   /* one POKéMON: nothing for the second foe side */
    if (!CoopBattle_FirstThreeCanFight())
        return FALSE;
    sCoop.rematch = rematch;
    return OverworldActivity_CoopWaitBegin(rematch);
}

static void StartTrainerBattle(void)
{
    sCoop.bypass = TRUE;
    if (sCoop.rematch)
        BattleSetup_StartRematchBattle();
    else
        BattleSetup_StartTrainerBattle();
    sCoop.bypass = FALSE;
}

void CoopBattle_StartAlone(void)
{
    CtrLog_Write(CTR_LOG_GAME, "coop: battling alone");
    StartTrainerBattle();
}

/* ---- The trainers' defeat texts, in each game's language ----------------- */

/* The host sends its trainers' defeat texts, in its language. The helper may
 * play in another (the languages link: android_port/tools/gen_link_id.py), so
 * it looks for them in its own scripts: every language has the same
 * trainerbattle commands in the same order, only their text differs
 * (CtrScripts_TrainerBattles). The host says which command it ran - the nth
 * for that trainer - and which of its pointers is the defeat text; the
 * helper reads that one of its own. The host's text stays the fallback. */
#define TEXT_REF_NONE 0xFF
#define TEXT_REF_MAX_NTH 63

extern u8 __ctr_script_blob[];

static u32 ReadScriptU32(const u8 *at)
{
    return at[0] | (at[1] << 8) | (at[2] << 16) | ((u32)at[3] << 24);
}

static bool8 InScripts(u32 address)
{
    uintptr_t at = address;

    return at >= (uintptr_t)__ctr_script_blob && at < (uintptr_t)__ctr_script_blob + CtrScripts_Bytes();
}

/* The nth trainerbattle command for this trainer, or NULL. */
static const u8 *TrainerBattleCommand(u16 trainer, u32 nth)
{
    const u32 *offsets;
    u32 count = CtrScripts_TrainerBattles(&offsets), i;

    for (i = 0; i < count; i++)
    {
        const u8 *cmd = __ctr_script_blob + offsets[i];

        if ((cmd[2] | (cmd[3] << 8)) == trainer && nth-- == 0)
            return cmd;
    }
    return NULL;
}

/* A command's pointer f (0-3), if it is one into the scripts; else 0. */
static u32 CommandPointer(const u8 *cmd, u32 f)
{
    u32 value;

    if ((u32)(cmd - __ctr_script_blob) + 10 + 4 * f > CtrScripts_Bytes())
        return 0;
    value = ReadScriptU32(cmd + 6 + 4 * f);
    return InScripts(value) ? value : 0;
}

/* Which of this game's trainerbattle commands gave the trainer this text:
 * (nth << 2) | pointer, or TEXT_REF_NONE. */
static u8 FindTextRef(u16 trainer, const u8 *text)
{
    const u8 *cmd;
    u32 nth, f;

    if (text == NULL)
        return TEXT_REF_NONE;
    for (nth = 0; nth <= TEXT_REF_MAX_NTH && (cmd = TrainerBattleCommand(trainer, nth)) != NULL; nth++)
        for (f = 0; f < 4; f++)
            if (CommandPointer(cmd, f) == (u32)(uintptr_t)text)
                return (nth << 2) | f;
    return TEXT_REF_NONE;
}

/* The text the host's reference names in this game's scripts, or NULL. */
static const u8 *ResolveTextRef(u16 trainer, u8 ref)
{
    const u8 *cmd;

    if (ref == TEXT_REF_NONE || (cmd = TrainerBattleCommand(trainer, ref >> 2)) == NULL)
        return NULL;
    return (const u8 *)(uintptr_t)CommandPointer(cmd, ref & 3);
}

/* ---- Setting up (both games, linked) -------------------------------------- */

static void CopyText(u8 *dst, const u8 *src)
{
    u32 i = 0;

    if (src != NULL)
        for (; i < TEXT_MAX - 1 && src[i] != EOS; i++)
            dst[i] = src[i];
    dst[i] = EOS;
}

/* The host's: who the trainer is, how it comes in, what it says. The
 * helper's: only that it is there. */
void CoopBattle_BuildSetup(bool8 host)
{
    sCoop.host = host;
    memset(&sCoop.setup, 0, sizeof(sCoop.setup));
    memset(&sCoop.textA, 0, sizeof(sCoop.textA));
    memset(&sCoop.textB, 0, sizeof(sCoop.textB));
    sCoop.setup.magic = sCoop.textA.magic = sCoop.textB.magic = SETUP_MAGIC;
    sCoop.setup.block = 0;
    sCoop.textA.block = 1;
    sCoop.textB.block = 2;
    sCoop.textA.text[0] = sCoop.textB.text[0] = EOS;
    if (!sCoop.host)
    {
        sCoop.setup.helperReady = TRUE;
        return;
    }
    sCoop.setup.oneFoe = gNoOfApproachingTrainers != 2;
    sCoop.setup.opponentA = gTrainerBattleOpponent_A;
    sCoop.setup.opponentB = sCoop.setup.oneFoe ? gTrainerBattleOpponent_A : gTrainerBattleOpponent_B;
    sCoop.setup.vanillaFlags = BATTLE_TYPE_TRAINER;
    if (!sCoop.setup.oneFoe)
        sCoop.setup.vanillaFlags |= BATTLE_TYPE_DOUBLE | BATTLE_TYPE_TWO_OPPONENTS;
    else if (gTrainers[gTrainerBattleOpponent_A].doubleBattle)
        sCoop.setup.vanillaFlags |= BATTLE_TYPE_DOUBLE;
    sCoop.setup.transition = BattleSetup_CoopTransition();
    sCoop.setup.environment = BattleSetup_GetEnvironmentId();
    CopyText(sCoop.textA.text, BattleSetup_CoopRawLoseText(FALSE));
    sCoop.setup.textRefA = FindTextRef(sCoop.setup.opponentA, BattleSetup_CoopRawLoseText(FALSE));
    sCoop.setup.textRefB = TEXT_REF_NONE;
    if (!sCoop.setup.oneFoe)
    {
        CopyText(sCoop.textB.text, BattleSetup_CoopRawLoseText(TRUE));
        sCoop.setup.textRefB = FindTextRef(sCoop.setup.opponentB, BattleSetup_CoopRawLoseText(TRUE));
    }
}

/* This game's block number index, to send. */
const void *CoopBattle_SetupBlock(u32 index, u16 *size)
{
    switch (index)
    {
    case 0: *size = sizeof(sCoop.setup); return &sCoop.setup;
    case 1: *size = sizeof(sCoop.textA); return &sCoop.textA;
    default: *size = sizeof(sCoop.textB); return &sCoop.textB;
    }
}

/* The other game's block number index; FALSE if it isn't one. */
bool8 CoopBattle_TakeSetupBlock(u32 index, const void *data, u16 size)
{
    const u8 *bytes = data;

    if (size < 2 || bytes[0] != SETUP_MAGIC || bytes[1] != index)
        return FALSE;
    if (sCoop.host)
    {
        /* The helper's: only that it is ready. */
        if (index == 0)
            return ((const struct CoopSetup *)data)->helperReady;
        return TRUE;
    }
    switch (index)
    {
    case 0: memcpy(&sCoop.setup, data, sizeof(sCoop.setup)); break;
    case 1: memcpy(&sCoop.textA, data, sizeof(sCoop.textA)); break;
    default: memcpy(&sCoop.textB, data, sizeof(sCoop.textB)); break;
    }
    sCoop.textA.text[TEXT_MAX - 1] = EOS;
    sCoop.textB.text[TEXT_MAX - 1] = EOS;
    return TRUE;
}

/* What a battle needs on either game, set after (host) or instead of
 * (helper) the trainer battle's own setup. */
static void BecomeCoop(void)
{
    sCoop.oneFoe = sCoop.setup.oneFoe;
    sCoop.vanillaFlags = sCoop.setup.vanillaFlags;
    sCoop.environment = sCoop.setup.environment;
    memset(&sCoop.results, 0, sizeof(sCoop.results));
    sCoop.results.magic = RESULTS_MAGIC;
    sCoop.running = TRUE;
    sCoop.begun = FALSE;
    gCoopBattle = TRUE;
    /* Battle Tower's link multis: two linked players against two foes run
     * by the master's AI, each foe from its half of the party. */
    gBattleTypeFlags = BATTLE_TYPE_TRAINER | BATTLE_TYPE_DOUBLE | BATTLE_TYPE_LINK
                     | BATTLE_TYPE_MULTI | BATTLE_TYPE_TOWER_LINK_MULTI;
    gMain.savedCallback = CB2_CoopBattle_End;
    gLinkType = LINKTYPE_BATTLE;
    gLinkPlayers[0].linkType = LINKTYPE_BATTLE;
    PrepareParty();
}

void CoopBattle_StartHost(void)
{
    sCoop.host = TRUE;
    sCoop.savedOpponentA = gTrainerBattleOpponent_A;
    sCoop.savedOpponentB = gTrainerBattleOpponent_B;
    CtrLog_Write(CTR_LOG_GAME, "coop: host starts against trainer %u%s", gTrainerBattleOpponent_A,
                 sCoop.setup.oneFoe ? "" : " and another");
    /* The trainer battle's own start (its flags, the trainers' flags after,
     * the transition, the music), then made a co-op one. */
    StartTrainerBattle();
    gTrainerBattleOpponent_B = sCoop.setup.opponentB;
    BecomeCoop();
}

void CoopBattle_StartHelper(void)
{
    sCoop.host = FALSE;
    sCoop.savedOpponentA = gTrainerBattleOpponent_A;
    sCoop.savedOpponentB = gTrainerBattleOpponent_B;
    gTrainerBattleOpponent_A = sCoop.setup.opponentA;
    gTrainerBattleOpponent_B = sCoop.setup.opponentB;
    {
        /* The defeat texts in this game's language when its scripts have
         * them, else the host's. */
        const u8 *a = ResolveTextRef(sCoop.setup.opponentA, sCoop.setup.textRefA);
        const u8 *b = sCoop.setup.oneFoe ? NULL : ResolveTextRef(sCoop.setup.opponentB, sCoop.setup.textRefB);

        CtrLog_Write(CTR_LOG_GAME, "coop: defeat texts %s%s", a ? "own" : "host's",
                     sCoop.setup.oneFoe ? "" : (b ? ", own" : ", host's"));
        BattleSetup_SetCoopLoseTexts(a ? a : sCoop.textA.text, b ? b : sCoop.textB.text);
    }
    CtrLog_Write(CTR_LOG_GAME, "coop: helper joins against trainer %u", gTrainerBattleOpponent_A);
    /* The music the start plays is the trainer's (pokemon.c, GetBattleBGM). */
    BecomeCoop();
    BattleSetup_CoopStartHelperBattle(sCoop.setup.transition);
}

/* ---- In the battle -------------------------------------------------------- */

/* A single trainer's party, made into slots 0-5 as a trainer battle alone
 * makes it, dealt over the two foe sides (link multis take each foe's
 * POKéMON from its half): its 1st, 3rd and 5th left, the others right. */
void CoopBattle_MakeEnemyParty(void)
{
    struct Pokemon made[PARTY_SIZE];
    u32 i;

    if (!sCoop.oneFoe)
        return;
    memcpy(made, gEnemyParty, sizeof(made));
    for (i = 0; i < MULTI_PARTY_SIZE; i++)
    {
        gEnemyParty[i] = made[i * 2];
        gEnemyParty[MULTI_PARTY_SIZE + i] = made[i * 2 + 1];
    }
}

u8 CoopBattle_Environment(u8 local)
{
    if (!COOP_BATTLE())
        return local;
    sCoop.begun = TRUE;   /* CB2_InitBattleInternal: the battle itself began */
    return sCoop.environment;
}

/* On the field, a co-op battle that began and never came back through
 * CB2_CoopBattle_End (a link error, a reset): forgotten, or every battle
 * after would be taken for one. */
bool8 CoopBattle_ForgetIfCutOff(void)
{
    if (!gCoopBattle || !sCoop.begun || gMain.callback2 != CB2_Overworld)
        return FALSE;
    CtrLog_Write(CTR_LOG_ERROR, "coop: the battle was cut off: forgotten");
    gCoopBattle = FALSE;
    sCoop.running = FALSE;
    sCoop.begun = FALSE;
    return TRUE;
}

void CoopBattle_NameFoes(void)
{
    /* A link player's name is shorter than a trainer's: cut. */
    StringCopyN(gLinkPlayers[2].name, gTrainers[gTrainerBattleOpponent_A].trainerName, PLAYER_NAME_LENGTH);
    gLinkPlayers[2].name[PLAYER_NAME_LENGTH] = EOS;
    StringCopyN(gLinkPlayers[3].name, gTrainers[gTrainerBattleOpponent_B].trainerName, PLAYER_NAME_LENGTH);
    gLinkPlayers[3].name[PLAYER_NAME_LENGTH] = EOS;
    gLinkPlayers[2].language = gLinkPlayers[3].language = GAME_LANGUAGE;
}

/* The first that can fight of each foe's half. */
void CoopBattle_SetFoePartyIndexes(void)
{
    u32 side, i;

    for (side = 0; side < 2; side++)
    {
        u8 battler = side == 0 ? B_POSITION_OPPONENT_LEFT : B_POSITION_OPPONENT_RIGHT;

        gBattlerPartyIndexes[battler] = side * MULTI_PARTY_SIZE;
        for (i = side * MULTI_PARTY_SIZE; i < (side + 1) * MULTI_PARTY_SIZE; i++)
            if (CanFight(&gEnemyParty[i]))
            {
                gBattlerPartyIndexes[battler] = i;
                break;
            }
    }
}

u16 CoopBattle_FoeTrainerPic(u8 battler)
{
    u16 trainer = (battler == B_POSITION_OPPONENT_LEFT || sCoop.oneFoe) ? gTrainerBattleOpponent_A : gTrainerBattleOpponent_B;

    return gTrainers[trainer].trainerPic;
}

void CoopBattle_RecordFaint(u8 battler)
{
    struct CoopFaint *f;
    u32 i;

    if (sCoop.results.count >= FAINTS_MAX)
        return;
    f = &sCoop.results.faints[sCoop.results.count++];
    memset(f, 0, sizeof(*f));
    f->species = gBattleMons[battler].species;
    f->level = gBattleMons[battler].level;
    f->personality = gBattleMons[battler].personality;
    f->sentIn = gSentPokesToOpponent[(battler & BIT_FLANK) >> 1];
    for (i = 0; i < PARTY_SIZE; i++)
        if (GetMonData(&gPlayerParty[i], MON_DATA_SPECIES) != SPECIES_NONE
         && GetMonData(&gPlayerParty[i], MON_DATA_HP) != 0)
            f->alive |= 1 << i;
    CtrLog_Write(CTR_LOG_GAME, "coop: foe %u (species %u, lv %u) fainted, fought by %02x, standing %02x",
                 battler, f->species, f->level, f->sentIn, f->alive);
}

void CoopBattle_RecordMoney(u32 money)
{
    sCoop.results.money = money;
}

/* ---- Back to the field ---------------------------------------------------- */

static void FieldCB_CoopResults(void);

void CB2_CoopBattle_End(void)
{
    switch (gMain.state)
    {
    case 0:
        sCoop.timer = 0;
        if (sCoop.host)
            sCoop.results.outcome = gBattleOutcome;
        gMain.state++;
        // fall through
    case 1:
        /* The host's list of what fainted, both ways (the helper's is only
         * a reply), as the battle's own blocks go. */
        if (!gReceivedRemoteLinkPlayers || ++sCoop.timer > END_TIMEOUT_FRAMES)
        {
            gMain.state = 3;
            break;
        }
        if (IsLinkTaskFinished() && SendBlock(BitmaskAllOtherLinkPlayers(), &sCoop.results, sizeof(sCoop.results)))
            gMain.state++;
        break;
    case 2:
        if (!gReceivedRemoteLinkPlayers || ++sCoop.timer > END_TIMEOUT_FRAMES)
        {
            gMain.state = 3;
            break;
        }
        if ((GetBlockReceivedStatus() & 3) == 3)
        {
            if (!sCoop.host)
            {
                const struct CoopResults *r = (const struct CoopResults *)gBlockRecvBuffer[0];

                if (r->magic == RESULTS_MAGIC && r->count <= FAINTS_MAX)
                    sCoop.results = *r;
            }
            ResetBlockReceivedFlags();
            gMain.state++;
        }
        break;
    case 3:
        if (!sCoop.host && sCoop.results.outcome == 0)
            sCoop.results.outcome = gBattleOutcome;
        if (gReceivedRemoteLinkPlayers)
            SetCloseLinkCallback();
        sCoop.timer = 0;
        gMain.state++;
        break;
    case 4:
        if (gReceivedRemoteLinkPlayers && ++sCoop.timer < END_TIMEOUT_FRAMES)
            break;
        CtrLog_Write(CTR_LOG_GAME, "coop: battle over (outcome %u, %u foes fainted, prize %u)",
                     sCoop.results.outcome, sCoop.results.count, sCoop.results.money);
        OverworldActivity_CoopLinkClosed();
        RestoreParty();
        gCoopBattle = FALSE;
        sCoop.begun = FALSE;
        if (!sCoop.host)
        {
            gTrainerBattleOpponent_A = sCoop.savedOpponentA;
            gTrainerBattleOpponent_B = sCoop.savedOpponentB;
        }
        else
        {
            /* The trainers' flags are set from these (one foe: B was A). */
            gTrainerBattleOpponent_B = sCoop.savedOpponentB;
        }
        gMain.state = 0;
        gMain.inBattle = FALSE;
        StopMapMusic();
        SetMainCallback1(CB1_Overworld);
        gFieldCallback = FieldCB_CoopResults;
        SetMainCallback2(CB2_ReturnToField);
        return;
    }
    RunTasks();
}

/* ---- The battle's EXP, on each game --------------------------------------- */

enum
{
    R_START,
    R_NEXT_MON,
    R_LEVEL,
    R_LEARN,
    R_REPLACE_ASK,
    R_REPLACE_ANSWER,
    R_STOP_ASK,
    R_STOP_ANSWER,
    R_FORGET,
    R_SUMMARY,
    R_SUMMARY_BACK,
    R_EVOLVE,
    R_FINISH,
    R_WHITE_OUT,
};

enum { WAIT_NONE, WAIT_PRESS, WAIT_PRINTED };

static struct
{
    u8 state;
    u8 next;           /* the state after the message */
    u8 wait;
    u8 slot;           /* party slot being given its EXP */
    bool8 firstMove;
    bool8 printing;
    bool8 fanfare;
    u8 leveled;        /* party slots that grew a level */
    u8 evolveSlot;
    u32 exp[PARTY_SIZE];
} sR;

static void Task_CoopResults(u8 taskId);

static const char *const sGainedExp = CTR_TEXT(
    "%1 gained\n%2 EXP. Points!",
    "¡%1 ha ganado\n%2 puntos de EXP.!",
    "%1 gagne\n%2 points EXP.!",
    "%1 ha guadagnato\n%2 punti esperienza!",
    "%1 ganhou\n%2 pontos de EXP.!",
    "%1 erhält\n%2 E.-Punkte!",
    "%1 gained\n%2 EXP. Points!");

/* sGainedExp with gStringVar1 and gStringVar2 put in, into gStringVar4. */
static void ComposeGainedExp(void)
{
    const char *src = sGainedExp;
    u8 *out = gStringVar4;
    u8 *end = gStringVar4 + 200;
    char part[64];

    while (*src != '\0' && out < end)
    {
        size_t n = strcspn(src, "%\n");

        if (n > sizeof(part) - 1)
            n = sizeof(part) - 1;
        memcpy(part, src, n);
        part[n] = '\0';
        out += CtrLocale_ToGame(out, end - out, part);
        src += n;
        if (src[0] == '%' && (src[1] == '1' || src[1] == '2'))
        {
            out = StringCopy(out, src[1] == '1' ? gStringVar1 : gStringVar2);
            src += 2;
        }
        else if (*src == '\n')
        {
            *out++ = CHAR_NEWLINE;
            src++;
        }
        else if (*src != '\0')
        {
            src++;
        }
    }
    *out = EOS;
}

static void Say(const u8 *text, u8 wait, u8 next)
{
    StringExpandPlaceholders(gStringVar4, text);
    if (!IsFieldMessageBoxHidden())
        HideFieldMessageBox();
    ShowFieldMessage(gStringVar4);
    sR.wait = wait;
    sR.next = next;
    sR.printing = TRUE;
}

static void SayComposed(u8 next)
{
    if (!IsFieldMessageBoxHidden())
        HideFieldMessageBox();
    ShowFieldMessage(gStringVar4);
    sR.wait = WAIT_PRESS;
    sR.next = next;
    sR.printing = TRUE;
}

/* The trainer's party slot s, as this game's half of the battle saw it. */
static bool8 InBattle(u32 s, u32 *bit)
{
    u32 base = sCoop.host ? 0 : MULTI_PARTY_SIZE;
    u32 i;

    for (i = 0; i < MULTI_PARTY_SIZE; i++)
        if (sCoop.order[i] == s)
        {
            *bit = 1 << (base + i);
            return TRUE;
        }
    return FALSE;
}

static u8 HoldEffectOf(struct Pokemon *mon)
{
    u16 item = GetMonData(mon, MON_DATA_HELD_ITEM);

    if (item == ITEM_ENIGMA_BERRY)
        return gSaveBlock1Ptr->enigmaBerry.holdEffect;
    return GetItemHoldEffect(item);
}

/* What getexp would have given, foe by foe, this game's POKéMON being the
 * player's whole party: those in the battle stood and fought as the list
 * says, the others stood if they can fight. EVs go now, as in the battle. */
static void WorkOutExp(void)
{
    bool8 partyShare = CtrExtras_Get("exp_share") != 0;
    u32 f, s;

    memset(sR.exp, 0, sizeof(sR.exp));
    for (f = 0; f < sCoop.results.count && f < FAINTS_MAX; f++)
    {
        const struct CoopFaint *faint = &sCoop.results.faints[f];
        bool8 alive[PARTY_SIZE], fought[PARTY_SIZE];
        u32 viaSentIn = 0, viaExpShare = 0, calculatedExp, exp, shareExp;

        if (faint->species == SPECIES_NONE || faint->species >= NUM_SPECIES)
            continue;
        for (s = 0; s < PARTY_SIZE; s++)
        {
            struct Pokemon *mon = &gPlayerParty[s];
            u32 bit;

            alive[s] = fought[s] = FALSE;
            if (GetMonData(mon, MON_DATA_SPECIES) == SPECIES_NONE || GetMonData(mon, MON_DATA_IS_EGG))
                continue;
            if (InBattle(s, &bit))
            {
                alive[s] = (faint->alive & bit) != 0;
                fought[s] = (faint->sentIn & bit) != 0;
            }
            else
            {
                alive[s] = GetMonData(mon, MON_DATA_HP) != 0;
            }
            if (!alive[s])
                continue;
            if (fought[s])
                viaSentIn++;
            if (HoldEffectOf(mon) == HOLD_EFFECT_EXP_SHARE)
                viaExpShare++;
        }

        calculatedExp = gSpeciesInfo[faint->species].expYield * faint->level / 7;
        if (partyShare)
        {
            exp = calculatedExp ? calculatedExp : 1;
            shareExp = calculatedExp / 2 ? calculatedExp / 2 : 1;
        }
        else if (viaExpShare)
        {
            exp = viaSentIn ? calculatedExp / 2 / viaSentIn : 0;
            if (exp == 0)
                exp = 1;
            shareExp = calculatedExp / 2 / viaExpShare;
            if (shareExp == 0)
                shareExp = 1;
        }
        else
        {
            exp = viaSentIn ? calculatedExp / viaSentIn : 0;
            if (exp == 0)
                exp = 1;
            shareExp = 0;
        }

        for (s = 0; s < PARTY_SIZE; s++)
        {
            struct Pokemon *mon = &gPlayerParty[s];
            u8 holdEffect;
            u32 gain;

            if (!alive[s])
                continue;
            holdEffect = HoldEffectOf(mon);
            if (!partyShare && holdEffect != HOLD_EFFECT_EXP_SHARE && !fought[s])
                continue;
            if (GetMonData(mon, MON_DATA_LEVEL) == MAX_LEVEL)
                continue;
            gain = fought[s] ? exp : 0;
            if (partyShare)
            {
                if (!fought[s])
                    gain = shareExp;
            }
            else if (holdEffect == HOLD_EFFECT_EXP_SHARE)
            {
                gain += shareExp;
            }
            if (holdEffect == HOLD_EFFECT_LUCKY_EGG)
                gain = gain * 150 / 100;
            gain = gain * 150 / 100;            /* a trainer battle */
            if (IsTradedMon(mon))
                gain = gain * 150 / 100;
            sR.exp[s] += gain;
            MonGainEVs(mon, faint->species);
        }
    }
}

static void SeenFoes(void)
{
    u32 f;

    for (f = 0; f < sCoop.results.count && f < FAINTS_MAX; f++)
        if (sCoop.results.faints[f].species != SPECIES_NONE && sCoop.results.faints[f].species < NUM_SPECIES)
            HandleSetPokedexFlag(SpeciesToNationalPokedexNum(sCoop.results.faints[f].species), FLAG_SET_SEEN,
                                 sCoop.results.faints[f].personality);
}

static bool8 Won(void)
{
    return sCoop.results.outcome == B_OUTCOME_WON;
}

static void FieldCB_CoopResults(void)
{
    LockPlayerFieldControls();
    Overworld_PlaySpecialMapMusic();
    FadeInFromBlack();
    memset(&sR, 0, sizeof(sR));
    sR.state = R_START;
    CreateTask(Task_CoopResults, 10);
}

/* Back from the summary screen or an evolution: on with the results. */
static void FieldCB_CoopResume(void)
{
    LockPlayerFieldControls();
    Overworld_PlaySpecialMapMusic();
    FadeInFromBlack();
    CreateTask(Task_CoopResults, 10);
}

static void CB2_CoopResume(void)
{
    gFieldCallback = FieldCB_CoopResume;
    SetMainCallback2(CB2_ReturnToField);
}

static void BufferMonAndMove(struct Pokemon *mon, u16 move)
{
    GetMonData(mon, MON_DATA_NICKNAME, gStringVar1);
    StringGet_Nickname(gStringVar1);
    StringCopy(gStringVar2, gMoveNames[move]);
}

static void Finish(void)
{
    if (!IsFieldMessageBoxHidden())
        HideFieldMessageBox();
    sCoop.running = FALSE;
    if (!Won())
    {
        /* As a trainer battle lost: the POKéMON CENTER (after the EXP the
         * battle gave on the way). */
        CtrLog_Write(CTR_LOG_GAME, "coop: lost, whiting out");
        FadeScreen(FADE_TO_BLACK, 0);
        sR.state = R_WHITE_OUT;
        return;
    }
    if (sCoop.host)
    {
        BattleSetup_CoopWon(sCoop.rematch);
        gSpecialVar_Result = sCoop.results.outcome;
        CtrLog_Write(CTR_LOG_GAME, "coop: won, the trainer's script goes on");
        OverworldActivity_CoopDone(FALSE);
        ScriptContext_Enable();
    }
    else
    {
        if (sCoop.results.money)
            AddMoney(&gSaveBlock1Ptr->money, sCoop.results.money);
        OverworldActivity_CoopDone(TRUE);
    }
}

static void Task_CoopResults(u8 taskId)
{
    struct Pokemon *mon = &gPlayerParty[sR.slot < PARTY_SIZE ? sR.slot : 0];

    if (gPaletteFade.active || !IsWeatherNotFadingIn())
        return;
    if (sR.fanfare)
    {
        if (!IsFanfareTaskInactive())
            return;
        sR.fanfare = FALSE;
    }
    if (sR.printing)
    {
        if (!IsFieldMessageBoxHidden())
            return;   /* still printing */
        if (sR.wait == WAIT_PRESS && !JOY_NEW(A_BUTTON | B_BUTTON))
            return;
        sR.printing = FALSE;
        sR.state = sR.next;
        return;
    }

    switch (sR.state)
    {
    case R_START:
        SeenFoes();
        WorkOutExp();
        sR.slot = 0;
        sR.state = R_NEXT_MON;
        break;
    case R_NEXT_MON:
        while (sR.slot < PARTY_SIZE && sR.exp[sR.slot] == 0)
            sR.slot++;
        if (sR.slot >= PARTY_SIZE)
        {
            sR.evolveSlot = 0;
            sR.state = R_EVOLVE;
            break;
        }
        mon = &gPlayerParty[sR.slot];
        GetMonData(mon, MON_DATA_NICKNAME, gStringVar1);
        StringGet_Nickname(gStringVar1);
        ConvertIntToDecimalStringN(gStringVar2, sR.exp[sR.slot], STR_CONV_MODE_LEFT_ALIGN, 6);
        ComposeGainedExp();
        SayComposed(R_LEVEL);
        break;
    case R_LEVEL:
    {
        u8 growth = gSpeciesInfo[GetMonData(mon, MON_DATA_SPECIES)].growthRate;
        u8 level = GetMonData(mon, MON_DATA_LEVEL);
        u32 exp = GetMonData(mon, MON_DATA_EXP);
        u32 target = exp + sR.exp[sR.slot];

        if (target > gExperienceTables[growth][MAX_LEVEL])
            target = gExperienceTables[growth][MAX_LEVEL];
        if (level < MAX_LEVEL && target >= gExperienceTables[growth][level + 1])
        {
            /* One level at a time, as the battle's EXP bar grows them. */
            u32 next = gExperienceTables[growth][level + 1];

            sR.exp[sR.slot] = target - next;
            SetMonData(mon, MON_DATA_EXP, &next);
            CalculateMonStats(mon);
            AdjustFriendship(mon, FRIENDSHIP_EVENT_GROW_LEVEL);
            sR.leveled |= 1 << sR.slot;
            GetMonData(mon, MON_DATA_NICKNAME, gStringVar1);
            StringGet_Nickname(gStringVar1);
            ConvertIntToDecimalStringN(gStringVar2, GetMonData(mon, MON_DATA_LEVEL), STR_CONV_MODE_LEFT_ALIGN, 3);
            PlayFanfare(MUS_LEVEL_UP);
            sR.fanfare = TRUE;
            sR.firstMove = TRUE;
            Say(gText_PkmnElevatedToLvVar2, WAIT_PRESS, R_LEARN);
        }
        else
        {
            SetMonData(mon, MON_DATA_EXP, &target);
            CalculateMonStats(mon);
            sR.exp[sR.slot] = 0;
            sR.slot++;
            sR.state = R_NEXT_MON;
        }
        break;
    }
    case R_LEARN:
    {
        u16 move = MonTryLearningNewMove(mon, sR.firstMove);

        sR.firstMove = FALSE;
        if (move == MOVE_NONE)
        {
            sR.state = R_LEVEL;
        }
        else if (move == MON_ALREADY_KNOWS_MOVE)
        {
            /* the next one */
        }
        else if (move == MON_HAS_MAX_MOVES)
        {
            sR.state = R_REPLACE_ASK;
        }
        else
        {
            BufferMonAndMove(mon, move);
            PlayFanfare(MUS_LEVEL_UP);
            sR.fanfare = TRUE;
            Say(gText_PkmnLearnedMove3, WAIT_PRESS, R_LEARN);
        }
        break;
    }
    case R_REPLACE_ASK:
        BufferMonAndMove(mon, gMoveToLearn);
        Say(gText_PkmnNeedsToReplaceMove, WAIT_NONE, R_REPLACE_ANSWER);
        sR.state = R_REPLACE_ANSWER;
        break;
    case R_REPLACE_ANSWER:
        if (sR.next == R_REPLACE_ANSWER)
        {
            DisplayYesNoMenuDefaultYes();
            sR.next = 0xFF;
            break;
        }
        switch (Menu_ProcessInputNoWrapClearOnChoose())
        {
        case 0:
            BufferMonAndMove(mon, gMoveToLearn);
            Say(gText_WhichMoveToForget, WAIT_NONE, R_SUMMARY);
            break;
        case 1:
        case MENU_B_PRESSED:
            sR.state = R_STOP_ASK;
            break;
        }
        break;
    case R_STOP_ASK:
        BufferMonAndMove(mon, gMoveToLearn);
        Say(gText_StopLearningMove2, WAIT_NONE, R_STOP_ANSWER);
        sR.state = R_STOP_ANSWER;
        break;
    case R_STOP_ANSWER:
        if (sR.next == R_STOP_ANSWER)
        {
            DisplayYesNoMenuDefaultYes();
            sR.next = 0xFF;
            break;
        }
        switch (Menu_ProcessInputNoWrapClearOnChoose())
        {
        case 0:
            BufferMonAndMove(mon, gMoveToLearn);
            Say(gText_MoveNotLearned, WAIT_NONE, R_LEARN);
            break;
        case 1:
        case MENU_B_PRESSED:
            sR.state = R_REPLACE_ASK;
            break;
        }
        break;
    case R_SUMMARY:
        /* The summary screen picks the move to forget, as after a level up
         * in the party menu. The fade first. */
        if (!IsFieldMessageBoxHidden())
            HideFieldMessageBox();
        FadeScreen(FADE_TO_BLACK, 0);
        sR.state = R_SUMMARY_BACK;
        sR.next = 0xFE;
        break;
    case R_SUMMARY_BACK:
        if (sR.next == 0xFE)
        {
            /* Faded: off to the summary screen. */
            sR.next = 0;
            CleanupOverworldWindowsAndTilemaps();
            DestroyTask(taskId);
            ShowSelectMovePokemonSummaryScreen(gPlayerParty, sR.slot, gPlayerPartyCount - 1, CB2_CoopResume, gMoveToLearn);
            return;
        }
        else
        {
            u8 moveSlot = GetMoveSlotToReplace();

            if (moveSlot >= MAX_MON_MOVES)
            {
                sR.state = R_STOP_ASK;
            }
            else
            {
                u16 old = GetMonData(mon, MON_DATA_MOVE1 + moveSlot);

                if (IsHMMove2(old))
                {
                    Say(gText_HMMovesCantBeForgotten2, WAIT_PRESS, R_REPLACE_ASK);
                }
                else
                {
                    BufferMonAndMove(mon, old);
                    RemoveMonPPBonus(mon, moveSlot);
                    SetMonMoveSlot(mon, gMoveToLearn, moveSlot);
                    sR.state = R_FORGET;
                    Say(gText_12PoofForgotMove, WAIT_NONE, R_FORGET);
                }
            }
        }
        break;
    case R_FORGET:
        BufferMonAndMove(mon, gMoveToLearn);
        PlayFanfare(MUS_LEVEL_UP);
        sR.fanfare = TRUE;
        Say(gText_PkmnLearnedMove3, WAIT_PRESS, R_LEARN);
        break;
    case R_EVOLVE:
        if (!IsFieldMessageBoxHidden())
            HideFieldMessageBox();
        /* As after a battle won (a level gained on a loss evolves nothing). */
        while (Won() && sR.evolveSlot < PARTY_SIZE)
        {
            u8 s = sR.evolveSlot++;
            u16 species;

            if (!(sR.leveled & (1 << s)))
                continue;
            species = GetEvolutionTargetSpecies(&gPlayerParty[s], EVO_MODE_NORMAL, 0);
            if (species != SPECIES_NONE)
            {
                CtrLog_Write(CTR_LOG_GAME, "coop: party slot %u evolves", s);
                CleanupOverworldWindowsAndTilemaps();
                DestroyTask(taskId);
                gCB2_AfterEvolution = CB2_CoopResume;
                BeginEvolutionScene(&gPlayerParty[s], species, TRUE, s);
                return;
            }
        }
        sR.state = R_FINISH;
        break;
    case R_FINISH:
        DestroyTask(taskId);
        Finish();
        if (sR.state == R_WHITE_OUT)
            CreateTask(Task_CoopResults, 10);
        break;
    case R_WHITE_OUT:
        /* Faded to black (checked above). */
        DestroyTask(taskId);
        OverworldActivity_CoopDone(FALSE);
        gMain.state = 0;
        SetMainCallback2(CB2_WhiteOut);
        break;
    }
}
