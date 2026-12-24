/*
 * The PC's MAILBOX for the single screen's menu window (3ds_game_views.h).
 * Included at the end of src/player_pc.c (under PLATFORM_3DS): it reads that
 * file's own state. The game's list, its menu and its messages run as always,
 * on the field, which the top screen holds meanwhile.
 */

bool8 CtrMenu_YesNoOpen(void);
const u8 *CtrMenu_Message(void);

bool8 CtrMailbox_IsOpen(void)
{
    return CtrUp_Is(&sCtrMailbox, gMain.vblankCounter1) && gMain.callback2 == CB2_Overworld;
}

bool8 CtrMailbox_GetView(struct CtrWindowListView *view)
{
    TaskFunc func = gTasks[sCtrMailboxTask].func;
    u8 i;

    memset(view, 0, sizeof(*view));
    if (!CtrMailbox_IsOpen())
        return FALSE;
    CtrWindowList_Rows(view, gPlayerPCItemPageInfo.itemsAbove, gPlayerPCItemPageInfo.cursorPos, gPlayerPCItemPageInfo.count + 1);
    for (i = 0; i < CTR_WL_ROWS; i++)
        view->values[i][0] = EOS;
    for (i = 0; i < view->numRows; i++)
    {
        u16 at = view->scroll + i;

        if (at < gPlayerPCItemPageInfo.count)
            CtrMailbox_Sender(at, view->names[i], sizeof(view->names[i]));
        else
            CtrView_CopyText(view->names[i], gText_Cancel2, sizeof(view->names[i]));
    }
    view->have = gPlayerPCItemPageInfo.count;
    view->max = MAIL_COUNT - PARTY_SIZE;
    if (view->at >= 0)
        view->item = gSaveBlock1Ptr->mail[PARTY_SIZE + view->at].itemId;
    if (CtrMenu_YesNoOpen())
    {
        view->state = CTR_WL_YESNO;
        CtrView_CopyText(view->text, CtrMenu_Message(), sizeof(view->text));
    }
    else if (func == Mailbox_MailOptionsProcessInput)
        view->state = CTR_WL_MENU;
    else if (func == Mailbox_ProcessInput || func == Mailbox_HandleReturnToProcessInput
          || func == Task_CtrMailboxFade || func == Mailbox_FadeAndReadMail || func == Mailbox_DoGiveMailPokeMenu)
    {
        view->state = func == Mailbox_ProcessInput ? CTR_WL_LIST : CTR_WL_BUSY;
        CtrView_CopyText(view->text, view->item != ITEM_NONE ? GetItemDescription(view->item) : gText_GoBackPrevMenu,
                         sizeof(view->text));
    }
    else
    {
        view->state = CTR_WL_MESSAGE;
        CtrView_CopyText(view->text, CtrMenu_Message(), sizeof(view->text));
    }
    return TRUE;
}

// Development only (3ds_bottom_devmenu.inc): the MAILBOX or DECORATION of a PC
// at once, going back to the PC's menu.
void CtrPlayerPc_DevOpen(bool8 decoration)
{
    u8 taskId = CreateTask(TaskDummy, 0);

    sTopMenuOptionOrder = sPlayerPC_OptionOrder;
    sTopMenuNumOptions = NUM_PLAYER_PC_OPTIONS;
    if (decoration)
        PlayerPC_Decoration(taskId);
    else
        PlayerPC_Mailbox(taskId);
}
