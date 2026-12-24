/*
 * The PC's WITHDRAW ITEM and TOSS ITEM for the single screen's menu window
 * (3ds_game_views.h). Included at the end of src/player_pc.c (under
 * PLATFORM_3DS): it reads that file's own state. The game's list, its question
 * of how many and its messages run as always, on the field, which the top
 * screen holds meanwhile.
 */

bool8 CtrMenu_YesNoOpen(void);

bool8 CtrPcItems_IsOpen(void)
{
    return sCtrPcItemsUp && gMain.callback2 == CB2_Overworld;
}

bool8 CtrPcItems_GetView(struct CtrWindowListView *view)
{
    u8 i, taskId;

    memset(view, 0, sizeof(*view));
    if (!CtrPcItems_IsOpen() || sItemStorageMenu == NULL || gPlayerPCItemPageInfo.count == 0)
        return FALSE;
    CtrWindowList_Rows(view, gPlayerPCItemPageInfo.itemsAbove, gPlayerPCItemPageInfo.cursorPos, gPlayerPCItemPageInfo.count);
    view->toss = sCtrPcItemsToss;
    for (i = 0; i < view->numRows; i++)
    {
        u16 at = view->scroll + i;

        CtrView_CopyText(view->names[i], sItemStorageMenu->itemNames[at], sizeof(view->names[i]));
        view->values[i][0] = EOS;
        if (at < gPlayerPCItemPageInfo.count - 1)
        {
            view->values[i][0] = CHAR_MULT_SIGN;
            ConvertIntToDecimalStringN(view->values[i] + 1, gSaveBlock1Ptr->pcItems[at].quantity, STR_CONV_MODE_LEFT_ALIGN, 3);
        }
    }
    if (view->at >= 0)
    {
        view->item = gSaveBlock1Ptr->pcItems[view->at].itemId;
        view->have = gSaveBlock1Ptr->pcItems[view->at].quantity;
    }
    CtrView_CopyText(view->text, sCtrPcItemsText, sizeof(view->text));
    if (CtrMenu_YesNoOpen())
        view->state = CTR_WL_YESNO;
    else if ((taskId = FindTaskIdByFunc(ItemStorage_HandleQuantityRolling)) != TASK_NONE)
    {
        view->state = CTR_WL_COUNT;
        view->count = gTasks[taskId].data[2]; // tQuantity
        view->max = view->have;
    }
    else if (FuncIsActiveTask(ItemStorage_ProcessItemSwapInput))
        CtrWindowList_Swap(view, sItemStorageMenu->toSwapPos);
    else if (FuncIsActiveTask(ItemStorage_ProcessInput))
    {
        view->state = CTR_WL_LIST;
        CtrView_CopyText(view->text, view->item != ITEM_NONE ? GetItemDescription(view->item) : gText_GoBackPrevMenu,
                         sizeof(view->text));
    }
    else
    {
        view->state = CTR_WL_MESSAGE;
        view->waiting = TRUE;
    }
    return TRUE;
}
