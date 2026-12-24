/*
 * The Battle Pyramid's bag for the single screen's menu window, as the
 * normal bag's (3ds_game_views.h). Included at the end of
 * src/battle_pyramid_bag.c (under PLATFORM_3DS): it reads that file's own
 * state.
 */

bool8 CtrPyramidBag_IsOpen(void)
{
    return gPyramidBagMenu != NULL && gMain.callback2 == CB2_PyramidBag;
}

bool8 CtrPyramidBag_FromField(void)
{
    return gPyramidBagMenuState.location == PYRAMIDBAG_LOC_FIELD;
}

bool8 CtrPyramidBag_ToToss(void)
{
    return gPyramidBagMenuState.location == PYRAMIDBAG_LOC_CHOOSE_TOSS;
}

// CtrBag_Close's: as B on the list.
bool8 CtrPyramidBag_Close(void)
{
    u8 taskId = FindTaskIdByFunc(Task_HandlePyramidBagInput);

    if (!CtrPyramidBag_IsOpen() || taskId == TASK_NONE || gPaletteFade.active || MenuHelpers_ShouldWaitForLinkRecv() == TRUE)
        return FALSE;
    PlaySE(SE_SELECT);
    gSpecialVar_ItemId = ITEM_NONE;
    CloseBattlePyramidBag(taskId);
    return TRUE;
}

// The menu window has the four entries in a row, the game two by two:
// across them LEFT and RIGHT go through all of them (CtrBag_ContextStep).
static bool8 CtrPyramidBag_ContextStep(void)
{
    s8 to;

    if (!CtrBottom_MenuWindow())
        return FALSE;
    if (JOY_NEW(DPAD_LEFT) || GetLRKeysPressed() == MENU_L_PRESSED)
        to = Menu_GetCursorPos() - 1;
    else if (JOY_NEW(DPAD_RIGHT) || GetLRKeysPressed() == MENU_R_PRESSED)
        to = Menu_GetCursorPos() + 1;
    else
        return JOY_NEW(DPAD_UP | DPAD_DOWN) && !JOY_NEW(A_BUTTON | B_BUTTON);
    if (to >= 0 && to < gPyramidBagMenu->menuActionsCount)
    {
        PlaySE(SE_SELECT);
        CtrMenu_Choose(to, FALSE);
    }
    return TRUE;
}

bool8 CtrPyramidBag_GetView(struct CtrBagView *view)
{
    u8 level = gSaveBlock2Ptr->frontier.lvlMode, i, taskId;
    const u16 *items = gSaveBlock2Ptr->frontier.pyramidBag.itemId[level];
    u16 scroll = gPyramidBagMenuState.scrollPosition;

    memset(view, 0, sizeof(*view));
    if (!CtrPyramidBag_IsOpen())
        return FALSE;
    view->pyramid = TRUE;
    view->pyramidLevel = level;
    view->entryCursor = -1;
    view->text[0] = view->msg[0] = EOS;
    if (CtrMenu_YesNoOpen())
        view->state = CTR_BAG_VIEW_YESNO;
    else if (sCtrPyramidSays)
        view->state = CTR_BAG_VIEW_MESSAGE;
    else if ((taskId = FindTaskIdByFunc(Task_ChooseHowManyToToss)) != TASK_NONE)
    {
        view->state = CTR_BAG_VIEW_QUANTITY;
        view->count = gTasks[taskId].tNumToToss;
        view->max = gTasks[taskId].tQuantity;
    }
    else if (FuncIsActiveTask(Task_TossItem))
        view->state = CTR_BAG_VIEW_MESSAGE;
    else if (FuncIsActiveTask(HandleMenuActionInput_2x2) || FuncIsActiveTask(HandleMenuActionInput_SingleRow))
    {
        view->state = CTR_BAG_VIEW_ACTIONS;
        view->entryCursor = Menu_GetCursorPos();
        view->numEntries = min(gPyramidBagMenu->menuActionsCount, CTR_BAG_ENTRIES);
        for (i = 0; i < view->numEntries; i++)
        {
            view->entryPos[i] = i;
            view->entries[i] = sMenuActions[gPyramidBagMenu->menuActionIds[i]].text;
        }
    }
    else if (FuncIsActiveTask(Task_ItemSwapHandleInput))
        view->state = CTR_BAG_VIEW_SWAP;
    else if (FuncIsActiveTask(Task_HandlePyramidBagInput))
        view->state = CTR_BAG_VIEW_LIST;
    else
        return FALSE;
    CtrView_CopyText(view->text, sCtrPyramidText, sizeof(view->text));
    CtrView_CopyText(view->msg, sCtrPyramidSays ? CtrMenu_Message() : sCtrPyramidText, sizeof(view->msg));

    // Its rows: no more than the window has, the game's own.
    view->total = gPyramidBagMenu->listMenuCount;
    view->listScroll = scroll;
    view->numRows = min(view->total, CtrBottom_BagRows());
    view->scroll = min(scroll, view->total - view->numRows);
    view->cursor = scroll + gPyramidBagMenuState.cursorPosition - view->scroll;
    if (view->cursor >= view->numRows)
        view->cursor = view->numRows - 1;
    view->swapRow = -1;
    if (gPyramidBagMenu->toSwapPos != POS_NONE && gPyramidBagMenu->toSwapPos >= view->scroll
     && gPyramidBagMenu->toSwapPos < view->scroll + view->numRows)
        view->swapRow = gPyramidBagMenu->toSwapPos - view->scroll;
    for (i = 0; i < view->numRows; i++)
    {
        u16 index = view->scroll + i;

        if (index < view->total - 1)
        {
            view->items[i] = items[index];
            view->counts[i] = gSaveBlock2Ptr->frontier.pyramidBag.quantity[level][index];
            view->flags[i] = CTR_BAG_ROW_COUNT;
            CtrView_CopyText(view->names[i], GetItemName(items[index]), sizeof(view->names[i]));
        }
        else
            CtrView_CopyText(view->names[i], gText_CloseBag, sizeof(view->names[i]));
    }
    view->item = view->state == CTR_BAG_VIEW_LIST ? view->items[view->cursor]
               : view->state == CTR_BAG_VIEW_SWAP && gPyramidBagMenu->toSwapPos != POS_NONE ? items[gPyramidBagMenu->toSwapPos]
               : gSpecialVar_ItemId;
    return TRUE;
}
