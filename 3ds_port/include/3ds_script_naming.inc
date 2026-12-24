/*
 * Included at the end of src/scrcmd.c (under PLATFORM_3DS). A script that
 * names a Pokémon - the Name Rater's, and one received into a box - fades the
 * screen to black and only then calls the special that opens the naming
 * screen: by then the top screen has nothing left to keep. So the fade itself
 * asks the bottom screen to hold the world when what follows it is that
 * special (the bottom screen then draws the keyboard). The same for a special
 * that opens the party menu to choose a Pokémon, which the bottom screen
 * draws too. With the single screen's menu window whatever comes up in it: the
 * bag too, the summary to forget a move, Easy Chat, the Berry Blender, the
 * Pokéblock Case and the Rental Pokémon, also when the script sets
 * something up in between.
 */

void ChangePokemonNickname(void);
void ChangeBoxPokemonNickname(void);
void ChooseSendDaycareMon(void);
void ChooseHalfPartyForBattle(void);
void ChoosePartyForBattleFrontier(void);
void ChooseMonForMoveTutor(void);
void ChooseMonForWirelessMinigame(void);
void CtrBottom_NamingAhead(bool8 battle);
void CtrBottom_KeepWorld(void);

#include "constants/apprentice.h"
#include "constants/battle_factory.h"
#include "constants/battle_tent.h"

void Bag_ChooseBerry(void);
void Script_FavorLadyOpenBagMenu(void);
void Script_QuizLadyOpenBagMenu(void);
void CallApprenticeFunction(void);
void MoveDeleterChooseMoveToForget(void);
void ShowEasyChatScreen(void);
void QuizLadyShowQuizQuestion(void);
void QuizLadySetCustomQuestion(void);
void DoBerryBlending(void);
void OpenPokeblockCaseOnFeeder(void);
void OpenPokeblockCaseForContestLady(void);
void CallBattleFactoryFunction(void);
void CallSlateportTentFunction(void);
bool8 CtrBottom_GameWindows(void);

// asm/macros/event.inc
enum
{
    CTR_SCR_OP_CALL = 0x04,
    CTR_SCR_OP_SETVAR = 0x16,
    CTR_SCR_OP_COPYVAR = 0x19,
    CTR_SCR_OP_SPECIAL = 0x25,
    CTR_SCR_OP_REMOVEOBJECT = 0x53,
    CTR_SCR_OP_CLOSEMESSAGE = 0x68,
};

static bool8 CtrScript_OpensParty(SpecialFunc func)
{
    return func == ChooseSendDaycareMon || func == ChooseHalfPartyForBattle || func == ChoosePartyForBattleFrontier
        || func == ChooseMonForMoveTutor || func == ChooseMonForWirelessMinigame;
}

static u8 sCtrFadeMode;
static bool8 sCtrFadeBegun;

// The message box is gone from the picture the top screen keeps: hidden, a
// frame for it to show, and the fade.
static bool8 CtrScript_WindowFade(void)
{
    if (!sCtrFadeBegun)
    {
        sCtrFadeBegun = TRUE;
        CtrBottom_KeepWorld();
        FadeScreen(sCtrFadeMode, 0);
        return FALSE;
    }
    return IsPaletteNotActive();
}


static SpecialFunc CtrScript_SpecialAt(const u8 *next)
{
    return (SpecialFunc)PTR32(gSpecials[next[1] | (next[2] << 8)]);
}

// Whether a screen of the menu window's is what the script comes to next.
static bool8 CtrScript_WindowNext(const u8 *next)
{
    u16 which = gSpecialVar_0x8004;
    u8 i;

    for (i = 0; i < 6; i++)
    {
        switch (next[0])
        {
        case CTR_SCR_OP_CLOSEMESSAGE:
            next += 1;
            break;
        case CTR_SCR_OP_CALL:
            next += 5;
            break;
        case CTR_SCR_OP_SETVAR:
            if ((next[1] | (next[2] << 8)) == VAR_0x8004)
                which = next[3] | (next[4] << 8);
            next += 5;
            break;
        case CTR_SCR_OP_COPYVAR:
            next += 5;
            break;
        case CTR_SCR_OP_REMOVEOBJECT:
            next += 3;
            break;
        case CTR_SCR_OP_SPECIAL:
        {
            SpecialFunc func = CtrScript_SpecialAt(next);

            return CtrScript_OpensParty(func) || func == Bag_ChooseBerry || func == Script_FavorLadyOpenBagMenu
                || func == Script_QuizLadyOpenBagMenu || func == MoveDeleterChooseMoveToForget
                || func == ShowEasyChatScreen || func == QuizLadyShowQuizQuestion || func == QuizLadySetCustomQuestion
                || func == DoBerryBlending || func == OpenPokeblockCaseOnFeeder || func == OpenPokeblockCaseForContestLady
                || (func == CallApprenticeFunction && which == APPRENTICE_FUNC_OPEN_BAG)
                || (func == CallBattleFactoryFunction && (which == BATTLE_FACTORY_FUNC_SELECT_RENT_MONS
                                                          || which == BATTLE_FACTORY_FUNC_SWAP_RENT_MONS))
                || (func == CallSlateportTentFunction && (which == SLATEPORT_TENT_FUNC_SELECT_RENT_MONS
                                                          || which == SLATEPORT_TENT_FUNC_SWAP_RENT_MONS));
        }
        default:
            return FALSE;
        }
    }
    return FALSE;
}

// TRUE: the fade is done here (CtrScript_WindowFade).
static bool8 CtrScript_FadeAhead(struct ScriptContext *ctx, u8 mode)
{
    const u8 *next = ctx->scriptPtr;

    if (mode == FADE_TO_BLACK && CtrBottom_GameWindows() && CtrScript_WindowNext(next))
    {
        HideFieldMessageBox();
        sCtrFadeMode = mode;
        sCtrFadeBegun = FALSE;
        SetupNativeScript(ctx, CtrScript_WindowFade);
        return TRUE;
    }
    if (next[0] != CTR_SCR_OP_SPECIAL)
        return FALSE;
    if (CtrScript_SpecialAt(next) == ChangePokemonNickname || CtrScript_SpecialAt(next) == ChangeBoxPokemonNickname)
        CtrBottom_NamingAhead(FALSE);
    else if (CtrScript_OpensParty(CtrScript_SpecialAt(next)))
        CtrBottom_KeepWorld();
    return FALSE;
}
