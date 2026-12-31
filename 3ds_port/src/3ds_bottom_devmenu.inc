/*
 * Included by 3ds_bottom_ui.c. Development only: a menu opened where the
 * player stands, for `am start ... --es menu NAME` (MainActivity, debuggable
 * builds only). A small script of the game's own commands, so the screen
 * comes up and goes away as it does from the person or PC that opens it. The
 * party and the Frontier's data come back after the Rental Pokémon.
 *
 * Four go to a place instead, for what cannot be seen from anywhere else:
 * "base" (a Secret Base of the player's own, with decorations to put up),
 * "pyramidfloor" (a floor of the Battle Pyramid, items in its bag), there
 * "wild" (a wild Pokémon at once, for the bag in a battle), and "union" (the
 * Union Room, no attendant before it), there "board" (its TRADING BOARD with
 * offers of nobody). They change the game under way, so from the first of
 * them on nothing is written to the save file until the app starts again
 * (CtrScenario_HoldSaves): the game says it saved, into memory only.
 *
 * "evolution" too: a Mudkip of nobody's evolves, with a fifth move to learn,
 * for the scene's questions; "battleevolution", after a battle it wins.
 */
#include <stdatomic.h>
#include "battle_factory.h"
#include "battle_setup.h"
#include "berry_blender.h"
#include "contest.h"
#include "battle_pyramid_bag.h"
#include "battle_pyramid.h"
#include "decoration_inventory.h"
#include "event_scripts.h"
#include "evolution_scene.h"
#include "field_control_avatar.h"
#include "load_save.h"
#include "party_menu.h"
#include "script_pokemon_util.h"
#include "secret_base.h"
#include "wild_encounter.h"
#include "constants/battle_pyramid.h"
#include "constants/secret_bases.h"
#include "union_room.h"
#include "constants/decorations.h"
#include "constants/union_room.h"
#include "field_specials.h"
#include "constants/battle_factory.h"
#include "constants/contest.h"
#include "constants/moves.h"
#include "constants/field_weather.h"
#include "constants/field_specials.h"
#include "constants/script_menu.h"

extern const u32 gSpecials[];
void CallBattleFactoryFunction(void);
void ShowEasyChatScreen(void);
void PlayerPC(void);
void ShowPokemonStorageSystemPC(void);
void TeachMoveRelearnerMove(void);
void ShowFrontierExchangeCornerItemIconWindow(void);
void CloseFrontierExchangeCornerItemIconWindow(void);
void CtrPlayerPc_DevOpen(bool8 decoration);
void TryJoinLinkGroup(void);
void TryBecomeLinkLeader(void);
void SetPlayerSecretBase(void);
bool8 CtrUnionRoom_DevBoard(void);

enum
{
    DEV_NONE, DEV_YESNO, DEV_CHOICE, DEV_GRID, DEV_LIST, DEV_PC, DEV_STORAGE, DEV_RELEARNER, DEV_POKEBLOCKS,
    DEV_EASYCHAT, DEV_BLENDER, DEV_CONTEST, DEV_FACTORY, DEV_SWAP, DEV_SHOP,
    DEV_MAILBOX, DEV_DECOR, DEV_PYRAMID, DEV_PYRAMID_BAG, DEV_GROUP, DEV_LEADER,
    DEV_BASE, DEV_PYRAMID_FLOOR, DEV_WILD, DEV_UNION, DEV_BOARD, DEV_EVOLUTION, DEV_BATTLE_EVOLUTION, DEV_COUNT
};

static const char *const sDevNames[DEV_COUNT] =
{
    "", "yesno", "choice", "grid", "list", "pc", "storage", "relearner", "pokeblocks",
    "easychat", "blender", "contest", "factory", "swap", "shop",
    "mailbox", "decor", "pyramid", "pyramidbag", "group", "leader",
    "base", "pyramidfloor", "wild", "union", "board", "evolution", "battleevolution"
};

static _Atomic int sDevAsked;
static u8 sDevScript[96];
static const u8 *sDevRun;   /* what DevBuild leaves to run: sDevScript, a script of the game's, or nothing */
static u8 sDevAt;
static u8 sDevText[40];
static struct Pokemon sDevParty[PARTY_SIZE];
static u8 sDevPartyCount;
static struct BattleFrontier sDevFrontier;
static u16 sDevFrontierMode;

/* Java's thread. The menu waits until the player can walk. */
void CtrBottom_DevMenu(const char *name)
{
    int i;

    for (i = 1; i < DEV_COUNT; i++)
        if (!strcmp(name, sDevNames[i]))
        {
            atomic_store(&sDevAsked, i);
            return;
        }
    CtrLog_Write(CTR_LOG_VIDEO, "dev menu: no \"%s\"", name);
}

static void Dev8(u8 value)
{
    sDevScript[sDevAt++] = value;
}

static void Dev16(u16 value)
{
    Dev8(value);
    Dev8(value >> 8);
}

static void Dev32(const void *ptr)
{
    u32 value = (u32)(uintptr_t)ptr;

    Dev16(value);
    Dev16(value >> 16);
}

static void DevSetVar(u16 var, u16 value)
{
    Dev8(0x16);
    Dev16(var);
    Dev16(value);
}

/* As a special, which CtrScript_WindowNext looks for after a fade. */
static void DevSpecial(void (*func)(void))
{
    u16 i;

    for (i = 0; i < 1000; i++)
        if (PTR32(gSpecials[i]) == (void *)func)
            break;
    Dev8(0x25);
    Dev16(i);
}

static void DevNative(void (*func)(void))
{
    Dev8(0x23);
    Dev32(func);
}

static void DevMessage(const char *text)
{
    StringCopy(sDevText, Ascii(text));
    Dev8(0x67);
    Dev32(sDevText);
    Dev8(0x66);
}

#define DevFade()     (Dev8(0x97), Dev8(FADE_TO_BLACK))
#define DevWait()     Dev8(0x27)

static void DevOpenPokeblocks(void)
{
    OpenPokeblockCase(PBLOCK_CASE_FIELD, CB2_ReturnToFieldContinueScript);
}

static void DevRestore(void)
{
    memcpy(gPlayerParty, sDevParty, sizeof(sDevParty));
    gPlayerPartyCount = sDevPartyCount;
    gSaveBlock2Ptr->frontier = sDevFrontier;
    VarSet(VAR_FRONTIER_BATTLE_MODE, sDevFrontierMode);
}

/* The PC's letters and decorations, as they were. */
static struct
{
    struct Mail mail[MAIL_COUNT - PARTY_SIZE];
    u8 decor[offsetof(struct SaveBlock1, decorationCushions) + sizeof(gSaveBlock1Ptr->decorationCushions)
             - offsetof(struct SaveBlock1, decorationDesks)];
    u8 room[sizeof(gSaveBlock1Ptr->playerRoomDecorations)], roomAt[sizeof(gSaveBlock1Ptr->playerRoomDecorationPositions)];
} sDevHome;

static void DevHomeCopy(bool8 back)
{
    #define DEV_COPY(kept, own) memcpy(back ? (void *)(own) : (void *)(kept), back ? (void *)(kept) : (void *)(own), sizeof(kept))
    DEV_COPY(sDevHome.mail, &gSaveBlock1Ptr->mail[PARTY_SIZE]);
    DEV_COPY(sDevHome.decor, gSaveBlock1Ptr->decorationDesks);
    DEV_COPY(sDevHome.room, gSaveBlock1Ptr->playerRoomDecorations);
    DEV_COPY(sDevHome.roomAt, gSaveBlock1Ptr->playerRoomDecorationPositions);
    #undef DEV_COPY
}

static void DevRestoreHome(void)
{
    DevHomeCopy(TRUE);
}

static void DevRestoreFrontier(void)
{
    gSaveBlock2Ptr->frontier = sDevFrontier;
}

static void DevOpenMailbox(void)
{
    static const char *const names[] = {"MAY", "WALLY", "STEVEN", "KAY", "EDGAR"};
    static const u16 letters[] = {ITEM_HARBOR_MAIL, ITEM_ORANGE_MAIL, ITEM_BEAD_MAIL, ITEM_WAVE_MAIL, ITEM_RETRO_MAIL};
    u8 i, j;

    DevHomeCopy(FALSE);
    for (i = PARTY_SIZE; i < MAIL_COUNT && gSaveBlock1Ptr->mail[i].itemId == ITEM_NONE; i++)
        ;
    for (j = 0; i == MAIL_COUNT && j < ARRAY_COUNT(letters); j++)
    {
        struct Mail *mail = &gSaveBlock1Ptr->mail[PARTY_SIZE + j];

        for (u8 k = 0; k < MAIL_WORDS_COUNT; k++)
            mail->words[k] = EC_EMPTY_WORD;
        StringCopy(mail->playerName, Ascii(names[j]));
        mail->species = SPECIES_WINGULL;
        mail->itemId = letters[j];
    }
    CtrPlayerPc_DevOpen(FALSE);
}

/* One of each kind of picture, over what there is. */
static void DevStockDecor(void)
{
    static const u8 some[] = {DECOR_SMALL_DESK, DECOR_HEAVY_DESK, DECOR_POKEMON_CHAIR, DECOR_BIG_PLANT, DECOR_RED_BRICK, DECOR_BLUE_BALLOON,
                              DECOR_RED_TENT, DECOR_SOLID_BOARD, DECOR_SLIDE, DECOR_TV, DECOR_SILVER_SHIELD, DECOR_FENCE_WIDTH,
                              DECOR_GLASS_ORNAMENT, DECOR_SAND_ORNAMENT, DECOR_SURF_MAT, DECOR_BALL_POSTER, DECOR_LONG_POSTER,
                              DECOR_PIKACHU_DOLL, DECOR_SNORLAX_DOLL, DECOR_PIKA_CUSHION};

    for (u8 i = 0; i < ARRAY_COUNT(some); i++)
        DecorationAdd(some[i]);
}

static void DevOpenDecor(void)
{
    DevHomeCopy(FALSE);
    DevStockDecor();
    CtrPlayerPc_DevOpen(TRUE);
}

/* The player's Secret Base, or one of theirs in a red cave if they have none:
 * in through its door, as from the map, and out of it to where they stood. */
static void DevGoToBase(void)
{
    bool8 has = gSaveBlock1Ptr->secretBases[0].secretBaseId != 0;

    CtrScenario_HoldSaves();
    gSpecialVar_0x8004 = has ? gSaveBlock1Ptr->secretBases[0].secretBaseId : SECRET_BASE_RED_CAVE1_1;
    TrySetCurSecretBase();
    if (!has)
        SetPlayerSecretBase();
    VarSet(VAR_CURRENT_SECRET_BASE, 0);
    DevStockDecor();
    sDevRun = SecretBase_EventScript_Enter;
}

static void DevStockPyramid(void)
{
    static const u16 some[] = {ITEM_HYPER_POTION, ITEM_FULL_HEAL, ITEM_ETHER, ITEM_REVIVE, ITEM_X_ATTACK, ITEM_LUM_BERRY,
                               ITEM_MAX_POTION, ITEM_ELIXIR, ITEM_GUARD_SPEC, ITEM_LEFTOVERS};

    sDevFrontier = gSaveBlock2Ptr->frontier;
    memset(&gSaveBlock2Ptr->frontier.pyramidBag, 0, sizeof(gSaveBlock2Ptr->frontier.pyramidBag));
    for (u8 i = 0; i < ARRAY_COUNT(some); i++)
        AddPyramidBagItem(some[i], 1 + i % 3);
    InitBattlePyramidBagCursorPosition();
}

/* As from the Pyramid's own menu; what USE and GIVE do belongs to its floors. */
static void DevOpenPyramidBag(void)
{
    GoToBattlePyramidBagMenu(PYRAMIDBAG_LOC_FIELD, CB2_ReturnToFieldContinueScript);
}

static void DevWarp(u16 map, s16 x, s16 y)
{
    Dev8(0x39); // warp
    Dev8(map >> 8);
    Dev8(map);
    Dev8(WARP_ID_NONE);
    Dev16(x);
    Dev16(y);
    DevWait();
    Dev8(0x02); // end
}

static void DevPyramidCall(u16 which)
{
    gSpecialVar_0x8004 = which;
    CallBattlePyramidFunction();
}

/* What the lobby does before the first floor (BattleFrontier_BattlePyramidLobby),
 * with the party's first three; the first of them hurt, for USE. */
static bool8 DevGoToPyramid(void)
{
    u16 hp;

    if (gPlayerPartyCount < FRONTIER_PARTY_SIZE)
        return FALSE;
    CtrScenario_HoldSaves();
    VarSet(VAR_FRONTIER_FACILITY, FRONTIER_FACILITY_PYRAMID);
    VarSet(VAR_FRONTIER_BATTLE_MODE, FRONTIER_MODE_SINGLES);
    gSaveBlock2Ptr->frontier.lvlMode = FRONTIER_LVL_50;
    HealPlayerParty();
    hp = GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL) / 2 + 1;
    SetMonData(&gPlayerParty[0], MON_DATA_HP, &hp);
    SavePlayerParty();
    for (u8 i = 0; i < FRONTIER_PARTY_SIZE; i++)
    {
        gSaveBlock2Ptr->frontier.selectedPartyMons[i] = i + 1;
        gSelectedOrderFromParty[i] = i + 1;
    }
    DevPyramidCall(BATTLE_PYRAMID_FUNC_INIT);
    DevStockPyramid();
    DevPyramidCall(BATTLE_PYRAMID_FUNC_SEED_FLOOR);
    DevPyramidCall(BATTLE_PYRAMID_FUNC_SET_TRAINERS);
    ReducePlayerPartyToSelectedMons();
    gSpecialVar_Result = 0;
    DevWarp(MAP_BATTLE_FRONTIER_BATTLE_PYRAMID_FLOOR, 1, 1);
    return TRUE;
}

static void DevMudkip(u8 level)
{
    CreateMon(&gPlayerParty[0], SPECIES_MUDKIP, level, USE_RANDOM_IVS, FALSE, 0, OT_ID_PLAYER_ID, 0);
}

/* A point short of the level it evolves at. */
static void DevBattleEvolve(void)
{
    u32 exp;

    CtrScenario_HoldSaves();
    DevMudkip(16);
    exp = GetMonData(&gPlayerParty[0], MON_DATA_EXP, NULL) - 1;
    DevMudkip(15);
    SetMonData(&gPlayerParty[0], MON_DATA_EXP, &exp);
    CreateScriptedWildMon(SPECIES_WURMPLE, 3, ITEM_NONE);
    BattleSetup_StartScriptedWildBattle();
}

static void DevEvolve(void)
{
    CtrScenario_HoldSaves();
    DevMudkip(16);
    gCB2_AfterEvolution = CB2_ReturnToFieldContinueScript;
    BeginEvolutionScene(&gPlayerParty[0], SPECIES_MARSHTOMP, TRUE, 0);
}

static void DevFactoryCall(u16 which)
{
    gSpecialVar_0x8004 = which;
    CallBattleFactoryFunction();
}

/* Six Pokémon to rent; for the swap the first three are the player's and
 * the others the beaten opponent's. */
static void DevFactory(bool8 swap)
{
    memcpy(sDevParty, gPlayerParty, sizeof(sDevParty));
    sDevPartyCount = gPlayerPartyCount;
    sDevFrontier = gSaveBlock2Ptr->frontier;
    sDevFrontierMode = VarGet(VAR_FRONTIER_BATTLE_MODE);
    VarSet(VAR_FRONTIER_BATTLE_MODE, FRONTIER_MODE_SINGLES);
    gSaveBlock2Ptr->frontier.lvlMode = FRONTIER_LVL_50;
    gSaveBlock2Ptr->frontier.curChallengeBattleNum = 0;
    memset(gSaveBlock2Ptr->frontier.rentalMons, 0, sizeof(gSaveBlock2Ptr->frontier.rentalMons));
    DevFactoryCall(BATTLE_FACTORY_FUNC_GENERATE_RENTAL_MONS);
    if (swap)
    {
        gSpecialVar_0x8005 = 0;
        DevFactoryCall(BATTLE_FACTORY_FUNC_SET_PARTIES);
        gPlayerPartyCount = FRONTIER_PARTY_SIZE;
    }
    DevSetVar(VAR_0x8004, swap ? BATTLE_FACTORY_FUNC_SWAP_RENT_MONS : BATTLE_FACTORY_FUNC_SELECT_RENT_MONS);
    DevFade();
    DevSpecial(CallBattleFactoryFunction);
    DevWait();
    DevNative(DevRestore);
}

/* The first Pokémon that can: to relearn a move, or to enter a contest. */
static bool8 DevChooseMon(bool8 contest)
{
    u8 i;

    for (i = 0; i < gPlayerPartyCount; i++)
    {
        struct Pokemon *mon = &gPlayerParty[i];

        if (GetMonData(mon, MON_DATA_IS_EGG, NULL) || !GetMonData(mon, MON_DATA_HP, NULL))
            continue;
        if (!contest && GetNumberOfRelearnableMoves(mon) == 0)
            continue;
        gSpecialVar_0x8004 = i;
        gContestMonPartyIndex = i;
        return TRUE;
    }
    return FALSE;
}

static bool8 DevBuild(int which)
{
    static const u16 stock[] = {ITEM_POKE_BALL, ITEM_GREAT_BALL, ITEM_POTION, ITEM_SUPER_POTION, ITEM_ANTIDOTE,
                                ITEM_PARALYZE_HEAL, ITEM_ESCAPE_ROPE, ITEM_REPEL, ITEM_NONE};
    static const struct Pokeblock blocks[] = {{PBLOCK_CLR_RED, 20, 0, 0, 0, 0, 20}, {PBLOCK_CLR_BLUE, 0, 18, 0, 0, 0, 22},
                                              {PBLOCK_CLR_PURPLE, 14, 12, 0, 0, 0, 25}};
    u8 i;

    sDevAt = 0;
    sDevRun = sDevScript;
    Dev8(0x69); // lockall
    switch (which)
    {
    case DEV_YESNO:
        DevMessage("Is this YES/NO all right?");
        Dev8(0x6e);
        Dev8(20);
        Dev8(8);
        break;
    case DEV_CHOICE:
        DevMessage("Which one?");
        Dev8(0x6f);
        Dev8(0);
        Dev8(0);
        Dev8(MULTI_ENTERINFO);
        Dev8(FALSE);
        break;
    case DEV_GRID:
        DevMessage("Read which heading?");
        Dev8(0x71);
        Dev8(8);
        Dev8(1);
        Dev8(MULTI_STATUS_INFO);
        Dev8(3);
        Dev8(FALSE);
        break;
    case DEV_LIST:
        DevMessage("Which item would you like?");
        DevSetVar(VAR_0x8004, SCROLL_MULTI_BF_EXCHANGE_CORNER_HOLD_ITEM_VENDOR);
        DevSpecial(ShowFrontierExchangeCornerItemIconWindow);
        DevSpecial(ShowScrollableMultichoice);
        DevWait();
        DevSpecial(CloseFrontierExchangeCornerItemIconWindow);
        break;
    case DEV_PC:
        if (gSaveBlock1Ptr->pcItems[0].itemId == ITEM_NONE)
            for (i = 0; stock[i] != ITEM_NONE; i++)
                AddPCItem(stock[i], 5);
        DevSpecial(PlayerPC);
        DevWait();
        break;
    case DEV_STORAGE:
        DevSpecial(ShowPokemonStorageSystemPC);
        DevWait();
        break;
    case DEV_RELEARNER:
        if (!DevChooseMon(FALSE))
            return FALSE;
        DevSpecial(TeachMoveRelearnerMove);
        DevWait();
        break;
    case DEV_POKEBLOCKS:
        if (GetFirstFreePokeblockSlot() == 0)
            for (i = 0; i < ARRAY_COUNT(blocks); i++)
                AddPokeblock(&blocks[i]);
        DevNative(CtrBottom_WindowAhead);
        DevFade();
        DevNative(DevOpenPokeblocks);
        DevWait();
        break;
    case DEV_EASYCHAT:
        DevSetVar(VAR_0x8004, EASY_CHAT_TYPE_PROFILE);
        DevFade();
        DevSpecial(ShowEasyChatScreen);
        Dev8(0x97);
        Dev8(FADE_FROM_BLACK);
        break;
    case DEV_BLENDER:
        if (!HasAtLeastOneBerry())
            AddBagItem(ITEM_CHERI_BERRY, 5);
        DevSetVar(VAR_0x8004, 1);
        DevFade();
        DevSpecial(DoBerryBlending);
        DevWait();
        break;
    case DEV_CONTEST:
        if (!DevChooseMon(TRUE))
            return FALSE;
        gSpecialVar_ContestCategory = CONTEST_CATEGORY_COOL;
        gSpecialVar_ContestRank = CONTEST_RANK_NORMAL;
        gLinkContestFlags = 0;
        SetContestants(CONTEST_CATEGORY_COOL, CONTEST_RANK_NORMAL);
        CalculateRound1Points(CONTEST_CATEGORY_COOL);
        /* Moves that change the next turn's order, for the NEXT TURN marks: on the
         * contest's own copy, not the party's. */
        gContestMons[gContestPlayerMonIndex].moves[0] = MOVE_AGILITY;
        gContestMons[gContestPlayerMonIndex].moves[1] = MOVE_GUST;
        Dev8(0x8c);
        break;
    case DEV_FACTORY:
    case DEV_SWAP:
        DevFactory(which == DEV_SWAP);
        break;
    case DEV_SHOP:
        Dev8(0x86);
        Dev32(stock);
        break;
    case DEV_MAILBOX:
    case DEV_DECOR:
        DevNative(which == DEV_MAILBOX ? DevOpenMailbox : DevOpenDecor);
        DevWait();
        DevNative(DevRestoreHome);
        break;
    case DEV_PYRAMID:
        DevStockPyramid();
        DevNative(ChooseItemsToTossFromPyramidBag);
        DevWait();
        DevNative(DevRestoreFrontier);
        break;
    case DEV_PYRAMID_BAG:
        DevStockPyramid();
        DevNative(CtrBottom_WindowAhead);
        DevFade();
        DevNative(DevOpenPyramidBag);
        DevWait();
        DevNative(DevRestoreFrontier);
        break;
    case DEV_GROUP:
    case DEV_LEADER:
        DevSetVar(VAR_0x8004, LINK_GROUP_SINGLE_BATTLE);
        DevSpecial(which == DEV_GROUP ? TryJoinLinkGroup : TryBecomeLinkLeader);
        DevWait();
        break;
    case DEV_EVOLUTION:
    case DEV_BATTLE_EVOLUTION:
        memcpy(sDevParty, gPlayerParty, sizeof(sDevParty));
        sDevPartyCount = gPlayerPartyCount;
        sDevFrontier = gSaveBlock2Ptr->frontier;
        sDevFrontierMode = VarGet(VAR_FRONTIER_BATTLE_MODE);
        DevNative(which == DEV_EVOLUTION ? DevEvolve : DevBattleEvolve);
        DevWait();
        DevNative(DevRestore);
        break;
    case DEV_BASE:
        DevGoToBase();
        return TRUE;
    case DEV_PYRAMID_FLOOR:
        return DevGoToPyramid();
    case DEV_WILD:
        /* Not from a script: the battle ends in the field's own way. */
        sDevRun = NULL;
        return CurrentBattlePyramidLocation() == PYRAMID_LOCATION_FLOOR && SweetScentWildEncounter();
    case DEV_UNION:
        CtrScenario_HoldSaves();
        SetCableClubWarp();
        DevWarp(MAP_UNION_ROOM, 7, 11);
        return TRUE;
    case DEV_BOARD:
        sDevRun = NULL;
        return InUnionRoom() && CtrUnionRoom_DevBoard();
    }
    Dev8(0x68); // closemessage
    Dev8(0x6b); // releaseall
    Dev8(0x02); // end
    return TRUE;
}

static void DevMenuFrame(void)
{
    int which = atomic_load(&sDevAsked);

    if (which == DEV_NONE || !FieldIdle())
        return;
    atomic_store(&sDevAsked, DEV_NONE);
    if (!DevBuild(which))
        CtrLog_Write(CTR_LOG_VIDEO, "dev menu: not here, or no Pokemon for it: \"%s\"", sDevNames[which]);
    else if (sDevRun)
        ScriptContext_SetupScript(sDevRun);
}
