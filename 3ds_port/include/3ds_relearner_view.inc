/*
 * The Move Relearner's list for the single screen's menu window
 * (3ds_game_views.h). Included at the end of src/move_relearner.c (under
 * PLATFORM_3DS): it reads that file's own state machine, which runs as always.
 */

#include "3ds_game_views.h"

bool8 CtrMenu_YesNoOpen(void);

s16 CtrText_PrinterPage(u8 windowId, const u8 *str);
bool8 CtrText_PrinterWaits(u8 windowId);

// The page of the message its window shows, the last once it is printed: the
// question over a YES/NO (as party_menu.c's CtrParty_MessagePage).
static void CtrRelearner_MessagePage(u8 *dst, u32 size)
{
    s16 page = CtrText_PrinterPage(RELEARNERWIN_MSG, gStringVar4);
    const u8 *p, *start = gStringVar4;
    u32 j = 0;

    for (p = gStringVar4; *p != EOS && page != 0; p++)
    {
        if (*p == EXT_CTRL_CODE_BEGIN && p[1] != EOS)
            p += GetExtCtrlCodeLength(p[1]);
        else if (*p == CHAR_PROMPT_CLEAR && p[1] != EOS)
        {
            start = p + 1;
            page--;
        }
    }
    for (p = start; *p != EOS && *p != CHAR_PROMPT_CLEAR;)
    {
        u32 len = 1;

        if (*p == EXT_CTRL_CODE_BEGIN && p[1] != EOS)
            len += GetExtCtrlCodeLength(p[1]);
        if (j + len > size - 1)
            break;
        memcpy(&dst[j], p, len);
        p += len;
        j += len;
    }
    dst[j] = EOS;
}

bool8 CtrRelearner_IsOpen(void)
{
    return gMain.callback2 == CB2_InitLearnMove || gMain.callback2 == CB2_InitLearnMoveReturnFromSelectMove
        || gMain.callback2 == CB2_MoveRelearnerMain;
}

bool8 CtrRelearner_GetView(struct CtrWindowListView *view)
{
    u8 i;

    memset(view, 0, sizeof(*view));
    if (gMain.callback2 != CB2_MoveRelearnerMain || sMoveRelearnerStruct == NULL || sMoveRelearnerStruct->numMenuChoices == 0)
        return FALSE;
    CtrWindowList_Rows(view, sMoveRelearnerMenuState.listOffset, sMoveRelearnerMenuState.listRow,
                       sMoveRelearnerStruct->numMenuChoices);
    view->mon = sMoveRelearnerStruct->partyMon;
    view->contest = sMoveRelearnerMenuState.showContestInfo;
    for (i = 0; i < view->numRows; i++)
    {
        const struct ListMenuItem *item = &sMoveRelearnerStruct->menuItems[view->scroll + i];

        CtrView_CopyText(view->names[i], item->name, sizeof(view->names[i]));
        view->values[i][0] = EOS;
        if (item->id != LIST_CANCEL)
        {
            view->values[i][0] = CHAR_P;
            view->values[i][1] = CHAR_P;
            view->values[i][2] = CHAR_SPACE;
            ConvertIntToDecimalStringN(view->values[i] + 3, gBattleMoves[item->id].pp, STR_CONV_MODE_LEFT_ALIGN, 2);
        }
    }
    if (view->at >= 0)
        view->move = sMoveRelearnerStruct->menuItems[view->at].id;
    if (CtrMenu_YesNoOpen())
        view->state = CTR_WL_YESNO;
    else
        switch (sMoveRelearnerStruct->state)
        {
        case MENU_STATE_FADE_TO_BLACK:
        case MENU_STATE_WAIT_FOR_FADE:
        case MENU_STATE_UNREACHABLE:
        case MENU_STATE_SETUP_BATTLE_MODE:
        case MENU_STATE_IDLE_BATTLE_MODE:
        case MENU_STATE_SETUP_CONTEST_MODE:
        case MENU_STATE_IDLE_CONTEST_MODE:
            view->state = CTR_WL_LIST;
            break;
        case MENU_STATE_CHOOSE_SETUP_STATE:
        case MENU_STATE_FADE_FROM_SUMMARY_SCREEN:
        case MENU_STATE_TRY_OVERWRITE_MOVE:
            view->state = CTR_WL_BUSY;
            break;
        default:
            view->state = CTR_WL_MESSAGE;
            view->waiting = sMoveRelearnerStruct->state == MENU_STATE_WAIT_FOR_A_BUTTON
                || CtrText_PrinterWaits(RELEARNERWIN_MSG);
            break;
        }
    // On the row that leaves the game's own question is up still, "Teach which move to...?".
    if (view->state != CTR_WL_LIST && view->state != CTR_WL_BUSY)
        CtrRelearner_MessagePage(view->text, sizeof(view->text));
    else if (view->move == MOVE_NONE)
        CtrView_CopyText(view->text, view->state == CTR_WL_LIST ? gStringVar4 : gText_Cancel, sizeof(view->text));
    else
        CtrView_CopyText(view->text, view->contest ? gContestEffectDescriptionPointers[gContestMoves[view->move].effect]
                                                   : gMoveDescriptionPointers[view->move - 1], sizeof(view->text));
    return TRUE;
}
